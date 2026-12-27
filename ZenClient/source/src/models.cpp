#include "models.hpp"
#include "state.hpp"
#include "log.hpp"
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace models {

const Bone kBone[kBones] = {
    {"Bip01 Head", 9, {0.0f, -0.02594f, -0.99966f, 194.234f, 0.0f, -0.99966f, 0.02594f, -2.26303f, -1.0f, 0.0f, 0.0f, 0.1426f}},
    {"Bip01 L Calf", 7, {0.23026f, -0.05707f, 0.97145f, -58.1623f, -0.01316f, -0.99837f, -0.05553f, 3.12831f, 0.97304f, 0.0f, -0.23064f, 36.6908f}},
    {"Bip01 L Clavicle", 9, {0.9873f, 0.0f, 0.15883f, -20.9887f, 0.0f, 1.0f, 0.0f, -2.77663f, -0.15883f, 0.0f, 0.9873f, -180.848f}},
    {"Bip01 L Finger0", 6, {0.81889f, 0.55098f, 0.16074f, 66.2638f, -0.57345f, 0.77369f, 0.26935f, -102.773f, 0.02405f, -0.31275f, 0.94953f, -165.277f}},
    {"Bip01 L Foot", 1, {0.0f, 0.0f, 1.0f, -14.5392f, 0.0f, -1.0f, 0.0f, 2.7764f, 1.0f, 0.0f, 0.0f, 34.2612f}},
    {"Bip01 L Forearm", 8, {0.9956f, 0.08727f, 0.03404f, 46.5075f, -0.0884f, 0.99553f, 0.03314f, -11.5895f, -0.031f, -0.03601f, 0.99887f, -179.828f}},
    {"Bip01 L Hand", 5, {0.99818f, -0.00752f, 0.05977f, 92.6016f, 0.06023f, 0.14478f, -0.98763f, 181.235f, -0.00123f, 0.98944f, 0.14497f, -22.3586f}},
    {"Bip01 L Thigh", 18, {0.23026f, 0.05708f, 0.97145f, -110.226f, 0.01316f, -0.99837f, 0.05554f, -3.52053f, 0.97304f, 0.0f, -0.23064f, 36.6908f}},
    {"Bip01 L UpperArm", 2, {0.99765f, 0.06001f, 0.03312f, 17.2614f, -0.06113f, 0.99755f, 0.03406f, -10.3129f, -0.031f, -0.03601f, 0.99887f, -179.828f}},
    {"Bip01 Neck", 20, {0.0f, 0.0f, -1.0f, 181.886f, 0.0f, -1.0f, 0.0f, 2.78646f, -1.0f, 0.0f, 0.0f, 0.14261f}},
    {"Bip01 R Calf", 16, {-0.23684f, -0.00044f, 0.97154f, -57.8559f, 0.0001f, -1.0f, -0.00043f, 2.77086f, 0.97155f, 0.0f, 0.23684f, -37.6709f}},
    {"Bip01 R Clavicle", 9, {-0.98063f, 0.0f, 0.19585f, -27.4948f, 0.0f, 1.0f, 0.0f, -2.77663f, -0.19585f, 0.0f, -0.98063f, 179.986f}},
    {"Bip01 R Finger0", 15, {-0.81202f, 0.48333f, 0.32714f, 38.2352f, 0.56979f, 0.77786f, 0.26508f, -102.644f, -0.12635f, 0.40165f, -0.90703f, 175.735f}},
    {"Bip01 R Foot", 10, {0.0f, 0.0f, 1.0f, -14.5294f, 0.0f, -1.0f, 0.0f, 2.76833f, 1.0f, 0.0f, 0.0f, -35.2322f}},
    {"Bip01 R Forearm", 17, {-0.99823f, 0.04927f, 0.03317f, 48.9949f, 0.0496f, 0.99873f, 0.00932f, -3.92446f, -0.03267f, 0.01095f, -0.9994f, 179.548f}},
    {"Bip01 R Hand", 14, {-0.99942f, 0.029f, 0.01761f, 99.3181f, -0.01448f, 0.10506f, -0.99435f, 177.06f, -0.03069f, -0.99404f, -0.10458f, 18.7924f}},
    {"Bip01 R Thigh", 18, {-0.23684f, 0.0006f, 0.97154f, -109.944f, -0.00014f, -1.0f, 0.00058f, 2.71093f, 0.97155f, 0.0f, 0.23684f, -37.6709f}},
    {"Bip01 R UpperArm", 11, {-0.99432f, 0.10096f, 0.03361f, 16.6569f, 0.10127f, 0.99483f, 0.00759f, -6.45834f, -0.03267f, 0.01095f, -0.9994f, 179.548f}},
    {"Bip01 Spine", -1, {0.0f, 0.0f, -1.0f, 127.717f, 0.0f, -1.0f, 0.0f, 2.78742f, -1.0f, 0.0f, 0.0f, 0.14261f}},
    {"Bip01 Spine2", 18, {0.0f, 0.0f, -1.0f, 154.801f, 0.0f, -1.0f, 0.0f, 2.78742f, -1.0f, 0.0f, 0.0f, 0.14261f}},
    {"Bip01 Spine3", 19, {0.0f, 0.0f, -1.0f, 168.343f, 0.0f, -1.0f, 0.0f, 2.78742f, -1.0f, 0.0f, 0.0f, 0.14261f}},
    {"SlendrinaMom L Finger01", 3, {0.87308f, 0.46924f, 0.13244f, 80.1192f, -0.48698f, 0.82583f, 0.28434f, -95.1006f, 0.02405f, -0.31275f, 0.94953f, -165.277f}},
    {"SlendrinaMom L Finger1", 6, {0.86138f, -0.00603f, 0.50792f, 11.4845f, 0.50431f, 0.12973f, -0.85372f, 209.567f, -0.06075f, 0.99153f, 0.11479f, -20.3169f}},
    {"SlendrinaMom L Finger11", 22, {0.86138f, -0.00603f, 0.50792f, 15.9761f, 0.50431f, 0.12973f, -0.85372f, 209.567f, -0.06075f, 0.99153f, 0.11479f, -20.3169f}},
    {"SlendrinaMom L Finger2", 6, {0.89466f, -0.10113f, 0.43515f, 27.9044f, 0.44385f, 0.09036f, -0.89153f, 209.127f, 0.05084f, 0.99076f, 0.12573f, -12.0018f}},
    {"SlendrinaMom L Finger21", 24, {0.89466f, -0.10113f, 0.43515f, 33.1447f, 0.44385f, 0.09036f, -0.89153f, 209.127f, 0.05084f, 0.99076f, 0.12573f, -12.0018f}},
    {"SlendrinaMom L Finger3", 6, {0.88641f, -0.10573f, 0.45065f, 24.1525f, 0.45829f, 0.06348f, -0.88653f, 209.895f, 0.06513f, 0.99237f, 0.10472f, -9.49152f}},
    {"SlendrinaMom L Finger31", 26, {0.88641f, -0.10573f, 0.45065f, 28.6442f, 0.45829f, 0.06348f, -0.88653f, 209.895f, 0.06513f, 0.99237f, 0.10472f, -9.49152f}},
    {"SlendrinaMom L Finger4", 6, {0.82932f, -0.30667f, 0.4671f, 14.935f, 0.49209f, 0.00481f, -0.87053f, 209.68f, 0.26472f, 0.9518f, 0.15489f, 1.70622f}},
    {"SlendrinaMom L Finger41", 28, {0.82932f, -0.30667f, 0.4671f, 18.6781f, 0.49209f, 0.00481f, -0.87053f, 209.68f, 0.26472f, 0.9518f, 0.15489f, 1.70622f}},
    {"SlendrinaMom R Finger01", 12, {-0.8627f, 0.40687f, 0.30034f, 51.6605f, 0.48968f, 0.82045f, 0.2951f, -98.1606f, -0.12635f, 0.40165f, -0.90703f, 175.735f}},
    {"SlendrinaMom R Finger1", 15, {-0.91829f, -0.00622f, 0.39586f, 37.5648f, -0.39409f, 0.11021f, -0.91244f, 206.998f, -0.03795f, -0.99389f, -0.10366f, 16.0888f}},
    {"SlendrinaMom R Finger11", 31, {-0.91829f, -0.00622f, 0.39586f, 42.1478f, -0.39409f, 0.11021f, -0.91244f, 206.998f, -0.03795f, -0.99389f, -0.10366f, 16.0888f}},
    {"SlendrinaMom R Finger2", 15, {-0.94664f, -0.06616f, 0.31544f, 54.6385f, -0.32044f, 0.08822f, -0.94315f, 203.664f, 0.03457f, -0.9939f, -0.10472f, 10.651f}},
    {"SlendrinaMom R Finger21", 33, {-0.94664f, -0.06616f, 0.31544f, 59.9853f, -0.32044f, 0.08822f, -0.94315f, 203.664f, 0.03457f, -0.9939f, -0.10472f, 10.651f}},
    {"SlendrinaMom R Finger3", 15, {-0.90754f, -0.11626f, 0.40355f, 35.0502f, -0.41223f, 0.063f, -0.90889f, 208.557f, 0.08024f, -0.99122f, -0.1051f, 8.11863f}},
    {"SlendrinaMom R Finger31", 35, {-0.90754f, -0.11626f, 0.40355f, 39.6331f, -0.41223f, 0.063f, -0.90889f, 208.557f, 0.08024f, -0.99122f, -0.1051f, 8.11863f}},
    {"SlendrinaMom R Finger4", 15, {-0.84408f, -0.24412f, 0.47742f, 14.1297f, -0.48852f, -0.01702f, -0.87238f, 210.756f, 0.22109f, -0.96959f, -0.10489f, -5.62615f}},
    {"SlendrinaMom R Finger41", 37, {-0.84408f, -0.24412f, 0.47742f, 17.9489f, -0.48852f, -0.01702f, -0.87238f, 210.756f, 0.22109f, -0.96959f, -0.10489f, -5.62615f}},
};

// ======================================================================== small maths
struct V { float x = 0, y = 0, z = 0; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V Cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float Len(V a) { return std::sqrt(Dot(a, a)); }
static V Norm(V a) { float l = Len(a); return l > 1e-6f ? a * (1 / l) : V{0, 0, 1}; }
static V Mix(V a, V b, float t) { return a + (b - a) * t; }
static float Step(float a, float b, float x) { float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

struct M34 {   // rows
    float m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    V Pt(V p) const { return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]}; }
    V Dir(V p) const { return {m[0] * p.x + m[1] * p.y + m[2] * p.z, m[4] * p.x + m[5] * p.y + m[6] * p.z, m[8] * p.x + m[9] * p.y + m[10] * p.z}; }
};
static M34 operator*(const M34& a, const M34& b) {
    M34 r;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j)
        r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j] + (j == 3 ? a.m[i * 4 + 3] : 0.f);
    return r;
}
static M34 Move(V t) { M34 r; r.m[3] = t.x; r.m[7] = t.y; r.m[11] = t.z; return r; }
static M34 Turn(V axis, float a) {
    axis = Norm(axis);
    float c = std::cos(a), s = std::sin(a), k = 1 - c, x = axis.x, y = axis.y, z = axis.z;
    M34 r;
    float v[12] = {c + x * x * k, x * y * k - z * s, x * z * k + y * s, 0, y * x * k + z * s, c + y * y * k, y * z * k - x * s, 0, z * x * k - y * s, z * y * k + x * s, c + z * z * k, 0};
    memcpy(r.m, v, sizeof v);
    return r;
}
static M34 About(V p, const M34& r) { return Move(p) * r * Move(p * -1); }

// Where a joint is in the bind pose: the bind matrices are pure turns with a shift.
static V Joint(int b) {
    const float* m = kBone[b].bind;
    float t[3] = {m[3], m[7], m[11]};
    return {-(m[0] * t[0] + m[4] * t[1] + m[8] * t[2]), -(m[1] * t[0] + m[5] * t[1] + m[9] * t[2]), -(m[2] * t[0] + m[6] * t[1] + m[10] * t[2])};
}

enum { B_Head, B_LCalf, B_LClav, B_LFinger0, B_LFoot, B_LFore, B_LHand, B_LThigh, B_LUpper, B_Neck, B_RCalf, B_RClav, B_RFinger0, B_RFoot, B_RFore, B_RHand, B_RThigh, B_RUpper, B_Spine, B_Spine2, B_Spine3 };
struct Side { int clav, upper, fore, hand, thigh, calf, foot, finger[5][2]; float s; };   // s: -1 left, 1 right
static const Side kSide[2] = {
    {B_LClav, B_LUpper, B_LFore, B_LHand, B_LThigh, B_LCalf, B_LFoot, {{B_LFinger0, 21}, {22, 23}, {24, 25}, {26, 27}, {28, 29}}, -1.f},
    {B_RClav, B_RUpper, B_RFore, B_RHand, B_RThigh, B_RCalf, B_RFoot, {{B_RFinger0, 30}, {31, 32}, {33, 34}, {35, 36}, {37, 38}}, 1.f}};

// ======================================================================== weights
struct W {      // up to eight while being mixed, four at the end
    int n = 0, b[8]; float w[8];
    W& Add(int bone, float k) {
        if (k <= 0.001f) return *this;
        for (int i = 0; i < n; ++i) if (b[i] == bone) { w[i] += k; return *this; }
        if (n < 8) { b[n] = bone; w[n++] = k; }
        return *this;
    }
    void Put(Vert& v) const {
        W s = *this;
        for (int i = 0; i < s.n; ++i) for (int j = i + 1; j < s.n; ++j) if (s.w[j] > s.w[i]) { std::swap(s.w[i], s.w[j]); std::swap(s.b[i], s.b[j]); }
        float sum = 0;
        int k = std::min(s.n, 4);
        for (int i = 0; i < k; ++i) sum += s.w[i];
        for (int i = 0; i < 4; ++i) { v.b[i] = i < k ? s.b[i] : 0; v.w[i] = i < k && sum > 0 ? s.w[i] / sum : 0.f; }
        if (sum <= 0) { v.b[0] = B_Spine; v.w[0] = 1; }
    }
};
using WF = std::function<W(V)>;
// A chain of bones; at[i] is where bone i takes over from bone i - 1, soft: half of the mixing zone.
static W Chain(float x, std::initializer_list<std::pair<float, int>> c, float soft) {
    W r;
    const std::pair<float, int>* p = c.begin();
    int n = (int)c.size();
    for (int i = 0; i < n; ++i) {
        float in = i ? Step(p[i].first - soft, p[i].first + soft, x) : 1.f, out = i + 1 < n ? 1 - Step(p[i + 1].first - soft, p[i + 1].first + soft, x) : 1.f;
        r.Add(p[i].second, in * out);
    }
    return r;
}
static WF On(int bone) { return [bone](V) { return W().Add(bone, 1); }; }
static W TorsoW(V p) {
    W r = Chain(p.z, {{0, B_Spine}, {152, B_Spine2}, {167, B_Spine3}, {186, B_Neck}, {196, B_Head}}, 7);
    float k = 0.45f * Step(11, 20, std::fabs(p.x)) * Step(158, 172, p.z);        // the shoulder blades follow the arms
    if (k > 0) { for (int i = 0; i < r.n; ++i) r.w[i] *= 1 - k; r.Add(kSide[p.x > 0].clav, k); }
    return r;
}
static W ArmW(V p) {
    const Side& s = kSide[p.x > 0];
    float x = std::fabs(p.x);
    return Chain(x, {{-99, s.clav}, {std::fabs(Joint(s.upper).x), s.upper}, {std::fabs(Joint(s.fore).x), s.fore}, {std::fabs(Joint(s.hand).x) - 1, s.hand}}, 6);
}
static W LegW(V p) {
    const Side& s = kSide[p.x > 0];
    return Chain(-p.z, {{-999, B_Spine}, {-Joint(s.thigh).z - 2, s.thigh}, {-Joint(s.calf).z, s.calf}, {-Joint(s.foot).z - 1, s.foot}}, 7);
}
// Skirts and long coats: the lower, the more they follow the legs; the middle follows both.
static W SkirtW(V p) {
    W r;
    float low = Step(121, 88, p.z), left = std::clamp(0.5f - p.x / 26.f, 0.f, 1.f), calf = 0.7f * Step(72, 40, p.z);
    r.Add(B_Spine, 1 - low);
    r.Add(B_LThigh, low * left * (1 - calf)); r.Add(B_RThigh, low * (1 - left) * (1 - calf));
    r.Add(B_LCalf, low * left * calf); r.Add(B_RCalf, low * (1 - left) * calf);
    if (p.z > 145) return TorsoW(p);
    return r;
}

// ======================================================================== the builder
struct Ring { V c, u, v; float pw = 2; };        // a point: c + u sin(a) - v cos(a); a = 0 is the front, the seam is behind
static const float kPi = 3.14159265f;
struct Maker {
    Model& m;
    int tile = 0;
    explicit Maker(Model& o) : m(o) {}
    static constexpr int kGrid = 4, kTile = 128;

    void Uv(Vert& o, float s, float t) const {
        const float k = 1.f / kGrid, pad = 1.5f / (kTile * kGrid);
        o.uv[0] = (tile % kGrid) * k + pad + std::clamp(s, 0.f, 1.f) * (k - 2 * pad);
        o.uv[1] = (tile / kGrid) * k + pad + std::clamp(t, 0.f, 1.f) * (k - 2 * pad);
    }
    static V At(const Ring& r, float a) {
        float s = std::sin(a), c = std::cos(a);
        if (r.pw != 2) { float e = 2 / r.pw; s = std::copysign(std::pow(std::fabs(s), e), s); c = std::copysign(std::pow(std::fabs(c), e), c); }
        return r.c + r.u * s - r.v * c;
    }
    void Tri(int a, int b, int c) { if (a != b && b != c && a != c) { m.idx.push_back(a); m.idx.push_back(b); m.idx.push_back(c); } }

    // Rings joined by a smooth surface. closed: the last ring meets the first (torus). Flat ends unless a ring shrinks to a point.
    void Tube(const std::vector<Ring>& rs, int seg, const WF& wf, bool capA = true, bool capB = true, bool closed = false) {
        int n = (int)rs.size(), base = (int)m.v.size(), first = (int)m.idx.size();
        if (n < 2) return;
        std::vector<float> along(n);
        for (int i = 1; i < n; ++i) along[i] = along[i - 1] + std::max({Len(rs[i].c - rs[i - 1].c), Len(rs[i].u - rs[i - 1].u), Len(rs[i].v - rs[i - 1].v), 0.01f});
        for (int i = 0; i < n; ++i) for (int k = 0; k <= seg; ++k) {
            V p = At(rs[i], (k / (float)seg * 2 - 1) * kPi);
            Vert o{};
            o.p[0] = p.x; o.p[1] = p.y; o.p[2] = p.z;
            Uv(o, k / (float)seg, along[i] / along[n - 1]);
            wf(p).Put(o);
            m.v.push_back(o);
        }
        auto id = [&](int i, int k) { return base + i * (seg + 1) + k; };
        // which way round is outside: the sign of the volume
        float vol = 0;
        auto P = [&](int i) { const float* p = m.v[i].p; return V{p[0], p[1], p[2]}; };
        V mid = rs[0].c;
        for (int i = 0; i + 1 < n; ++i) for (int k = 0; k < seg; ++k) {
            V a = P(id(i, k)) - mid, b = P(id(i, k + 1)) - mid, c = P(id(i + 1, k)) - mid, d = P(id(i + 1, k + 1)) - mid;
            vol += Dot(a, Cross(b, c)) + Dot(b, Cross(d, c));
        }
        bool flip = vol < 0;
        int bands = closed ? n : n - 1;
        for (int i = 0; i < bands; ++i) { int j = (i + 1) % n; for (int k = 0; k < seg; ++k) {
            int a = id(i, k), b = id(i, k + 1), c = id(j, k), d = id(j, k + 1);
            if (flip) { Quad(a, c, b, d); } else { Quad(a, b, c, d); }
        } }
        Smooth(base, n, seg, first, closed);
        auto cap = [&](int i, bool last) {
            if (Len(rs[i].u) < 0.05f && Len(rs[i].v) < 0.05f) return;
            V other = rs[last ? i - 1 : i + 1].c, nn = Norm(Cross(rs[i].u, rs[i].v));
            if (Dot(nn, rs[i].c - other) < 0) nn = nn * -1;
            int c0 = (int)m.v.size();
            Vert o = m.v[id(i, 0)];
            o.p[0] = rs[i].c.x; o.p[1] = rs[i].c.y; o.p[2] = rs[i].c.z; o.n[0] = nn.x; o.n[1] = nn.y; o.n[2] = nn.z;
            Uv(o, 0.5f, last ? 1.f : 0.f); wf(rs[i].c).Put(o); m.v.push_back(o);
            for (int k = 0; k <= seg; ++k) { Vert e = m.v[id(i, k)]; e.n[0] = nn.x; e.n[1] = nn.y; e.n[2] = nn.z; m.v.push_back(e); }
            for (int k = 0; k < seg; ++k) {
                int a = c0 + 1 + k, b = c0 + 2 + k;
                bool ok = Dot(Cross(P(a) - P(c0), P(b) - P(c0)), nn) > 0;
                ok ? Tri(c0, a, b) : Tri(c0, b, a);
            }
        };
        if (!closed) { if (capA) cap(0, false); if (capB) cap(n - 1, true); }
    }
    void Quad(int a, int b, int c, int d) {        // skips the empty triangles at the poles
        auto same = [&](int i, int j) { const float *p = m.v[i].p, *q = m.v[j].p; return std::fabs(p[0] - q[0]) + std::fabs(p[1] - q[1]) + std::fabs(p[2] - q[2]) < 1e-3f; };
        if (!same(a, b) && !same(a, c) && !same(b, c)) Tri(a, b, c);
        if (!same(b, d) && !same(d, c) && !same(b, c)) Tri(b, d, c);
    }
    void Smooth(int base, int n, int seg, int first, bool) {
        std::vector<V> acc((size_t)n * (seg + 1));
        auto P = [&](int i) { const float* p = m.v[i].p; return V{p[0], p[1], p[2]}; };
        for (size_t t = first; t + 2 < m.idx.size(); t += 3) {
            V f = Cross(P(m.idx[t + 1]) - P(m.idx[t]), P(m.idx[t + 2]) - P(m.idx[t]));
            for (int k = 0; k < 3; ++k) { V& a = acc[m.idx[t + k] - base]; a = a + f; }
        }
        for (int i = 0; i < n; ++i) {
            V *r = &acc[(size_t)i * (seg + 1)], s = r[0] + r[seg];
            r[0] = r[seg] = s;
            V lo = P(base + i * (seg + 1)), hi = P(base + i * (seg + 1) + seg / 2), q = P(base + i * (seg + 1) + seg / 4);
            if (Len(hi - lo) + Len(q - lo) < 0.05f) { V all; for (int k = 0; k <= seg; ++k) all = all + r[k]; for (int k = 0; k <= seg; ++k) r[k] = all; }     // a pole
            for (int k = 0; k <= seg; ++k) { V nn = Norm(r[k]); float* o = m.v[base + i * (seg + 1) + k].n; o[0] = nn.x; o[1] = nn.y; o[2] = nn.z; }
        }
    }

    // ---- shapes
    void Ball(V c, V r, const WF& wf, const M34& rot = M34(), int seg = 18, int lat = 10, float pw = 2) {
        std::vector<Ring> rs;
        for (int i = 0; i <= lat; ++i) {
            float a = (i / (float)lat - 0.5f) * kPi, k = i == 0 || i == lat ? 0.f : std::cos(a), z = std::sin(a);
            if (pw != 2) { float e = 2 / pw; k = std::pow(k, e); z = std::copysign(std::pow(std::fabs(z), e), z); }
            rs.push_back({c + rot.Dir({0, 0, r.z * z}), rot.Dir({r.x * k, 0, 0}), rot.Dir({0, r.y * k, 0}), pw});
        }
        Tube(rs, seg, wf);
    }
    void Box(V c, V h, const WF& wf, const M34& rot = M34(), float bevel = 0.12f) {
        float b = std::min({h.x, h.y, h.z}) * bevel * 2;
        std::vector<Ring> rs;
        for (auto& e : {std::pair<float, float>{-h.z, b}, {-h.z + b, 0.f}, {h.z - b, 0.f}, {h.z, b}})
            rs.push_back({c + rot.Dir({0, 0, e.first}), rot.Dir({h.x - e.second, 0, 0}), rot.Dir({0, h.y - e.second, 0}), 12});
        Tube(rs, 24, wf);
    }
    // A bent stick through the points; flat: the second radius relative to the first.
    void Path(const std::vector<V>& p, const std::vector<float>& r, const WF& wf, int seg = 10, float flat = 1, V side = {0, 1, 0}, bool round = false) {
        std::vector<Ring> rs;
        int n = (int)p.size();
        for (int i = 0; i < n; ++i) {
            V d = Norm(p[std::min(i + 1, n - 1)] - p[std::max(i - 1, 0)]), s = side;
            if (std::fabs(Dot(d, s)) > 0.9f) s = {0, 0, 1};
            V v = Norm(s - d * Dot(d, s)), u = Cross(d, v);
            float R = r[std::min<size_t>(i, r.size() - 1)];
            if (round && i == 0) for (float k : {0.f, 0.5f, 0.87f}) rs.push_back({p[0] - d * (R * std::sqrt(1 - k * k)), u * (R * k), v * (R * flat * k)});
            rs.push_back({p[i], u * R, v * (R * flat)});
            if (round && i == n - 1) for (float k : {0.87f, 0.5f, 0.f}) rs.push_back({p[i] + d * (R * std::sqrt(1 - k * k)), u * (R * k), v * (R * flat * k)});
        }
        Tube(rs, seg, wf);
    }
    void Torus(V c, V a, V b, float r, const WF& wf, int n = 24, int seg = 8, float wave = 0, int waves = 0) {   // a, b: half axes
        std::vector<Ring> rs;
        V up = Norm(Cross(a, b));
        for (int i = 0; i < n; ++i) {
            float t = i * 2 * kPi / n;
            V o = a * std::cos(t) + b * std::sin(t);
            rs.push_back({c + o * (1 + 0.1f * wave * std::cos(t * waves)) + up * (wave * r * 0.5f * std::sin(t * waves)), Norm(o) * r, up * r});
        }
        Tube(rs, seg, wf, false, false, true);
    }
    // Stacked level rings: {z, rx, ry, y of the middle}
    void Stack(std::initializer_list<std::array<float, 4>> l, const WF& wf, int seg = 28, float pw = 2, float x = 0) {
        std::vector<Ring> rs;
        for (auto& a : l) rs.push_back({{x, a[3], a[0]}, {a[1], 0, 0}, {0, a[2], 0}, pw});
        Tube(rs, seg, wf);
    }
};

// ======================================================================== paint
struct Rgb { int r, g, b; };
enum Pattern { P_Plain, P_Cloth, P_Fur, P_Dots, P_StripesV, P_StripesH, P_Plaid, P_Quilt, P_Metal, P_Check, P_Straw, P_Skin, P_Pumpkin, P_Buttons, P_Knit, P_Glow };
static uint32_t Hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ x >> 16; }
static float Rnd(int x, int y, int s) { return (Hash(x * 73856093u ^ y * 19349663u ^ s * 83492791u) & 0xFFFF) / 65535.f; }
static float Noise(float x, float y, int s) {     // smooth, 0..1
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = Rnd(ix, iy, s), b = Rnd(ix + 1, iy, s), c = Rnd(ix, iy + 1, s), d = Rnd(ix + 1, iy + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
static void Paint(Model& m, int tile, Pattern p, Rgb a, Rgb b = {0, 0, 0}, float scale = 1) {
    const int N = Maker::kTile, G = Maker::kGrid;
    if (m.tex.empty()) { m.tw = m.th = N * G; m.tex.assign((size_t)m.tw * m.th, 0xFF808080u); }
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
        float u = x / (float)N, v = y / (float)N, k = 0, l = 1;      // k: share of the second colour, l: brightness
        float dirt = Noise(u * 5, v * 5, tile) * 0.6f + Noise(u * 13, v * 13, tile + 9) * 0.4f, grain = Rnd(x, y, tile);
        l = 0.84f + 0.24f * dirt + 0.05f * (grain - 0.5f);
        auto wave = [](float t) { return t - std::floor(t); };
        switch (p) {
        case P_Plain: l = 0.94f + 0.08f * dirt; break;
        case P_Cloth: l += ((x + y) % 4 < 2 ? 0.03f : -0.03f); break;
        case P_Fur: { float f = Noise(u * 46 * scale, v * 15 * scale, tile) * 0.6f + Noise(u * 80 * scale, v * 24 * scale, tile + 3) * 0.4f; l = 0.62f + 0.62f * f; k = 0.5f * f; break; }
        case P_Dots: { float n = 5 * scale; int row = (int)(v * n); float cx = wave(u * n + (row & 1) * 0.5f) - 0.5f, cy = wave(v * n) - 0.5f; k = 1 - Step(0.25f, 0.31f, std::sqrt(cx * cx + cy * cy)); break; }
        case P_StripesV: k = Step(0.46f, 0.52f, wave(u * 8 * scale)); break;
        case P_StripesH: k = Step(0.46f, 0.52f, wave(v * 6 * scale)); break;
        case P_Plaid: { float n = 5 * scale, h = wave(u * n) < 0.42f, w = wave(v * n) < 0.42f; k = (h + w) * 0.5f; if (std::fabs(wave(u * n) - 0.71f) < 0.05f || std::fabs(wave(v * n) - 0.71f) < 0.05f) l *= 1.35f; break; }
        case P_Quilt: { float n = 6 * scale, d1 = std::fabs(wave(u * n * 2) - 0.5f); l *= 0.72f + 0.42f * std::sin(d1 * kPi); if (wave(v * n * 0.8f) < 0.05f) l *= 0.75f; break; }
        case P_Metal: { k = Step(0.62f, 0.78f, dirt * 0.8f + 0.25f * Noise(u * 30, v * 30, tile + 5)); l = 0.82f + 0.25f * Noise(u * 3, v * 60, tile + 7);
            float cx = wave(u * 6) - 0.5f, cy = wave(v * 3) - 0.08f; if (cx * cx + cy * cy * 0.25f < 0.006f) l *= 0.55f; if (wave(v * 3) < 0.02f) l *= 0.6f; break; }
        case P_Check: k = ((int)(u * 10 * scale) + (int)(v * 10 * scale)) & 1; break;
        case P_Straw: { float f = Noise(u * 60, v * 4, tile); l = 0.6f + 0.65f * f; k = Rnd((int)(u * 60), 0, tile) * 0.5f; break; }
        case P_Skin: l = 0.88f + 0.20f * dirt; k = 0.35f * Step(0.55f, 0.8f, Noise(u * 9, v * 9, tile + 2)); break;
        case P_Pumpkin: { float d = std::fabs(wave(u * 10) - 0.5f) * 2; l = 1.08f - 0.42f * d * d * d; k = 0.4f * dirt; break; }
        case P_Buttons: { l += ((x + y) % 4 < 2 ? 0.02f : -0.02f); for (float bx : {0.45f, 0.55f}) { float dx = (u - bx) * 2.2f, dy = (wave(v * 5) - 0.5f) / 5 * 1.6f; if (dx * dx + dy * dy < 0.00055f) k = 1; } if (std::fabs(u - 0.5f - 0.075f) < 0.004f) l *= 0.7f; break; }
        case P_Knit: { l *= 0.8f + 0.3f * std::fabs(std::sin(u * 26 * kPi)) * (0.7f + 0.3f * std::sin(v * 40 * kPi)); k = Step(0.46f, 0.5f, wave(v * 3 * scale)); break; }
        case P_Glow: l = 1.25f; break;
        }
        auto mix = [&](int c0, int c1) { return (uint32_t)std::clamp((c0 + (c1 - c0) * k) * l, 0.f, 255.f); };
        m.tex[(size_t)(tile / G * N + y) * m.tw + tile % G * N + x] = 0xFF000000u | mix(a.b, b.b) << 16 | mix(a.g, b.g) << 8 | mix(a.r, b.r);
    }
}

#include "models_chars.inl"
#include "models_obj.inl"
#include "models_view.inl"

} // namespace models
