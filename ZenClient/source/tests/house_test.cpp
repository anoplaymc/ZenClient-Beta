// Houses without the game: every map can be walked through, by the plan and between the real boxes.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/house_test.cpp src/house.cpp src/world.cpp src/state.cpp src/log.cpp -luser32 -lole32 -lshell32 -lcomdlg32 -o house_test.exe
#include "house.hpp"
#include "state.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <set>
using namespace house;
static int g_checks = 0, g_failed = 0;
static std::string g_what;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; if (g_failed < 40) printf("FAIL %d (%s): %s\n", __LINE__, g_what.c_str(), #x); } } while (0)

static void Draw(const Plan& p) {
    for (int f = 0; f < p.f; ++f) for (int z = p.h - 1; z >= -1; --z) {
        std::string a, b;
        for (int x = 0; x < p.w; ++x) {
            const int i = p.At(x, z, f), up = p.At(x, z + 1, f);
            const int n = z < 0 || up < 0 ? E_Wall : p.Border(i, 1);
            const bool any = p.Room(i) || p.Room(up);
            a += "+"; a += !any ? "   " : n == E_Wall ? "---" : n == E_Door ? "- -" : "   ";
            if (z >= 0) { const int e = x == 0 ? E_Wall : p.Border(i, 2); b += e == E_Wall ? "|" : e == E_Door ? ":" : " "; b += " "; b += i == p.start ? 'S' : i == p.exit ? 'E' : p.c[i].stair >= 0 ? ">^<v"[p.c[i].stair] : " cstph"[p.c[i].prop]; b += " "; }
        }
        printf("%s+\n", a.c_str()); if (z >= 0) printf("%s|\n", b.c_str());
    }
}
// A body floods the free space between the boxes.
static void Body(const Plan& p, const Build& b, float R, float tall, bool hides) {
    const float q = 0.25f; const int W = (int)(p.w * kCell / q), H = (int)(p.h * kCell / q);
    std::vector<std::vector<char>> free(p.f, std::vector<char>(W * H, 1)), seen(p.f, std::vector<char>(W * H, 0));
    for (int f = 0; f < p.f; ++f) for (auto& x : b.boxes) {
        if (x.slope >= 0 || x.c.y + x.half.y < f * kTall + 0.35f || x.c.y - x.half.y > f * kTall + tall) continue;
        const int x0 = std::max(0, (int)((x.c.x - x.half.x - R) / q) - 1), x1 = std::min(W - 1, (int)((x.c.x + x.half.x + R) / q) + 1);
        const int z0 = std::max(0, (int)((x.c.z - x.half.z - R) / q) - 1), z1 = std::min(H - 1, (int)((x.c.z + x.half.z + R) / q) + 1);
        for (int z = z0; z <= z1; ++z) for (int X = x0; X <= x1; ++X) {
            const float dx = std::max(0.f, std::fabs(X * q - x.c.x) - x.half.x), dz = std::max(0.f, std::fabs(z * q - x.c.z) - x.half.z);
            if (dx * dx + dz * dz < R * R) free[f][z * W + X] = 0;
        }
    }
    std::deque<std::array<int, 3>> open;
    auto go = [&](int f, int x, int z) { if (x >= 0 && z >= 0 && x < W && z < H && free[f][z * W + x] && !seen[f][z * W + x]) { seen[f][z * W + x] = 1; open.push_back({f, x, z}); } };
    auto at = [&](P3 s, int f) { return std::array<int, 3>{f, (int)std::lround(s.x / q), (int)std::lround(s.z / q)}; };
    const auto s = at(p.Spot(p.start), p.F(p.start)); CHECK(free[s[0]][s[2] * W + s[1]]); go(s[0], s[1], s[2]);
    while (!open.empty()) {
        const auto o = open.front(); open.pop_front();
        const int f = o[0], x = o[1], z = o[2];
        go(f, x + 1, z); go(f, x - 1, z); go(f, x, z + 1); go(f, x, z - 1);
        const int c = p.CellAt({x * q, 0.1f, z * q});
        if (p.f == 2 && c >= 0 && p.c[c].stair >= 0) go(1 - f, x, z);           // on the slope both storeys meet
    }
    const auto d = p.Steps(p.start);
    for (int i = 0; i < (int)p.c.size(); ++i) if (d[i] >= 0 && p.c[i].stair < 0) {
        const auto t = at(p.Spot(i), p.F(i)); const bool ok = seen[t[0]][t[2] * W + t[1]]; CHECK(ok);
        if (!ok && g_failed < 6) { printf("cell %d,%d,%d prop %d R %.2f\n", p.X(i), p.Z(i), p.F(i), p.c[i].prop, R); Draw(p); }
    }
    if (hides) for (auto& h : b.hides) { const int c = p.CellAt(h); if (c >= 0 && d[c] >= 0) { const auto t = at(h, p.F(c)); CHECK(seen[t[0]][t[2] * W + t[1]]); } }
}
static float Volume(const Mesh& m) {
    float v = 0;
    for (size_t t = 0; t < m.t.size(); t += 3) { const P3 a = m.v[m.t[t]], q = m.v[m.t[t + 1]], c = m.v[m.t[t + 2]]; v += (a.x * (q.y * c.z - q.z * c.y) + a.y * (q.z * c.x - q.x * c.z) + a.z * (q.x * c.y - q.y * c.x)) / 6; }
    return v;
}
static bool Whole(float v) { return std::fabs(v / kCell - std::round(v / kCell)) < 0.02f; }
static void House(const Plan& p) {
    std::string why; CHECK(Check(p, why)); if (!why.empty()) printf("%s: %s\n", g_what.c_str(), why.c_str());
    const auto d = p.Steps(p.start); int lost = 0; for (int i = 0; i < (int)p.c.size(); ++i) lost += p.Walk(i) && d[i] < 0;
    CHECK(!lost); if (lost && g_failed < 8) Draw(p);
    for (int i = 0; i < (int)p.c.size(); ++i) for (int j : p.From(i)) { const auto b = p.From(j); CHECK(std::find(b.begin(), b.end(), i) != b.end()); }
    const Build b = Boxes(p); CHECK(b.boxes.size() > 20 && b.boxes.size() < 1500 && !b.lights.empty() && b.lights.size() <= 60);
    Body(p, b, 0.98f, 3.85f, true); Body(p, b, 0.45f, 4.35f, false);           // the player, the enemies
    float vol = 0, want = 0; size_t most = 0; const auto parts = Meshes(b); CHECK(parts.size() < 140);
    for (auto& m : parts) { most = std::max(most, m.m.v.size()); CHECK(m.m.uv.size() == m.m.v.size() * 2 && m.m.t.size() == m.m.v.size() / 4 * 6); vol += Volume(m.m); }
    for (auto& x : b.boxes) want += 8 * x.half.x * x.half.y * x.half.z;
    CHECK(std::fabs(vol - want) < want * 0.02f); CHECK(most < 65000);         // every face looks outwards
    for (auto& x : b.boxes) if (x.slope >= 0) {                                // the steps start on one floor and end on the other
        float q[4]; SlopeRot(x.slope, q); const float dx = (float)kDx[x.slope], dz = (float)kDz[x.slope];
        const P3 lo = Turn(q, {0, x.half.y, -x.half.z + 0.05f}), hi = Turn(q, {0, x.half.y, x.half.z - 0.05f});
        CHECK(std::fabs(x.c.y + lo.y) < 0.03f && std::fabs(x.c.y + hi.y - kTall) < 0.03f);
        CHECK((hi.x - lo.x) * dx + (hi.z - lo.z) * dz > 2 * kCell - 0.05f);
        CHECK(dx != 0 ? Whole(x.c.x + lo.x) : Whole(x.c.z + lo.z));
    }
    Plan r; CHECK(Parse(Text(p), r, &why)); CHECK(Text(r) == Text(p) && r.Steps(r.start) == d && r.start == p.start && r.exit == p.exit);
}
// What a hand does in the editor: whatever it is, the plan stays whole, and the text gives the same one back.
static void Hands() {
    int good = 0, stairs = 0;
    for (uint32_t s = 1; s <= 300; ++s) {
        house::Rng q(s); auto rnd = [&](int n) { return (int)(q.Next() % (uint32_t)n); };
        house::Plan p = house::Generate(s, s % 5, -1); std::string why;
        for (int n = 0; n < 40; ++n) {
            const int i = rnd((int)p.c.size()), x = p.X(i), z = p.Z(i);
            switch (rnd(5)) {
            case 0: house::SetRoom(p, i, rnd(house::kMostRooms)); break;
            case 1: house::SetRoom(p, i, -1); break;
            case 2: stairs += house::PutStair(p, x, z, rnd(4)); break;
            case 3: if (rnd(4) == 0) house::DropStair(p, i); break;
            default: if (p.Walk(i) && p.c[i].stair < 0) { (rnd(2) ? p.start : p.exit) = i; p.c[i].prop = house::PR_None; }
            }
            bool whole = true; for (int k = 0; k < p.w * p.h; ++k) { whole = whole && house::StairWhole(p, k); if (p.f > 1) whole = whole && p.c[k].stair == p.c[k + p.w * p.h].stair; }
            CHECK(whole); CHECK(p.start < 0 || p.Room(p.start)); CHECK(p.exit < 0 || p.Room(p.exit));
        }
        house::Plan b; CHECK(house::Parse(house::Text(p), b)); CHECK(house::Text(b) == house::Text(p));
        if (house::Check(p, why)) { ++good; CHECK(house::Check(b, why)); } else CHECK(!why.empty());
    }
    printf("edited by hand: %d of 300 can be played, %d flights added\n", good, stairs);
}
int main(int argc, char** argv) {
    SetConsoleOutputCP(65001);
    if (argc > 1) g_baseDir = argv[1];
    const bool show = argc > 2;
    for (int m = MP_Manor; m <= MP_Cellar; ++m) { g_what = kMapNames[m]; Plan p; std::string why; CHECK(Make(m, 1, 0, p, why)); if (show) Draw(p); House(p); }
    int two = 0, hides = 0; float dist = 0;
    for (int size = 0; size < 5; ++size) for (uint32_t s = 1; s <= 120; ++s) {
        g_what = "random " + std::to_string(size) + "/" + std::to_string(s); Plan p = Generate(s, size, -1); two += p.f == 2; House(p); dist += p.Steps(p.start)[p.exit];
        for (auto& c : p.c) hides += c.prop == PR_Hide;
        CHECK(Text(Generate(s, size, -1)) == Text(p)); if (show && s == 3) Draw(p);
        g_what = "maze " + std::to_string(size) + "/" + std::to_string(s); p = Maze(s, size); House(p); if (show && s == 3 && size == 2) Draw(p);
    }
    printf("two storeys %d of 600, wardrobes %.1f, start to exit %.1f cells\n", two, hides / 600.f, dist / 600.f); CHECK(two > 150);
    std::set<std::string> kinds; for (uint32_t s = 1; s < 80; ++s) { Plan p; std::string why; CHECK(Make(MP_Any, s, 1, p, why)); kinds.insert(p.name); } CHECK(kinds.size() == 5);
    // ---- damaged texts never break anything
    g_what = "damage"; Rng r(5); const std::string good = ReadyText(MP_Manor);
    for (int i = 0; i < 20000; ++i) {
        std::string t = good; const int n = 1 + r.Int(12);
        for (int k = 0; k < n && t.size() > 60; ++k) { const size_t at = 9 + r.Int((int)t.size() - 10); if (r.Chance(0.3f)) t.erase(at, r.Int(30)); else t[at] = (char)(r.Chance(0.5f) ? '0' + r.Int(10) : 32 + r.Int(95)); }
        Plan p; std::string why; if (Parse(t, p, &why) && Check(p, why)) { Boxes(p); p.Steps(p.start); } ++g_checks;
    }
    // ---- own maps
    g_what = "own";
    { Plan p; std::string why; CHECK(!Make(MP_Own, 1, 1, p, why) && !why.empty()); CreateDirectoryA((g_baseDir + "configs").c_str(), nullptr); CreateDirectoryA(world::Dir().c_str(), nullptr); CHECK(WriteFileUtf8(OwnPath(0), good)); CHECK(Make(MP_Own, 1, 1, p, why) && p.f == 2); }
    { Plan p; std::string why; p.Size(6, 5, 1); for (auto& c : p.c) c.room = 0; CHECK(!Check(p, why)); p.start = 0; p.exit = 0; CHECK(!Check(p, why)); p.exit = 29; CHECK(!Check(p, why)); }
    for (int s = 0; s < SH_Count; ++s) { const Mesh m = ShapeMesh(s); g_what = "shape " + std::to_string(s); CHECK(Volume(m) > 0 && m.v.size() < 3000); }
    Hands();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
