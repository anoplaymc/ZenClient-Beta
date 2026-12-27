// ZenClient - tests of the models without the game.
//   models_test.exe check             geometry, weights, OBJ files good and broken
//   models_test.exe sheet <png> [n]   all characters (or one from several sides) in a row, standing / walking
//   models_test.exe obj <png> <obj> [turn] [up]
// The working folder plays the part of ZenClient's folder.
#include <windows.h>
#include <wincodec.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../src/models.hpp"
#include "../src/state.hpp"
using namespace models;

static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static void SavePng(const std::vector<uint32_t>& px, int w, int h, const char* path) {
    std::vector<uint32_t> p(px.size());
    for (size_t i = 0; i < px.size(); ++i) {         // over a dark background, BGRA
        uint32_t c = px[i], a = c >> 24;
        auto m = [&](int s, int b) { return ((c >> s & 255) * a + b * (255 - a)) / 255; };
        p[i] = 0xFF000000u | m(0, 34) << 16 | m(8, 37) << 8 | m(16, 44);
    }
    IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapEncoder* en = nullptr; IWICBitmapFrameEncode* fr = nullptr;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    wchar_t wp[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, path, -1, wp, MAX_PATH);
    f->CreateStream(&st); st->InitializeFromFilename(wp, GENERIC_WRITE);
    f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &en); en->Initialize(st, WICBitmapEncoderNoCache); en->CreateNewFrame(&fr, nullptr); fr->Initialize(nullptr);
    fr->SetSize(w, h); WICPixelFormatGUID g = GUID_WICPixelFormat32bppBGRA; fr->SetPixelFormat(&g);
    fr->WritePixels(h, w * 4, (UINT)p.size() * 4, (BYTE*)p.data()); fr->Commit(); en->Commit();
    fr->Release(); en->Release(); st->Release(); f->Release();
}
static void Put(std::vector<uint32_t>& to, int W, const std::vector<uint32_t>& a, int w, int h, int x0, int y0) {
    for (int y = 0; y < h; ++y) memcpy(&to[(size_t)(y0 + y) * W + x0], &a[(size_t)y * w], w * 4);
}
static void Valid(const Model& m) {
    CHECK(m.v.size() > 3 && m.v.size() <= 65000 && m.idx.size() >= 3 && m.idx.size() % 3 == 0);
    CHECK(m.tw > 0 && m.th > 0 && m.tex.size() == (size_t)m.tw * m.th);
    int badW = 0, badN = 0, badP = 0, badI = 0, back = 0;
    for (auto& v : m.v) {
        float s = 0;
        for (int i = 0; i < 4; ++i) { s += v.w[i]; if (v.b[i] < 0 || v.b[i] >= kBones || !(v.w[i] >= 0)) ++badW; }
        if (std::fabs(s - 1) > 0.002f) ++badW;
        float n = v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2];
        if (!(std::fabs(n - 1) < 0.01f)) ++badN;
        for (float p : v.p) if (!std::isfinite(p) || std::fabs(p) > 400) ++badP;
        for (float u : v.uv) if (!std::isfinite(u)) ++badP;
    }
    for (int i : m.idx) if (i < 0 || (size_t)i >= m.v.size()) ++badI;
    if (!badI) for (size_t t = 0; t < m.idx.size(); t += 3) {        // the faces look where the normals look
        const Vert &a = m.v[m.idx[t]], &b = m.v[m.idx[t + 1]], &c = m.v[m.idx[t + 2]];
        float u[3], w[3]; for (int i = 0; i < 3; ++i) { u[i] = b.p[i] - a.p[i]; w[i] = c.p[i] - a.p[i]; }
        float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]}, d = 0;
        for (int i = 0; i < 3; ++i) d += n[i] * (a.n[i] + b.n[i] + c.n[i]);
        back += d < 0;
    }
    CHECK(!badW); CHECK(!badN); CHECK(!badP); CHECK(!badI);
    if (back * 50 > (int)m.idx.size() / 3) printf("  %s: %d of %zu faces inside out\n", m.name.c_str(), back, m.idx.size() / 3);
    CHECK(back * 50 <= (int)m.idx.size() / 3);
}
static void Write(const std::string& p, const std::string& t) { std::string q = g_baseDir + "configs\\models\\" + p; FILE* f = fopen(q.c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); }
// A box man: body, head, legs and arms at an angle; Y up, looks at +Z.
static std::string Man(float down, bool uv) {
    std::string o = "mtllib man.mtl\n";
    int base = 1;
    auto box = [&](float ax, float ay, float bx, float by, float r, const char* mt) {
        float dx = bx - ax, dy = by - ay, l = std::sqrt(dx * dx + dy * dy), nx = -dy / l * r, ny = dx / l * r;
        char s[200]; o += std::string("usemtl ") + mt + "\n";
        for (int i = 0; i < 8; ++i) { float px = i & 4 ? bx : ax, py = i & 4 ? by : ay, k = i & 1 ? 1.f : -1.f, z = i & 2 ? r : -r; snprintf(s, sizeof s, "v %f %f %f\n", px + nx * k, py + ny * k, z); o += s; }
        if (uv) o += "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n";
        static const int f[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
        for (auto& q : f) { o += "f"; for (int i = 0; i < 4; ++i) { snprintf(s, sizeof s, uv ? " %d/%d" : " %d", base + q[i], i + 1); o += s; } o += "\n"; }
        base += 8;
    };
    box(0, 0.95f, 0, 1.5f, 0.17f, "a"); box(0, 1.5f, 0, 1.8f, 0.12f, "b");
    for (float s : {-1.f, 1.f}) { box(s * 0.1f, 0, s * 0.1f, 0.95f, 0.07f, "c"); float c = std::cos(down), d = std::sin(down); box(s * 0.2f, 1.42f, s * (0.2f + 0.6f * c), 1.42f - 0.6f * d, 0.05f, "a"); }
    return o;
}

int main(int ac, char** av) {
    SetConsoleOutputCP(CP_UTF8);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    char cwd[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, cwd);
    g_baseDir = std::string(cwd) + "\\";
    std::string mode = ac > 1 ? av[1] : "check";
    Pose idle, walk;
    IdlePose(0.4f, idle); WalkPose(0.35f, walk);
    if (mode == "sheet" || mode == "obj") {
        std::vector<Ptr> ms;
        if (mode == "obj") { auto m = std::make_shared<Model>(); std::string e; wchar_t p[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, av[3], -1, p, MAX_PATH); if (!LoadObj(p, ac > 4 ? atoi(av[4]) : 0, ac > 5 ? atoi(av[5]) : 0, *m, e)) { printf("%s\n", e.c_str()); return 1; } ms.push_back(m); }
        else for (auto& b : Builtin()) { Ptr p; Get(b.key, 0, 0, p); ms.push_back(p); }
        bool one = mode == "obj" || ac > 3;
        if (mode == "sheet" && one) ms = {ms[atoi(av[3])]};
        const int w = 330, h = 470;
        int cols = one ? 5 : 4, rows = one ? 1 : 4;
        std::vector<uint32_t> all((size_t)cols * w * rows * h), px;
        Pose bind; for (auto& b : bind) { float i[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(b, i, sizeof i); }
        for (int i = 0; i < cols * rows; ++i) {
            View v; v.z0 = -8; v.z1 = 262;
            const Model& m = one ? *ms[0] : *ms[(i / 8) * 4 + i % 4];
            const Pose* p = &idle;
            if (one) { v.yaw = i == 0 ? 0.f : i == 1 ? 0.8f : i == 2 ? 3.6f : 0.6f; if (i >= 3) p = &walk; if (i == 4) { p = &bind; v.yaw = 0; } }
            else { v.yaw = i / 4 % 2 ? 2.5f : 0.4f; if (i / 4 % 2) p = &walk; }
            Render(m, *p, v, w, h, px);
            Put(all, cols * w, px, w, h, i % cols * w, i / cols * h);
        }
        SavePng(all, cols * w, rows * h, av[2]);
        return 0;
    }

    for (int b = 0; b < kBones; ++b) {              // the table: pure turns, parents before... anywhere, no loops
        const float* m = kBone[b].bind;
        for (int i = 0; i < 3; ++i) CHECK(std::fabs(m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2] - 1) < 0.003f);
        int n = 0; for (int p = b; p >= 0 && n < 50; p = kBone[p].parent) ++n;
        CHECK(n < 12);
    }
    CHECK(Builtin().size() == 8 && Known("") && Known("grandpa") && Known("cook") && !Known("nobody") && Known("file:cat.obj") && Known("file:cat\\cat.obj") && !Known("file:..\\a.obj") && !Known("file:C:\\a.obj") && !Known("file:"));
    for (size_t i = 0; i < Builtin().size(); ++i) {
        auto t0 = std::chrono::steady_clock::now();
        Ptr m; CHECK(Get(Builtin()[i].key, 0, 0, m) == MS_Ready && m);
        auto t1 = std::chrono::steady_clock::now();
        std::vector<uint32_t> px; Render(*m, idle, View(), 300, 400, px);
        auto t2 = std::chrono::steady_clock::now();
        auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
        printf("%-10s verts %5zu tris %5zu build %.1f ms picture %.1f ms\n", m->key.c_str(), m->v.size(), m->idx.size() / 3, ms(t1 - t0), ms(t2 - t1));
        Valid(*m);
        float lo = 1e9f, hi = -1e9f, l = 0, r = 0; for (auto& v : m->v) { lo = std::min(lo, v.p[2]); hi = std::max(hi, v.p[2]); l = std::min(l, v.p[0]); r = std::max(r, v.p[0]); }
        CHECK(lo > -3 && lo < 3 && hi > 225 && hi < 265 && l < -110 && r > 110 && l > -135 && r < 135);
        size_t seen = 0; for (auto p : px) seen += p >> 24 > 200; CHECK(seen > 9000);
    }
    // ---- OBJ
    CreateDirectoryA((g_baseDir + "configs").c_str(), nullptr); CreateDirectoryA((g_baseDir + "configs\\models").c_str(), nullptr); CreateDirectoryA((g_baseDir + "configs\\models\\sub").c_str(), nullptr);
    CHECK(Files().empty());
    Write("man.mtl", "newmtl a\nKd 0.2 0.4 0.8\nmap_Kd ..\\..\\..\\secret.png\nnewmtl b\nKd 0.9 0.7 0.6\nnewmtl c\nKd 0.3 0.3 0.3\n");
    Write("tpose.obj", Man(0, true)); Write("apose.obj", Man(0.9f, false)); Write("down.OBJ", Man(1.5f, false));
    Write("sub\\in.obj", Man(0.4f, true));
    Write("empty.obj", ""); Write("noface.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 1 1\n"); Write("flat.obj", "v 0 0 0\nv 1 0 0\nv 1 0 1\nv 0 0 1\nf 1 2 3 4\n");
    Write("bad.obj", "v 0 0 0\nv 1 nan 0\nv 0 1 0\nv inf 1 1\nf 1 2 99\nf -1 -2 -3\nf 0 0 0\nf 1/ 2/ 3/\nf a b c\nf 1/9/9 2//9 3\nf\nusemtl\nmtllib none.mtl\n");
    { std::string r; for (int i = 0; i < 4000; ++i) r += (char)(rand() & 255); Write("noise.obj", r); }
    CHECK(Files().size() == 9);
    auto wait = [](const std::string& k, int turn, int up, Ptr& m, std::string& e) { State s; for (int i = 0; i < 500 && (s = Get(k, turn, up, m, &e)) == MS_Loading; ++i) Sleep(10); return s; };
    Ptr m; std::string e;
    for (auto k : {"file:tpose.obj", "file:apose.obj", "file:down.OBJ", "file:sub\\in.obj"}) {
        CHECK(wait(k, 0, 0, m, e) == MS_Ready && m); if (!m) { printf("%s: %s\n", k, e.c_str()); continue; }
        Valid(*m); CHECK(m->tw == 2048);                                         // three materials: 2 x 2 cells
        float r = 0, l = 0, hz = 0; int hn = 0; for (auto& v : m->v) { r = std::max(r, v.p[0]); l = std::min(l, v.p[0]); }
        for (auto& v : m->v) if (v.p[0] > r - 6) { hz += v.p[2]; ++hn; }
        printf("%-20s arms %.0f .. %.0f at %.0f\n", k, l, r, hz / hn);
        CHECK(r > 112 && r < 145 && l < -112 && l > -145 && hz / hn > 155 && hz / hn < 195);         // the arms are where Granny's are
    }
    CHECK(wait("file:tpose.obj", 2, 0, m, e) == MS_Ready); if (m) Valid(*m); CHECK(wait("file:tpose.obj", 0, 1, m, e) == MS_Ready);        // lying: silly, but no crash
    for (auto k : {"file:empty.obj", "file:noface.obj", "file:flat.obj", "file:gone.obj"}) { CHECK(wait(k, 0, 0, m, e) == MS_Failed && !m && !e.empty()); printf("%s: %s\n", k, e.c_str()); }
    for (auto k : {"file:bad.obj", "file:noise.obj"}) { State s = wait(k, 0, 0, m, e); CHECK(s == MS_Failed || s == MS_Ready); if (m) { std::vector<uint32_t> px; Render(*m, idle, View(), 100, 100, px); } printf("%s: %d %s\n", k, s, e.c_str()); }
    { std::string big; for (int i = 0; i < 400; ++i) { char s[64]; snprintf(s, sizeof s, "v %d %d 0\n", i % 20, i / 20); big += s; } for (int i = 0; i < 160000; ++i) big += "f 1 2 30\n"; Write("big.obj", big); CHECK(wait("file:big.obj", 0, 0, m, e) == MS_Failed); printf("big: %s\n", e.c_str()); }
    Forget(); Get("file:tpose.obj", 0, 0, m); Forget(); Sleep(300); CHECK(wait("file:tpose.obj", 0, 0, m, e) == MS_Ready);
    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
