// ZenClient - the shaders without the game: a small room is traced on the processor (colour and a depth buffer like the one
// of Unity), the real shaders.cpp works over it, the pictures are saved and checked.
//   shaders_test.exe <dir> [warp]
#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../src/shaders.hpp"
#include "../src/state.hpp"
#include "../src/log.hpp"

static int g_checks = 0, g_bad = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_bad; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
static ID3D11Device* dev; static ID3D11DeviceContext* ctx; static ID3D11Debug* dbg; static ID3D11InfoQueue* info;

struct P { float x, y, z; };
static P operator+(P a, P b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static P operator-(P a, P b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static P operator*(P a, float k) { return {a.x * k, a.y * k, a.z * k}; }
static float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static P norm(P a) { return a * (1 / std::sqrt(dot(a, a))); }

struct Box { P lo, hi, col; int tex; };
// room 8 x 3 x 8 with a window in the wall z = 8, a table and a box; outside the window there is the sky
static const Box kBoxes[] = {
    {{-4, -0.2f, 0}, {4, 0, 8}, {0.36f, 0.28f, 0.20f}, 1}, {{-4, 3, 0}, {4, 3.2f, 8}, {0.30f, 0.27f, 0.24f}, 1},
    {{-4.2f, 0, 0}, {-4, 3, 8}, {0.55f, 0.36f, 0.26f}, 2}, {{4, 0, 0}, {4.2f, 3, 8}, {0.55f, 0.36f, 0.26f}, 2}, {{-4, 0, -0.2f}, {4, 3, 0}, {0.5f, 0.42f, 0.35f}, 2},
    {{-4, 0, 8}, {-1.5f, 3, 8.2f}, {0.55f, 0.36f, 0.26f}, 2}, {{1.5f, 0, 8}, {4, 3, 8.2f}, {0.55f, 0.36f, 0.26f}, 2}, {{-1.5f, 0, 8}, {1.5f, 0.9f, 8.2f}, {0.55f, 0.36f, 0.26f}, 2}, {{-1.5f, 2.4f, 8}, {1.5f, 3, 8.2f}, {0.55f, 0.36f, 0.26f}, 2}, {{-0.05f, 0.9f, 8.05f}, {0.05f, 2.4f, 8.12f}, {0.3f, 0.2f, 0.12f}, 0},
    {{1.2f, 0.85f, 4}, {3.2f, 0.95f, 5.4f}, {0.42f, 0.30f, 0.18f}, 1}, {{1.3f, 0, 4.1f}, {1.4f, 0.85f, 4.2f}, {0.3f, 0.2f, 0.12f}, 0}, {{3.0f, 0, 4.1f}, {3.1f, 0.85f, 4.2f}, {0.3f, 0.2f, 0.12f}, 0}, {{1.3f, 0, 5.2f}, {1.4f, 0.85f, 5.3f}, {0.3f, 0.2f, 0.12f}, 0}, {{3.0f, 0, 5.2f}, {3.1f, 0.85f, 5.3f}, {0.3f, 0.2f, 0.12f}, 0},
    {{-3.2f, 0, 5}, {-2.2f, 1.1f, 6}, {0.22f, 0.25f, 0.33f}, 0}};
static bool Hit(P o, P d, float& best, P* n, int* id) {
    bool any = false;
    for (int i = 0; i < (int)std::size(kBoxes); ++i) {
        const float* O = &o.x; const float* D = &d.x; const float *L = &kBoxes[i].lo.x, *H = &kBoxes[i].hi.x;
        float a = 0, b = 1e9f; int ax = -1;
        for (int k = 0; k < 3; ++k) {
            if (std::fabs(D[k]) < 1e-9f) { if (O[k] < L[k] || O[k] > H[k]) { a = 1; b = 0; } continue; }
            float t0 = (L[k] - O[k]) / D[k], t1 = (H[k] - O[k]) / D[k]; if (t0 > t1) std::swap(t0, t1);
            if (t0 > a) { a = t0; ax = k; } b = std::min(b, t1);
        }
        if (a <= b && ax >= 0 && a > 1e-3f && a < best) { best = a; any = true; if (id) *id = i; if (n) { *n = {0, 0, 0}; (&n->x)[ax] = D[ax] > 0 ? -1.f : 1.f; } }
    }
    return any;
}
static float Grain(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }

struct Scene { int w, h; std::vector<uint32_t> col; std::vector<float> z; shd::Frame f; };
static Scene Trace(int w, int h, P cam, float yaw, float pitch, bool sunlit, float dark = 1.f) {
    Scene s{w, h, std::vector<uint32_t>(w * h), std::vector<float>(w * h), {}};
    P f{std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)}, r{std::cos(yaw), 0, -std::sin(yaw)}, u{f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x};
    const float ty = std::tan(35 * 0.0174533f), tx = ty * w / h, n = 0.01f, fr = 65.f; const P sun = norm({-0.25f, 0.45f, 0.86f});
    memcpy(s.f.pos, &cam, 12); memcpy(s.f.right, &r, 12); memcpy(s.f.up, &u, 12); memcpy(s.f.fwd, &f, 12); memcpy(s.f.sun, &sun, 12);
    s.f.tanY = ty; s.f.nearZ = n; s.f.farZ = fr; s.f.sunOn = sunlit; s.f.ok = true;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        P d = f + r * (((x + 0.5f) / w * 2 - 1) * tx) + u * ((1 - (y + 0.5f) / h * 2) * ty);
        float t = 1e9f; P nn, c; int id = 0;
        if (Hit(cam, d, t, &nn, &id)) {
            P p = cam + d * t; c = kBoxes[id].col;
            float a = nn.y ? p.x : p.x + p.z, b = nn.y ? p.z : p.y;
            if (kBoxes[id].tex == 1) { c = c * (0.75f + 0.5f * Grain((int)std::floor(a * 60), (int)std::floor(b * 3))); if (a * 5 - std::floor(a * 5) < 0.04f) c = c * 0.4f; }
            if (kBoxes[id].tex == 2) c = c * (Grain((int)std::floor(a * 30), (int)std::floor(b * 30)) > 0.9f ? 1.35f : 1.f);
            float l = 0.42f + 0.10f * nn.y + 0.05f * nn.x, st = 1e9f;
            if (sunlit && dot(nn, sun) > 0 && !Hit(p + nn * 0.002f, sun, st, nullptr, nullptr)) l += 1.5f * dot(nn, sun);
            c = c * (l * dark); s.z[y * w + x] = n * (fr - t) / (t * (fr - n));       // reversed, as Unity has it
        } else { float k = std::max(0.f, norm(d).y); c = P{0.62f, 0.76f, 0.95f} * (1 - k * 0.5f); c = c * dark; s.z[y * w + x] = 0; }
        auto q = [](float v) { return (uint32_t)(std::clamp(v, 0.f, 1.f) * 255 + 0.5f); };
        s.col[y * w + x] = q(c.x) | q(c.y) << 8 | q(c.z) << 16 | 0xFF000000u;
    }
    return s;
}

static void Save(const std::string& path, int w, int h, const std::vector<uint32_t>& p) {
    IWICImagingFactory* f = nullptr; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)); if (!f) return;
    IWICStream* s; f->CreateStream(&s); s->InitializeFromFilename(std::wstring(path.begin(), path.end()).c_str(), GENERIC_WRITE);
    IWICBitmapEncoder* e; f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e); e->Initialize(s, WICBitmapEncoderNoCache);
    IWICBitmapFrameEncode* fr; e->CreateNewFrame(&fr, nullptr); fr->Initialize(nullptr); fr->SetSize(w, h);
    WICPixelFormatGUID g = GUID_WICPixelFormat24bppBGR; fr->SetPixelFormat(&g);
    std::vector<BYTE> b(w * h * 3); for (int i = 0; i < w * h; ++i) { b[i * 3] = p[i] >> 16; b[i * 3 + 1] = p[i] >> 8; b[i * 3 + 2] = p[i]; }
    fr->WritePixels(h, w * 3, (UINT)b.size(), b.data()); fr->Commit(); e->Commit(); fr->Release(); e->Release(); s->Release(); f->Release();
}

// The target of the camera as the game has it: any format, with or without smoothing; the depth is written by a shader.
struct Rig {
    int w, h, ms; DXGI_FORMAT fmt; ID3D11Texture2D *t = nullptr, *z = nullptr; ID3D11RenderTargetView* rtv = nullptr; ID3D11DepthStencilView* dsv = nullptr;
    ID3D11VertexShader* vs = nullptr; ID3D11PixelShader* ps = nullptr; ID3D11DepthStencilState* ds = nullptr;
};
#include <d3dcompiler.h>
static Rig Make(int w, int h, DXGI_FORMAT fmt, int ms, DXGI_FORMAT ztex, DXGI_FORMAT zview) {
    Rig r{w, h, ms, fmt};
    D3D11_TEXTURE2D_DESC d{}; d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1; d.SampleDesc.Count = ms; d.Format = fmt; d.BindFlags = D3D11_BIND_RENDER_TARGET;
    dev->CreateTexture2D(&d, nullptr, &r.t); dev->CreateRenderTargetView(r.t, nullptr, &r.rtv);
    d.Format = ztex; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; dev->CreateTexture2D(&d, nullptr, &r.z);
    D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = zview; dv.ViewDimension = ms > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D; dev->CreateDepthStencilView(r.z, &dv, &r.dsv);
    static const char code[] = "Texture2D c:register(t0);Texture2D z:register(t1);float4 vs(uint i:SV_VertexID):SV_POSITION{float2 u=float2((i<<1)&2,i&2);return float4(u*float2(2,-2)+float2(-1,1),0,1);}struct O{float4 c:SV_TARGET;float d:SV_DEPTH;};O ps(float4 p:SV_POSITION){O o;o.c=c.Load(int3(p.xy,0));o.d=z.Load(int3(p.xy,0)).r;return o;}";
    ID3DBlob *b = nullptr, *e = nullptr;
    D3DCompile(code, sizeof code - 1, 0, 0, 0, "vs", "vs_5_0", 0, 0, &b, &e); dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), 0, &r.vs); b->Release();
    D3DCompile(code, sizeof code - 1, 0, 0, 0, "ps", "ps_5_0", 0, 0, &b, &e); dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), 0, &r.ps); b->Release();
    D3D11_DEPTH_STENCIL_DESC dd{}; dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_ALWAYS; dev->CreateDepthStencilState(&dd, &r.ds);
    CHECK(r.rtv && r.dsv && r.vs && r.ps);
    return r;
}
static void Free(Rig& r) { r.t->Release(); r.z->Release(); r.rtv->Release(); r.dsv->Release(); r.vs->Release(); r.ps->Release(); r.ds->Release(); }
static void Put(Rig& r, const Scene& s) {
    D3D11_TEXTURE2D_DESC d{}; d.Width = s.w; d.Height = s.h; d.MipLevels = d.ArraySize = 1; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D *a, *b; ID3D11ShaderResourceView* v[2]; D3D11_SUBRESOURCE_DATA i{s.col.data(), (UINT)s.w * 4, 0};
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; dev->CreateTexture2D(&d, &i, &a); i.pSysMem = s.z.data(); d.Format = DXGI_FORMAT_R32_FLOAT; dev->CreateTexture2D(&d, &i, &b);
    dev->CreateShaderResourceView(a, 0, &v[0]); dev->CreateShaderResourceView(b, 0, &v[1]);
    D3D11_VIEWPORT vp{0, 0, (float)s.w, (float)s.h, 0, 1};
    ctx->ClearState(); ctx->OMSetRenderTargets(1, &r.rtv, r.dsv); ctx->OMSetDepthStencilState(r.ds, 3); ctx->RSSetViewports(1, &vp); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(r.vs, 0, 0); ctx->PSSetShader(r.ps, 0, 0); ctx->PSSetShaderResources(0, 2, v); ctx->Draw(3, 0);
    a->Release(); b->Release(); v[0]->Release(); v[1]->Release();
}
static std::vector<uint32_t> Read(Rig& r) {
    ID3D11Texture2D *src = r.t, *one = nullptr, *st = nullptr; D3D11_TEXTURE2D_DESC d; r.t->GetDesc(&d); d.SampleDesc.Count = 1; d.BindFlags = 0;
    if (r.ms > 1) { dev->CreateTexture2D(&d, 0, &one); ctx->ResolveSubresource(one, 0, src, 0, r.fmt); src = one; }
    d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; dev->CreateTexture2D(&d, 0, &st); ctx->CopyResource(st, src);
    D3D11_MAPPED_SUBRESOURCE m; std::vector<uint32_t> o(r.w * r.h);
    if (SUCCEEDED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) { for (int y = 0; y < r.h; ++y) memcpy(&o[y * r.w], (char*)m.pData + y * m.RowPitch, r.w * 4); ctx->Unmap(st, 0); }
    st->Release(); if (one) one->Release(); return o;
}
static float LumOf(uint32_t c) { return ((c & 255) * 0.299f + (c >> 8 & 255) * 0.587f + (c >> 16 & 255) * 0.114f) / 255; }
static float Mean(const std::vector<uint32_t>& p, int w, int x0, int y0, int x1, int y1) { double s = 0; int n = 0; for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { s += LumOf(p[y * w + x]); ++n; } return (float)(s / std::max(1, n)); }
static float Diff(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) { double s = 0; for (size_t i = 0; i < a.size(); ++i) s += std::fabs(LumOf(a[i]) - LumOf(b[i])); return (float)(s / a.size()); }
static int Complaints(const char* where) {
    if (!info) return 0;
    int n = 0;
    for (UINT64 i = 0; i < info->GetNumStoredMessages(); ++i) { SIZE_T z = 0; info->GetMessage(i, 0, &z); std::vector<char> b(z); auto* m = (D3D11_MESSAGE*)b.data(); info->GetMessage(i, m, &z); if (m->Severity <= D3D11_MESSAGE_SEVERITY_WARNING) { if (++n < 6) printf("  d3d (%s): %s\n", where, m->pDescription); } }
    info->ClearStoredMessages(); return n;
}

int main(int argc, char** argv) {
    CoInitialize(nullptr);
    const std::string dir = argc > 1 ? std::string(argv[1]) + "\\" : ""; const bool warp = argc > 2;
    zlog::Init(dir + "log.txt");
    HRESULT hr = D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_DEBUG, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    if (FAILED(hr)) { printf("no debug layer\n"); D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx); }
    else dev->QueryInterface(__uuidof(ID3D11InfoQueue), (void**)&info);
    if (!dev) { printf("no device\n"); return 1; }
    const int W = 1280, H = 720;
    const P cam{-1.0f, 1.6f, 0.9f};
    Scene lit = Trace(W, H, cam, 0.12f, -0.12f, true), dull = Trace(W, H, cam, 0.12f, -0.12f, false), cellar = Trace(W, H, cam, 0.12f, -0.12f, false, 0.06f);
    Save(dir + "0_before.png", W, H, lit.col); Save(dir + "0_nosun.png", W, H, dull.col);

    // ---- ready looks
    Rig r = Make(W, H, DXGI_FORMAT_R8G8B8A8_UNORM, 1, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT);
    Config c; CHECK(shd::PresetIs(c) == 0);
    auto shoot = [&](Rig& g, const Scene& s, const Config& k, int frames = 3) { bool ok = true; static float t = 1.f; for (int i = 0; i < frames; ++i) { Put(g, s); ok = shd::Run(ctx, s.f, k, t, 1 / 60.f) && ok; t += 1 / 60.f; } CHECK(ok); return Read(g); };
    auto base = shoot(r, lit, c, 1);
    if (!shd::g_error.empty()) { printf("%s\n", shd::g_error.c_str()); return 1; }
    CHECK(shd::Now() == shd::SS_Full);
    for (int i = 0; i < shd::Presets(); ++i) {
        Config k; shd::PresetSet(i, k); CHECK(shd::PresetIs(k) == i);
        Scene s = k.shSun ? lit : dull; auto p = shoot(r, s, k, 8); Save(dir + "look" + std::to_string(i) + ".png", W, H, p);
        const float m = Mean(p, W, 0, 0, W, H); printf("%-14s brightness %.3f (before %.3f)\n", std::to_string(i).c_str(), m, Mean(s.col, W, 0, 0, W, H));
        CHECK(m > 0.08f && m < 0.75f); CHECK(Diff(p, s.col) > 0.01f);
    }
    // ---- every effect alone does what its name says
    auto none = [] { Config k; k.shAo = k.shBounce = k.shHaze = k.shHazeFloor = k.shWet = k.shBloom = k.shMotion = k.shSharp = k.shRelief = k.shRays = k.shAdapt = k.shWarm = k.shVignette = k.shGrain = k.shAberr = k.shTape = 0; k.shTone = 0; k.shExposure = k.shContrast = k.shSat = 1; return k; };
    Scene noSun = lit; noSun.f.sunOn = false;
    auto zero = shoot(r, noSun, none()); printf("all off: difference %.5f\n", Diff(zero, lit.col)); CHECK(Diff(zero, lit.col) < 0.003f);
    { Config k = none(); k.shAo = 1.f; auto p = shoot(r, noSun, k); Save(dir + "e_ao.png", W, H, p);
      const float open_ = Mean(p, W, 560, 560, 760, 700) / Mean(zero, W, 560, 560, 760, 700); int cx = 0, cy = 0; float low = 1;       // the darkest block is near a corner, the open floor stays
      for (int y = 0; y + 20 < H; y += 20) for (int x = 0; x + 20 < W; x += 20) { float q = Mean(p, W, x, y, x + 20, y + 20) / std::max(0.02f, Mean(zero, W, x, y, x + 20, y + 20)); if (q < low) { low = q; cx = x; cy = y; } }
      printf("corners: open floor x%.3f, darkest x%.3f at %d,%d\n", open_, low, cx, cy); CHECK(open_ > 0.93f && low < 0.85f);
      float a = 9, b = 0; for (int x = 60; x < 280; x += 4) { float q = Mean(p, W, x, 260, x + 4, 330) / Mean(zero, W, x, 260, x + 4, 330); a = std::min(a, q); b = std::max(b, q); } printf("flat wall: x%.3f..%.3f\n", a, b); CHECK(b - a < 0.05f); }        // no stripes
    { Config k = none(); k.shHaze = 1.5f; auto p = shoot(r, noSun, k); Save(dir + "e_haze.png", W, H, p); CHECK(Diff(p, zero) > 0.01f);
      auto d0 = shoot(r, cellar, none()), d1 = shoot(r, cellar, k); printf("haze in the dark: %.4f -> %.4f\n", Mean(d0, W, 0, 0, W, H), Mean(d1, W, 0, 0, W, H)); CHECK(Mean(d1, W, 0, 0, W, H) < 0.12f); }
    { Config k = none(); k.shHazeFloor = 1.5f; auto p = shoot(r, noSun, k); Save(dir + "e_floor.png", W, H, p); }
    { Config k = none(); k.shRays = 1.f; auto p = shoot(r, lit, k), z = shoot(r, lit, none()); Save(dir + "e_rays.png", W, H, p); CHECK(Mean(p, W, 0, 0, W, H) > Mean(z, W, 0, 0, W, H) + 0.01f); }
    { Config k = none(); k.shWet = 1.f; auto p = shoot(r, noSun, k); Save(dir + "e_wet.png", W, H, p); printf("wet: %.4f, ceiling %.4f\n", Diff(p, zero), std::fabs(Mean(p, W, 300, 0, 900, 90) - Mean(zero, W, 300, 0, 900, 90))); CHECK(Diff(p, zero) > 0.003f && std::fabs(Mean(p, W, 300, 0, 900, 90) - Mean(zero, W, 300, 0, 900, 90)) < 0.004f); }
    { Config k = none(); k.shBounce = 2.f; auto p = shoot(r, noSun, k); Save(dir + "e_bounce.png", W, H, p); CHECK(Mean(p, W, 0, 0, W, H) > Mean(zero, W, 0, 0, W, H)); }
    { Config k = none(); k.shRelief = 1.f; auto p = shoot(r, lit, k); Save(dir + "e_relief.png", W, H, p); }
    { Config k = none(); k.shBloom = 2.f; auto p = shoot(r, noSun, k); CHECK(Mean(p, W, 0, 0, W, H) > Mean(zero, W, 0, 0, W, H) + 0.005f); }
    { Config k = none(); k.shSat = 0.f; auto p = shoot(r, noSun, k); int bad = 0; for (auto q : p) bad += abs((int)(q & 255) - (int)(q >> 16 & 255)) > 2; CHECK(bad == 0); }
    { Config k; k.shSplit = true; k.shAberr = 0; auto p = shoot(r, lit, k); double e = 0; for (int y = 0; y < H; ++y) for (int x = W / 2 + 2; x < W; ++x) e += p[y * W + x] != lit.col[y * W + x]; printf("compare: %.0f points of the right half differ\n", e); CHECK(e == 0); Save(dir + "e_split.png", W, H, p); }
    // motion: a turned camera smears, a still one and a jump do not
    { Config k = none(); k.shMotion = 1.f; auto still = shoot(r, noSun, k, 3); CHECK(Diff(still, zero) < 0.002f);
      Scene t = noSun; const float a = 0.05f; float* R = t.f.right; float* F = t.f.fwd; float r0[3], f0[3]; memcpy(r0, R, 12); memcpy(f0, F, 12); for (int i = 0; i < 3; ++i) { F[i] = f0[i] * std::cos(a) + r0[i] * std::sin(a); R[i] = r0[i] * std::cos(a) - f0[i] * std::sin(a); }
      Put(r, noSun); shd::Run(ctx, noSun.f, k, 100.f, 1 / 60.f); Put(r, noSun); shd::Run(ctx, t.f, k, 100.02f, 1 / 60.f); auto p = Read(r); Save(dir + "e_motion.png", W, H, p); printf("motion: %.4f\n", Diff(p, zero)); CHECK(Diff(p, zero) > 0.01f);
      Scene j = noSun; j.f.pos[0] += 5; Put(r, noSun); shd::Run(ctx, noSun.f, k, 101.f, 1 / 60.f); Put(r, noSun); shd::Run(ctx, j.f, k, 101.02f, 1 / 60.f); CHECK(Diff(Read(r), zero) < 0.002f); }
    // ---- the state of the game comes back
    { Put(r, lit); ID3D11RenderTargetView* a[2]; ID3D11DepthStencilView* z[2]; D3D11_VIEWPORT v[2]; ID3D11VertexShader* vs[2]; ID3D11PixelShader* ps[2]; ID3D11ShaderResourceView* sr[2]; ID3D11DepthStencilState* ds[2]; UINT ref[2]; D3D11_PRIMITIVE_TOPOLOGY tp[2];
      for (int i = 0; i < 2; ++i) { UINT n = 1; if (i) shd::Run(ctx, lit.f, c, 200.f, 1 / 60.f); ctx->OMGetRenderTargets(1, &a[i], &z[i]); ctx->RSGetViewports(&n, &v[i]); ctx->VSGetShader(&vs[i], 0, 0); ctx->PSGetShader(&ps[i], 0, 0); ctx->PSGetShaderResources(0, 1, &sr[i]); ctx->OMGetDepthStencilState(&ds[i], &ref[i]); ctx->IAGetPrimitiveTopology(&tp[i]); }
      CHECK(a[0] == a[1] && z[0] == z[1] && !memcmp(&v[0], &v[1], sizeof v[0]) && vs[0] == vs[1] && ps[0] == ps[1] && sr[0] == sr[1] && ds[0] == ds[1] && ref[0] == ref[1] && tp[0] == tp[1]);
      for (int i = 0; i < 2; ++i) { a[i]->Release(); z[i]->Release(); vs[i]->Release(); ps[i]->Release(); if (sr[i]) sr[i]->Release(); if (ds[i]) ds[i]->Release(); } }
    const int before = Complaints("main"); CHECK(before == 0);
    // ---- other targets: smoothing, wide colours, every kind of depth, odd sizes
    auto ref = shoot(r, lit, c, 6);
    const struct { DXGI_FORMAT f; int ms; DXGI_FORMAT z, zv; const char* n; } kinds[] = {
        {DXGI_FORMAT_R8G8B8A8_UNORM, 4, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT, "x4 d24"}, {DXGI_FORMAT_R8G8B8A8_UNORM, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_D24_UNORM_S8_UINT, "d24s8"},
        {DXGI_FORMAT_R8G8B8A8_UNORM, 1, DXGI_FORMAT_R32G8X24_TYPELESS, DXGI_FORMAT_D32_FLOAT_S8X24_UINT, "d32s8"}, {DXGI_FORMAT_R8G8B8A8_UNORM, 2, DXGI_FORMAT_D32_FLOAT, DXGI_FORMAT_D32_FLOAT, "x2 d32"}, {DXGI_FORMAT_R8G8B8A8_UNORM, 8, DXGI_FORMAT_D32_FLOAT_S8X24_UINT, DXGI_FORMAT_D32_FLOAT_S8X24_UINT, "x8 d32s8"}};
    for (auto& k : kinds) { Rig g = Make(W, H, k.f, k.ms, k.z, k.zv); auto p = shoot(g, lit, c, 6); const float e = Diff(p, ref); printf("%s: difference %.4f\n", k.n, e); CHECK(e < 0.012f && shd::Now() == shd::SS_Full); Free(g); }
    { Rig g = Make(W, H, DXGI_FORMAT_R16G16B16A16_FLOAT, 1, DXGI_FORMAT_R32_TYPELESS, DXGI_FORMAT_D32_FLOAT); Put(g, lit); CHECK(shd::Run(ctx, lit.f, c, 300.f, 0.016f)); shd::Frame lin = lit.f; lin.linear = true; Put(g, lit); CHECK(shd::Run(ctx, lin, c, 300.1f, 0.016f)); Free(g); }
    { Rig g = Make(W, H, DXGI_FORMAT_R8_UNORM, 1, DXGI_FORMAT_R32_TYPELESS, DXGI_FORMAT_D32_FLOAT); Put(g, lit); CHECK(!shd::Run(ctx, lit.f, c, 301.f, 0.016f)); CHECK(shd::Now() != shd::SS_Failed); Free(g); }
    for (auto [w, h] : {std::pair{1366, 768}, {801, 603}, {2560, 1080}, {70, 66}}) { Scene s = Trace(w, h, cam, 0.12f, -0.12f, true); Rig g = Make(w, h, DXGI_FORMAT_B8G8R8A8_UNORM, 1, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT); shoot(g, s, c, 2); Free(g); }
    // ---- without the camera: over the finished picture
    { Put(r, lit); ctx->OMSetRenderTargets(0, 0, 0); CHECK(shd::Run(ctx, shd::Frame{}, c, 400.f, 0.016f, r.rtv) && shd::Now() == shd::SS_Flat); auto p = Read(r); Save(dir + "flat.png", W, H, p); CHECK(Diff(p, lit.col) > 0.01f); }
    { Put(r, lit); ctx->OMSetRenderTargets(0, 0, 0); CHECK(!shd::Run(ctx, lit.f, c, 401.f, 0.016f)); }
    CHECK(Complaints("others") == 0);
    // ---- strange settings do not break the picture
    { srand(5); auto u = [](float a, float b) { return a + (b - a) * (rand() % 1001) / 1000.f; };
      for (int i = 0; i < 120; ++i) { Config k; k.shQuality = rand() % 3; k.shTone = rand() % 3; k.shRays = u(0, 1.5f); k.shAo = u(0, 2); k.shAoR = u(0.1f, 2); k.shBounce = u(0, 2); k.shHaze = u(0, 2); k.shHazeFloor = u(0, 2); k.shWet = u(0, 1); k.shBloom = u(0, 2); k.shBloomFrom = u(0.2f, 1.5f); k.shMotion = u(0, 1.5f); k.shSharp = u(0, 1); k.shRelief = u(0, 1); k.shExposure = u(0.3f, 2); k.shAdapt = u(0, 1); k.shContrast = u(0.6f, 1.8f); k.shSat = u(0, 2); k.shWarm = u(-1, 1); k.shTape = u(0, 1);
        Scene s = i % 3 ? lit : cellar; s.f.pos[0] += u(-0.1f, 0.1f); if (i % 7 == 0) s.f.sun[0] = -s.f.fwd[0], s.f.sun[1] = -s.f.fwd[1], s.f.sun[2] = -s.f.fwd[2]; if (i % 11 == 0) s.f.tanY = 2.1f; Put(r, s); if (!shd::Run(ctx, s.f, k, 500 + i / 60.f, i % 5 ? 1 / 60.f : 0.f)) { CHECK(false); break; }
        if (i % 10 == 0) { auto p = Read(r); const float m = Mean(p, W, 0, 0, W, H); if (!(m > 0.002f && m < 0.995f)) printf("step %d: brightness %.3f\n", i, m); CHECK(m > 0.002f && m < 0.995f); } }
      auto again = shoot(r, lit, c, 90); CHECK(Diff(again, ref) < 0.03f); }            // no poison is left in the history
    // ---- price at 1080p
    if (!warp) { Scene s = Trace(1920, 1080, cam, 0.12f, -0.12f, true); Rig g = Make(1920, 1080, DXGI_FORMAT_R8G8B8A8_UNORM, 1, DXGI_FORMAT_R24G8_TYPELESS, DXGI_FORMAT_D24_UNORM_S8_UINT);
      for (int q = 0; q < 3; ++q) for (int all = 0; all < 2; ++all) { shd::Shutdown(); Config k; k.shQuality = q; if (all) { k.shWet = 1; k.shMotion = 1.5f; } for (int i = 0; i < 160; ++i) { Put(g, s); s.f.pos[0] = cam.x + (all ? 0.02f * (i & 1) : 0); shd::Run(ctx, s.f, k, 600 + q * 10 + i / 60.f, 1 / 60.f); ctx->Flush(); Sleep(2); } printf("1920x1080 quality %d%s: %.2f ms\n", q, all ? " everything on" : "", shd::Cost()); }
      Free(g); }
    Free(r); shd::Shutdown(); ctx->ClearState(); ctx->Flush();
    printf("%d checks, %d failed\n", g_checks, g_bad);
    return g_bad != 0;
}
