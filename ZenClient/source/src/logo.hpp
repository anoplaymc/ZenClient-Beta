// ZenClient - the logo: a letter Z on a disc with a ring and a glow, drawn after the picture "Z app icon.png" (1024 x 1024,
// middle 512, disc 320, ring 354). It stands for the first letter of "ZenClient" in the launcher and in the menu.
#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>

enum LogoLook { LL_Picture, LL_Accent, LL_Old, LL_Count };
constexpr float kLogoRing = 358.f / 320.f;       // the outer edge of the ring, in radiuses of the disc
constexpr ImU32 kLogoGreen = IM_COL32(69, 222, 140, 255), kLogoDark = IM_COL32(11, 14, 17, 255);

// The letter Z of the logo is exactly as high as the radius of the disc: with R = LogoFit it is as high as the text beside it.
inline float LogoFit(ImFont* f, float fs, float* mid = nullptr) {
    const ImFontGlyph* g = f->FindGlyph('Z');
    const float k = fs / f->FontSize;
    float a = g ? g->Y0 * k : 0, b = g ? g->Y1 * k : 0;
    if (b - a < fs * 0.2f) { a = fs * 0.2f; b = fs * 0.8f; }
    if (mid) *mid = (a + b) * 0.5f;
    return b - a;
}
// c = the middle, R = the radius of the disc.
inline void DrawLogo(ImDrawList* dl, ImVec2 c, float R, ImU32 disc, float alpha, float glow = 1.f, bool ring = true) {
    alpha = std::clamp(alpha, 0.f, 1.f);
    if (alpha <= 0.002f || R < 1.f) return;
    auto with = [&](ImU32 v, float a) { return (v & ~IM_COL32_A_MASK) | (ImU32)(std::clamp(a * alpha, 0.f, 1.f) * 255.f + 0.5f) << IM_COL32_A_SHIFT; };
    const ImVec4 d = ImGui::ColorConvertU32ToFloat4(disc);
    const ImU32 letter = 0.299f * d.x + 0.587f * d.y + 0.114f * d.z > 0.42f ? kLogoDark : IM_COL32(255, 255, 255, 255);
    if (glow > 0.01f) {
        static const float at[][2] = {{0.98f, 0.43f}, {1.06f, 0.29f}, {1.13f, 0.18f}, {1.21f, 0.11f}, {1.32f, 0.055f}, {1.46f, 0.02f}, {1.62f, 0.f}};      // measured on the picture
        const int rows = IM_ARRAYSIZE(at), n = 48;
        dl->PrimReserve((rows - 1) * n * 6, rows * n);
        const ImDrawIdx i0 = (ImDrawIdx)dl->_VtxCurrentIdx;
        const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
        for (int r = 0; r + 1 < rows; ++r) for (int i = 0; i < n; ++i) {
            const int p = r * n + i, q = r * n + (i + 1) % n;
            for (int v : {p, q, q + n, p, q + n, p + n}) dl->PrimWriteIdx((ImDrawIdx)(i0 + v));
        }
        for (auto& r : at) for (int i = 0; i < n; ++i) { const float an = i * IM_PI * 2 / n; dl->PrimWriteVtx(ImVec2(c.x + std::cos(an) * R * r[0], c.y + std::sin(an) * R * r[0]), uv, with(disc, r[1] * glow)); }
    }
    if (ring) dl->AddCircle(c, R * 354.f / 320.f, with(disc, 0.30f), 64, std::max(1.f, R * 8.f / 320.f));
    dl->AddCircleFilled(c, R, with(disc, 1.f), 64);
    static const float z[][2] = {{-122, -160}, {122, -160}, {122, -121}, {-38, 106}, {122, 106}, {122, 160}, {-122, 160}, {-122, 121}, {38, -106}, {-122, -106}};
    ImVec2 p[IM_ARRAYSIZE(z)];
    for (int i = 0; i < IM_ARRAYSIZE(z); ++i) p[i] = ImVec2(c.x + z[i][0] * R / 320.f, c.y + z[i][1] * R / 320.f);
    dl->AddConcavePolyFilled(p, IM_ARRAYSIZE(z), with(letter, 1.f));
}
