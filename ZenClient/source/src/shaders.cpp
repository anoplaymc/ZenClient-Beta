#include "shaders.hpp"
#include "state.hpp"
#include "log.hpp"
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace shd {
std::string g_error;
namespace {

template <class T> void Drop(T*& p) { if (p) p->Release(); p = nullptr; }

const char kCode[] = R"(
cbuffer P : register(b0) {
    float4 cam, right, up, fwd;          // cam.w tan y, right.w tan x, up.w near, fwd.w far
    float4 pcam, pright, pup, pfwd;      // the frame before
    float4 sun, sunCol;                  // to the sun, w: there is one; colour, w: power of the rays
    float4 px;                           // size of the target and of one point of it
    float4 full;                         // the same of the screen
    float4 ao;                           // power, radius, bounce, samples
    float4 haze, hazeCol;                // everywhere, at the floor, steps, wet floor; colour, w: samples of the rays
    float4 bloom;                        // power, from, motion blur, its samples
    float4 tone;                         // exposure, adaptation, contrast, saturation
    float4 tone2;                        // warmth, curve, sharpness, relief
    float4 lens;                         // vignette, grain, colour edges, old tape
    float4 misc;                         // time, depth is known, colours need decoding, compare
    float4 arg;
};
Texture2D tCol : register(t0); Texture2D tLin : register(t1); Texture2D tAo : register(t2); Texture2D tAir : register(t3);
Texture2D tBloom : register(t4); Texture2D tRays : register(t5); Texture2D tLum : register(t6); Texture2D tWet : register(t7);
SamplerState sL : register(s0); SamplerState sP : register(s1);
struct V { float4 p : SV_POSITION; float2 uv : TEXCOORD0; };
V vs(uint i : SV_VertexID) { V o; o.uv = float2((i << 1) & 2, i & 2); o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }

float Lum(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
float3 Dec(float3 c) { c = max(c, 0); return misc.z > 0.5 ? pow(c, 2.2) : c; }
float3 Enc(float3 c) { c = saturate(c); return misc.z > 0.5 ? pow(c, 0.45454545) : c; }
// The game gives a picture where everything bright is just white: the brightest parts get their light back.
float3 Glow(float3 c) { float m = max(c.r, max(c.g, c.b)); m = saturate(m); return c * (1 + 1.5 * m * m * m * m); }
float3 Col(float2 uv) { return Glow(Dec(tCol.SampleLevel(sL, uv, 0).rgb)); }
float Noise(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
float3 Ray(float2 uv) { float2 n = uv * float2(2, -2) + float2(-1, 1); return fwd.xyz + right.xyz * (n.x * right.w) + up.xyz * (n.y * cam.w); }
float3 View(float2 uv, float z) { float2 n = uv * float2(2, -2) + float2(-1, 1); return float3(n.x * right.w * z, n.y * cam.w * z, z); }
float Z(float2 uv) { return tLin.SampleLevel(sP, uv, 0).r; }
float2 Mid(float2 uv) { return (floor(uv * px.xy) + 0.5) * px.zw; }      // where the depth of this point was really taken
float White(float2 p) { float3 q = frac(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
float3 Normal(float2 uv, float3 P) {
    float2 e = px.zw;
    float3 l = P - View(uv - float2(e.x, 0), Z(uv - float2(e.x, 0))), r = View(uv + float2(e.x, 0), Z(uv + float2(e.x, 0))) - P;
    float3 t = P - View(uv - float2(0, e.y), Z(uv - float2(0, e.y))), b = View(uv + float2(0, e.y), Z(uv + float2(0, e.y))) - P;
    float3 dx = abs(l.z) < abs(r.z) ? l : r, dy = abs(t.z) < abs(b.z) ? t : b;
    float3 n = cross(dx, dy);
    n /= max(length(n), 1e-9);
    return dot(n, P) > 0 ? -n : n;
}

// ---- depth in metres
#ifdef MS
Texture2DMS<float> tRaw : register(t0);
float Raw(int2 p) { return tRaw.Load(p, 0); }
#else
Texture2D tRaw : register(t0);
float Raw(int2 p) { return tRaw.Load(int3(p, 0)).r; }
#endif
float4 lin(V i) : SV_TARGET {
    float d = Raw(min(int2(i.p.xy) * 2, int2(full.xy) - 1)), n = up.w, f = fwd.w;
    return n * f / (n + d * (f - n));
}

// ---- soft shadows in corners and the light the things give each other
float4 occ(V i) : SV_TARGET {
    float z = Z(i.uv);
    if (z > fwd.w * 0.97) return float4(0, 0, 0, 1);
    float3 P = View(i.uv, z), n = Normal(i.uv, P);
    float R = ao.y, R2 = R * R, turn = Noise(i.p.xy) * 6.2831853, cnt = ao.w;
    float2 rad = min(R / z * 0.5 / float2(right.w, cam.w), 0.16);
    float sum = 0; float3 light = 0;
    [loop] for (float k = 0; k < cnt; k += 1) {
        float a = (k + 0.5) / cnt, t = turn + a * 6.2831853 * 3;
        float2 uv = Mid(i.uv + float2(cos(t), sin(t)) * rad * a);
        if (any(uv != saturate(uv))) continue;
        float3 v = View(uv, Z(uv)) - P;
        float vv = dot(v, v), vn = dot(v, n) - 0.012 - z * 0.002, f = max(R2 - vv, 0) / R2;
        sum += f * f * f * max(vn / (vv + 0.01 * R2), 0) * R;
        light += tCol.SampleLevel(sL, uv, 0).rgb * (saturate(vn / (sqrt(vv) + 0.02)) * f);
    }
    return float4(light / cnt * 2.2, saturate(1 - 1.9 * sum / cnt));
}
float4 soft(V i) : SV_TARGET {           // arg.xy: the direction
    float z = Z(i.uv); float4 s = tAo.SampleLevel(sP, i.uv, 0) * 0.24; float w = 0.24;
    [unroll] for (int k = -4; k <= 4; ++k) {
        if (k == 0) continue;
        float2 uv = i.uv + arg.xy * px.zw * k;
        float g = exp(-k * k * 0.13) * 0.24 * exp(-abs(Z(uv) - z) * 14 / (0.35 + z * 0.35));
        s += tAo.SampleLevel(sP, uv, 0) * g; w += g;
    }
    return s / w;
}

// ---- glow
float4 first(V i) : SV_TARGET {
    float2 h = px.zw * 0.5; float3 c = 0; float l = 0;
    [unroll] for (int k = 0; k < 4; ++k) {
        float3 s = Col(i.uv + h * float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1));
        s = min(s, 6); l += Lum(s); float w = 1 / (1 + Lum(s)); c += s * w * 0.25 * 1.6;
    }
    float m = max(c.r, max(c.g, c.b)), k2 = max(m - bloom.y, 0), soft_ = clamp(m - bloom.y + 0.2, 0, 0.4); soft_ = soft_ * soft_ * 0.625;
    return float4(c * max(soft_, k2) / max(m, 1e-4), l * 0.25);
}
float4 down(V i) : SV_TARGET {
    float2 h = px.zw * 0.5;
    float4 c = tCol.SampleLevel(sL, i.uv, 0) * 4;
    c += tCol.SampleLevel(sL, i.uv + h, 0) + tCol.SampleLevel(sL, i.uv - h, 0) + tCol.SampleLevel(sL, i.uv + float2(h.x, -h.y), 0) + tCol.SampleLevel(sL, i.uv - float2(h.x, -h.y), 0);
    return c / 8;
}
float4 upw(V i) : SV_TARGET {            // tBloom: the smaller one
    float2 h = px.zw * 2; float4 c = tBloom.SampleLevel(sL, i.uv, 0) * 4;
    c += 2 * (tBloom.SampleLevel(sL, i.uv + float2(h.x, 0), 0) + tBloom.SampleLevel(sL, i.uv - float2(h.x, 0), 0) + tBloom.SampleLevel(sL, i.uv + float2(0, h.y), 0) + tBloom.SampleLevel(sL, i.uv - float2(0, h.y), 0));
    c += tBloom.SampleLevel(sL, i.uv + h, 0) + tBloom.SampleLevel(sL, i.uv - h, 0) + tBloom.SampleLevel(sL, i.uv + float2(h.x, -h.y), 0) + tBloom.SampleLevel(sL, i.uv - float2(h.x, -h.y), 0);
    c /= 16; float4 o = tCol.SampleLevel(sL, i.uv, 0);
    return float4(o.rgb + c.rgb, lerp(o.a, c.a, 0.6));
}
float4 eye(V i) : SV_TARGET {            // tBloom: the smallest one, tLum: what the eye was used to, arg.x: how fast
    float s = 0;
    [unroll] for (int y = 0; y < 4; ++y) [unroll] for (int x = 0; x < 4; ++x) s += log2(max(tBloom.SampleLevel(sL, (float2(x, y) + 0.5) / 4, 0).a, 0.002));
    s = exp2(s / 16);
    float was = tLum.SampleLevel(sP, 0.5, 0).r;
    return was > 0 ? lerp(was, s, arg.x) : s;
}

// ---- dust in the air
float Hash(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float Cloud(float3 x) {
    float3 i = floor(x), f = frac(x); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(Hash(i), Hash(i + float3(1, 0, 0)), f.x), lerp(Hash(i + float3(0, 1, 0)), Hash(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(Hash(i + float3(0, 0, 1)), Hash(i + float3(1, 0, 1)), f.x), lerp(Hash(i + float3(0, 1, 1)), Hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
}
float4 air(V i) : SV_TARGET {
    float z = min(Z(i.uv), 30), steps = haze.z;
    float3 ray = Ray(i.uv), wind = float3(misc.x * 0.12, -misc.x * 0.02, misc.x * 0.07);
    float len = length(ray), j = Noise(i.p.xy), T = 1, lit = 0, ground = cam.y - 1.6;
    float face = sun.w > 0.5 ? pow(saturate(dot(ray / len, sun.xyz)), 6) : 0;
    [loop] for (float k = 0; k < steps; k += 1) {
        float a = (k + j) / steps, b = a * a, t = z * b, dt = z * (2 * a) / steps * len;
        float3 p = cam.xyz + ray * t;
        float n = Cloud(p * 0.9 + wind) * 0.65 + Cloud(p * 2.3 - wind * 1.7) * 0.35;
        float d = haze.x * 0.045 * (0.55 + 0.9 * n) + haze.y * 0.34 * exp(-max(p.y - ground, 0) * 2.6) * smoothstep(0.25, 0.85, n);
        float s = exp(-d * dt);
        lit += T * (1 - s); T *= s;
    }
    // the air is as bright as what is around: a dark cellar stays dark
    float2 m = lerp(i.uv, 0.5, 0.25); float l = 0, sum = 0;
    [unroll] for (int q = 0; q < 24; ++q) { float r = sqrt((q + 0.5) / 24.0), w = q * 2.399963, g = exp(-r * r * 2.2); l += tBloom.SampleLevel(sL, m + float2(cos(w), sin(w) * 1.7) * r * 0.27, 0).a * g; sum += g; }
    l /= sum;
    return float4(hazeCol.rgb * (l * (0.95 + 1.6 * face)) * lit, T);
}

// ---- rays from the windows and from the sun
float4 rays(V i) : SV_TARGET {           // arg.xy the sun on the screen, arg.z how much it is in front
    float2 step_ = (arg.xy - i.uv) / hazeCol.w * 0.85, uv = i.uv + step_ * Noise(i.p.xy);
    float3 s = 0; float w = 1, sum = 0;
    [loop] for (float k = 0; k < hazeCol.w; k += 1) {
        if (all(uv == saturate(uv))) {
            float3 c = Glow(Dec(tCol.SampleLevel(sL, uv, 0).rgb)); float far = smoothstep(0.90, 0.99, Z(uv) / fwd.w);
            s += c * w * max(far * 0.8, smoothstep(0.55, 1.6, Lum(c)));
        }
        sum += w; w *= 0.965; uv += step_;
    }
    return float4(s / sum * arg.z, 1);
}

// ---- wet floor
float4 wet(V i) : SV_TARGET {
    float z = Z(i.uv); if (z > 25) return 0;
    float3 P = View(i.uv, z), n = Normal(i.uv, P), u = float3(right.y, up.y, fwd.y);
    float flat_ = smoothstep(0.80, 0.97, dot(n, u)); if (flat_ <= 0) return 0;
    float3 world = cam.xyz + Ray(i.uv) * z;
    float puddle = smoothstep(0.35, 0.62, Cloud(world * float3(0.8, 0, 0.8) + 7));
    float3 wob = float3(Cloud(world * 9) - 0.5, 0, Cloud(world * 9 + 31) - 0.5) * 0.03;
    float3 d = reflect(normalize(P), normalize(u + float3(dot(wob, right.xyz), dot(wob, up.xyz), dot(wob, fwd.xyz))));
    float t = 0.05 + 0.04 * Noise(i.p.xy), fr = pow(1 - saturate(dot(-normalize(P), u)), 3);
    [loop] for (int k = 0; k < 40; ++k) {
        float3 q = P + d * t; if (q.z < 0.05) break;
        float2 uv = float2(q.x / (q.z * right.w), -q.y / (q.z * cam.w)) * 0.5 + 0.5;
        if (any(uv != saturate(uv))) break;
        float gap = q.z - Z(uv);
        if (gap > 0.02 && gap < 0.12 + t * 0.22) {
            float2 e = smoothstep(0, 0.12, uv) * smoothstep(0, 0.12, 1 - uv);
            return float4(tCol.SampleLevel(sL, uv, 0).rgb, flat_ * e.x * e.y * (0.30 + 0.70 * fr) * (0.35 + 0.65 * puddle) * saturate(1.3 - t / 9));
        }
        t *= 1.13; t += 0.02;
    }
    return 0;
}

// ---- everything together
float4 Near4(Texture2D t, float2 uv, float z) {      // half a size picture without halos at the edges
    float2 s = px.xy * 0.5, p = uv * s - 0.5, f = frac(p), b = (floor(p) + 0.5) / s; float4 c = 0; float w = 0;
    [unroll] for (int k = 0; k < 4; ++k) {
        float2 o = float2(k & 1, k >> 1), u = b + o / s;
        float g = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) / (0.02 + abs(Z(u) - z) / (0.1 + z * 0.1)) + 1e-5;
        c += t.SampleLevel(sP, u, 0) * g; w += g;
    }
    return c / w;
}
float3 Film(float3 x) {               // the shadows of a film, but not as black
    float3 y = x * 0.8, a = saturate(y * (2.51 * y + 0.03) / (y * (2.43 * y + 0.59) + 0.14));
    return lerp(1 - exp(-x * 1.15), a, 0.55);
}
float4 last(V i) : SV_TARGET {
    float2 uv = i.uv; float4 src = tCol.SampleLevel(sP, uv, 0);
    if (misc.w > 0.5) { if (uv.x > 0.5 + 0.5 * px.z) return src; if (uv.x > 0.5 - 1.5 * px.z) return float4(1, 1, 1, src.a); }
    if (lens.w > 0) {                    // old tape: the lines shiver
        float t = floor(misc.x * 24), band = smoothstep(0.96, 1, sin(uv.y * 3 + misc.x * 0.9));
        uv.x += ((Noise(float2(floor(uv.y * 240), t)) - 0.5) * 0.0016 + band * 0.006 * (Noise(float2(floor(uv.y * 400), t + 9)) - 0.5)) * lens.w;
    }
    bool depth = misc.y > 0.5; float z = depth ? Z(uv) : 5; float j = Noise(i.p.xy);
    // ---- motion
    float2 vel = 0;
    if (depth && bloom.z > 0) {
        float3 q = cam.xyz - pcam.xyz + Ray(uv) * z; float qz = dot(q, pfwd.xyz);
        if (qz > 0.02) {
            float2 was = float2(dot(q, pright.xyz) / (qz * pright.w), -dot(q, pup.xyz) / (qz * pcam.w)) * 0.5 + 0.5;
            vel = (uv - was) * bloom.z * arg.x * smoothstep(0.45, 1.1, z);      // what is in the hands moves with the camera
            float l = length(vel); vel *= min(l, 0.05) / max(l, 1e-6);
        }
    }
    float2 off = (uv - 0.5) * dot(uv - 0.5, uv - 0.5) * lens.z * 0.03; float3 c = 0;
    bool moving = dot(vel * px.xy, vel * px.xy) > 1;
    if (moving) {
        [loop] for (float k = 0; k < bloom.w; k += 1) {
            float2 u = uv + vel * ((k + j) / bloom.w - 0.5);
            c += Dec(float3(tCol.SampleLevel(sL, u + off, 0).r, tCol.SampleLevel(sL, u, 0).g, tCol.SampleLevel(sL, u - off, 0).b));
        }
        c /= bloom.w;
    } else c = Dec(float3(tCol.SampleLevel(sL, uv + off, 0).r, tCol.SampleLevel(sL, uv, 0).g, tCol.SampleLevel(sL, uv - off, 0).b));
    // ---- the surface: sharpness and relief
    if (!moving && (tone2.z > 0 || tone2.w > 0)) {
        float3 n = Dec(tCol.SampleLevel(sL, uv - float2(0, px.w), 0).rgb), s = Dec(tCol.SampleLevel(sL, uv + float2(0, px.w), 0).rgb);
        float3 w = Dec(tCol.SampleLevel(sL, uv - float2(px.z, 0), 0).rgb), e = Dec(tCol.SampleLevel(sL, uv + float2(px.z, 0), 0).rgb);
        float3 lo = min(c, min(min(n, s), min(w, e))), hi = max(c, max(max(n, s), max(w, e))), m = (n + s + w + e) * 0.25;
        c = max(clamp(c + (c - m) * tone2.z * 1.6, lo * (1 - 0.35 * tone2.z), hi * (1 + 0.35 * tone2.z)), 0);
        if (tone2.w > 0) {
            float2 g = float2(Lum(e) - Lum(w), Lum(s) - Lum(n)) / (Lum(m) + 0.02), d = normalize(float2(dot(sun.xyz, right.xyz), -dot(sun.xyz, up.xyz)) + 1e-3);
            float close = depth ? saturate(1.25 - z / 14) * step(z, fwd.w * 0.97) : 1;
            c *= clamp(1 - dot(g, d) * tone2.w * 1.4 * close, 0.35, 2.1);
        }
    }
    const float3 clean = c;
    if (tone2.y > 0.5) c = Glow(c);
    bool sky = depth && z > fwd.w * 0.97;
    // ---- light
    if (depth) {
        if (ao.x > 0 || ao.z > 0) {
            float4 o = Near4(tAo, uv, z);
            float3 body = c / (Lum(c) + 0.12);
            c *= lerp(1, o.a, saturate(ao.x)) * lerp(1, o.a, saturate(ao.x - 1));
            if (!sky) c += Dec(saturate(o.rgb)) * body * ao.z * 0.55;
        }
        if (haze.w > 0) { float4 r = Near4(tWet, uv, z); c = lerp(c, Glow(Dec(r.rgb)) * 0.92, saturate(r.a * haze.w)); }
        if (sky && sun.w > 0.5) {
            float d = saturate(dot(normalize(Ray(uv)), sun.xyz));
            c += sunCol.rgb * (pow(d, 2600) * 9 + pow(d, 160) * 0.55 + pow(d, 14) * 0.16);
        }
        if (haze.x > 0 || haze.y > 0) { float4 a = Near4(tAir, uv, z); c = c * lerp(a.a, 1, sky ? 0.75 : 0) + a.rgb * (sky ? 0.35 : 1); }
        if (sunCol.w > 0) {
            float3 s = 0; float2 h = px.zw * 4;
            [unroll] for (int y = -1; y <= 2; ++y) [unroll] for (int x = -1; x <= 2; ++x) s += tRays.SampleLevel(sL, uv + (float2(x, y) - 0.5) * h, 0).rgb;
            c += s / 16 * sunCol.rgb * sunCol.w;
        }
    }
    c += tBloom.SampleLevel(sL, uv, 0).rgb * bloom.x * 0.22;
    // ---- film
    float ex = tone.x; if (tone.y > 0) ex *= lerp(1, clamp(pow(0.16 / max(tLum.SampleLevel(sP, 0.5, 0).r, 0.01), 0.42), 0.6, 1.9), tone.y);
    c *= ex;
    c *= float3(1 + 0.20 * tone2.x, 1 + 0.015 * tone2.x, 1 - 0.24 * tone2.x);
    if (tone2.y > 1.5) { float m = max(c.r, max(c.g, c.b)); c *= (m < 0.6 ? 1 : (1 - 0.4 * exp(-(m - 0.6) / 0.4)) / m); }
    else if (tone2.y > 0.5) c = Film(c);
    c = max(lerp(Lum(c).xxx, c, tone.w), 0);
    c = Enc(c); if (misc.z < 0.5) c = pow(c, 0.4545);
    c = saturate(lerp(c, c * c * (3 - 2 * c), saturate(tone.z - 1)) * min(tone.z, 1) + 0.5 * (1 - min(tone.z, 1)));
    float2 q = (i.uv - 0.5) * float2(lerp(1, px.x / px.y, 0.35), 1); c *= 1 - lens.x * smoothstep(0.10, 0.95, dot(q, q) * 2.1);
    if (lens.w > 0) { c *= 1 - lens.w * 0.10 * (0.5 + 0.5 * sin(i.p.y * 2.2)); c = lerp(c, c * float3(0.96, 1.02, 0.98) + 0.018, lens.w); }
    float t2 = floor(frac(misc.x * 0.5) * 48); float g1 = White(i.p.xy + t2 * float2(17, 59)) + White(i.p.yx + t2 * float2(43, 7) + 311) - 1;
    c += g1 * lens.y * 0.11 * (1 - 0.6 * Lum(c)) + (j - 0.5) / 255;
    c = saturate(c); if (misc.z < 0.5) c = pow(c, 2.2);
    return float4(c, src.a);
}
)";

struct Cb {
    float cam[4], right[4], up[4], fwd[4], pcam[4], pright[4], pup[4], pfwd[4], sun[4], sunCol[4], px[4], full[4], ao[4], haze[4], hazeCol[4], bloom[4], tone[4], tone2[4], lens[4], misc[4], arg[4];
};
struct Tex { ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView* srv = nullptr; ID3D11RenderTargetView* rtv = nullptr; int w = 0, h = 0; };
void Drop(Tex& t) { Drop(t.rtv); Drop(t.srv); Drop(t.tex); t.w = t.h = 0; }

enum { PS_Lin = 0, PS_LinMs, PS_Occ, PS_Soft, PS_First, PS_Down, PS_Up, PS_Eye, PS_Air, PS_Rays, PS_Wet, PS_Last, PS_Count };
const char* const kEntry[PS_Count] = {"lin", "lin", "occ", "soft", "first", "down", "upw", "eye", "air", "rays", "wet", "last"};
ID3DBlob *g_vsCode = nullptr, *g_psCode[PS_Count] = {};
std::atomic<int> g_compiled{0};          // 0 not started, 1 at work, 2 ready, 3 failed
std::atomic<int> g_state{SS_Off};
std::atomic<float> g_cost{0.f};

ID3D11Device* g_dev = nullptr;
ID3D11VertexShader* g_vs = nullptr;
ID3D11PixelShader* g_ps[PS_Count] = {};
ID3D11Buffer* g_cb = nullptr;
ID3D11SamplerState *g_smL = nullptr, *g_smP = nullptr;
ID3D11RasterizerState* g_rs = nullptr;
ID3D11DepthStencilState* g_ds = nullptr;
const int kLv = 6;
Tex g_col, g_raw, g_lin, g_ao[2], g_down[kLv], g_up[kLv], g_eye[2], g_air, g_rays, g_wet;
int g_w = 0, g_h = 0, g_fmt = 0, g_rawFmt = 0, g_rawMs = 0, g_eyeAt = 0;
bool g_failed = false, g_eyeNew = true;
Frame g_was; bool g_haveWas = false; float g_wasTime = -1.f;
// how long the video card works
struct Timer { ID3D11Query *dis = nullptr, *a = nullptr, *b = nullptr; bool used = false; } g_tm[4]; int g_tmAt = 0;

std::string g_mark; bool g_crashed = false; int g_good = 0;     // the file that exists while the first frames are drawn

ID3DBlob* Compile(const char* entry, const char* model, bool ms) {
    const D3D_SHADER_MACRO def[] = {{"MS", "1"}, {nullptr, nullptr}};
    ID3DBlob *code = nullptr, *err = nullptr;
    if (FAILED(D3DCompile(kCode, sizeof kCode - 1, nullptr, ms ? def : nullptr, nullptr, entry, model, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err))) {
        g_error = std::string(entry) + ": " + (err ? std::string((const char*)err->GetBufferPointer(), err->GetBufferSize()) : "?");
        LOG("shaders: %.300s", g_error.c_str());
        Drop(code);
    }
    Drop(err);
    return code;
}
void CompileAll() {
    bool ok = (g_vsCode = Compile("vs", "vs_5_0", false)) != nullptr;
    for (int i = 0; i < PS_Count && ok; ++i) ok = (g_psCode[i] = Compile(kEntry[i], "ps_5_0", i == PS_LinMs)) != nullptr;
    LOG("shaders: %s", ok ? "compiled" : "the compiler refused");
    g_compiled = ok ? 2 : 3;
}
DWORD WINAPI CompileThread(LPVOID) { CompileAll(); return 0; }

bool Make(Tex& t, int w, int h, DXGI_FORMAT fmt, bool target, DXGI_FORMAT view = DXGI_FORMAT_UNKNOWN, int ms = 1, int msq = 0) {
    Drop(t);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w = std::max(1, w); d.Height = h = std::max(1, h); d.MipLevels = d.ArraySize = 1; d.Format = fmt; d.SampleDesc.Count = ms; d.SampleDesc.Quality = msq;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (target ? D3D11_BIND_RENDER_TARGET : 0);
    t.w = w; t.h = h;
    if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &t.tex))) {
        d.BindFlags |= D3D11_BIND_DEPTH_STENCIL;                 // some drivers want it for a copy of the depth
        if (target || ms < 2 || FAILED(g_dev->CreateTexture2D(&d, nullptr, &t.tex))) return false;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = view == DXGI_FORMAT_UNKNOWN ? fmt : view;
    sv.ViewDimension = ms > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DMS : D3D11_SRV_DIMENSION_TEXTURE2D; if (ms < 2) sv.Texture2D.MipLevels = 1;
    if (FAILED(g_dev->CreateShaderResourceView(t.tex, &sv, &t.srv))) return false;
    return !target || SUCCEEDED(g_dev->CreateRenderTargetView(t.tex, nullptr, &t.rtv));
}
void DropSized() {
    for (Tex* t : {&g_col, &g_raw, &g_lin, &g_ao[0], &g_ao[1], &g_air, &g_rays, &g_wet, &g_eye[0], &g_eye[1]}) Drop(*t);
    for (auto& t : g_down) Drop(t);
    for (auto& t : g_up) Drop(t);
    g_w = g_h = g_fmt = g_rawFmt = g_rawMs = 0;
}
bool Pipeline(ID3D11Device* dev) {
    if (g_dev == dev && g_vs) return true;
    Shutdown();
    g_dev = dev;
    bool ok = SUCCEEDED(dev->CreateVertexShader(g_vsCode->GetBufferPointer(), g_vsCode->GetBufferSize(), nullptr, &g_vs));
    for (int i = 0; i < PS_Count && ok; ++i) ok = SUCCEEDED(dev->CreatePixelShader(g_psCode[i]->GetBufferPointer(), g_psCode[i]->GetBufferSize(), nullptr, &g_ps[i]));
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(Cb); bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ok = ok && SUCCEEDED(dev->CreateBuffer(&bd, nullptr, &g_cb));
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.ComparisonFunc = D3D11_COMPARISON_ALWAYS; sd.MaxLOD = D3D11_FLOAT32_MAX;
    ok = ok && SUCCEEDED(dev->CreateSamplerState(&sd, &g_smL));
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    ok = ok && SUCCEEDED(dev->CreateSamplerState(&sd, &g_smP));
    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    ok = ok && SUCCEEDED(dev->CreateRasterizerState(&rd, &g_rs));
    D3D11_DEPTH_STENCIL_DESC dd{};
    dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    ok = ok && SUCCEEDED(dev->CreateDepthStencilState(&dd, &g_ds));
    for (auto& t : g_tm) {
        D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        dev->CreateQuery(&q, &t.dis); q.Query = D3D11_QUERY_TIMESTAMP; dev->CreateQuery(&q, &t.a); dev->CreateQuery(&q, &t.b); t.used = false;
    }
    if (!ok) { LOG("shaders: the video card refused"); Shutdown(); }
    return ok;
}

// Everything of the pipeline that is touched, put back at the end.
struct Keep {
    ID3D11DeviceContext* c;
    ID3D11RenderTargetView* rtv[8] = {}; ID3D11DepthStencilView* dsv = nullptr;
    D3D11_VIEWPORT vp[16]; UINT vps = 16;
    ID3D11BlendState* bs = nullptr; float bf[4]; UINT bm = 0; ID3D11DepthStencilState* ds = nullptr; UINT ref = 0; ID3D11RasterizerState* rs = nullptr;
    ID3D11VertexShader* v = nullptr; ID3D11PixelShader* p = nullptr; ID3D11GeometryShader* g = nullptr; ID3D11HullShader* h = nullptr; ID3D11DomainShader* d = nullptr;
    ID3D11ClassInstance *vi[256], *pi[256]; UINT vn = 256, pn = 256;
    ID3D11InputLayout* il = nullptr; D3D11_PRIMITIVE_TOPOLOGY top; ID3D11ShaderResourceView* sr[8] = {}; ID3D11SamplerState* sm[2] = {}; ID3D11Buffer* cb = nullptr;
    explicit Keep(ID3D11DeviceContext* x) : c(x) {
        c->OMGetRenderTargets(8, rtv, &dsv); c->RSGetViewports(&vps, vp); c->OMGetBlendState(&bs, bf, &bm); c->OMGetDepthStencilState(&ds, &ref); c->RSGetState(&rs);
        c->VSGetShader(&v, vi, &vn); c->PSGetShader(&p, pi, &pn); c->GSGetShader(&g, nullptr, nullptr); c->HSGetShader(&h, nullptr, nullptr); c->DSGetShader(&d, nullptr, nullptr);
        c->IAGetInputLayout(&il); c->IAGetPrimitiveTopology(&top); c->PSGetShaderResources(0, 8, sr); c->PSGetSamplers(0, 2, sm); c->PSGetConstantBuffers(0, 1, &cb);
    }
    ~Keep() {
        ID3D11ShaderResourceView* none[8] = {};
        c->PSSetShaderResources(0, 8, none);
        c->OMSetRenderTargets(8, rtv, dsv); c->RSSetViewports(vps, vp); c->OMSetBlendState(bs, bf, bm); c->OMSetDepthStencilState(ds, ref); c->RSSetState(rs);
        c->VSSetShader(v, vi, vn); c->PSSetShader(p, pi, pn); c->GSSetShader(g, nullptr, 0); c->HSSetShader(h, nullptr, 0); c->DSSetShader(d, nullptr, 0);
        c->IASetInputLayout(il); c->IASetPrimitiveTopology(top); c->PSSetShaderResources(0, 8, sr); c->PSSetSamplers(0, 2, sm); c->PSSetConstantBuffers(0, 1, &cb);
        for (auto*& x : rtv) Drop(x);
        for (auto*& x : sr) Drop(x);
        for (auto*& x : sm) Drop(x);
        for (UINT i = 0; i < vn; ++i) Drop(vi[i]);
        for (UINT i = 0; i < pn; ++i) Drop(pi[i]);
        Drop(dsv); Drop(bs); Drop(ds); Drop(rs); Drop(v); Drop(p); Drop(g); Drop(h); Drop(d); Drop(il); Drop(cb);
    }
};

ID3D11DeviceContext* g_ctx = nullptr;
Cb g_v;
void Pass(int ps, ID3D11RenderTargetView* to, int w, int h, std::initializer_list<ID3D11ShaderResourceView*> in) {
    ID3D11ShaderResourceView* s[8] = {};
    g_ctx->PSSetShaderResources(0, 8, s);
    g_ctx->OMSetRenderTargets(1, &to, nullptr);
    g_v.px[0] = (float)w; g_v.px[1] = (float)h; g_v.px[2] = 1.f / w; g_v.px[3] = 1.f / h;
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(g_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    memcpy(m.pData, &g_v, sizeof g_v);
    g_ctx->Unmap(g_cb, 0);
    D3D11_VIEWPORT vp{0, 0, (float)w, (float)h, 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    int n = 0;
    for (auto* v : in) s[n++] = v;
    g_ctx->PSSetShaderResources(0, 8, s);
    g_ctx->PSSetShader(g_ps[ps], nullptr, 0);
    g_ctx->Draw(3, 0);
}
void Pass(int ps, const Tex& to, std::initializer_list<ID3D11ShaderResourceView*> in) { Pass(ps, to.rtv, to.w, to.h, in); }

// The formats of a depth buffer: the family that can be copied and the one that can be read.
bool DepthFormats(DXGI_FORMAT f, DXGI_FORMAT& copy, DXGI_FORMAT& read) {
    switch (f) {
    case DXGI_FORMAT_D24_UNORM_S8_UINT: case DXGI_FORMAT_R24G8_TYPELESS: copy = DXGI_FORMAT_R24G8_TYPELESS; read = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; return true;
    case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: case DXGI_FORMAT_R32G8X24_TYPELESS: copy = DXGI_FORMAT_R32G8X24_TYPELESS; read = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS; return true;
    case DXGI_FORMAT_D32_FLOAT: case DXGI_FORMAT_R32_TYPELESS: copy = DXGI_FORMAT_R32_TYPELESS; read = DXGI_FORMAT_R32_FLOAT; return true;
    case DXGI_FORMAT_D16_UNORM: case DXGI_FORMAT_R16_TYPELESS: copy = DXGI_FORMAT_R16_TYPELESS; read = DXGI_FORMAT_R16_UNORM; return true;
    default: return false;
    }
}
bool Srgb(DXGI_FORMAT f) { return f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB; }
bool Float(DXGI_FORMAT f) { return f == DXGI_FORMAT_R16G16B16A16_FLOAT || f == DXGI_FORMAT_R11G11B10_FLOAT || f == DXGI_FORMAT_R32G32B32A32_FLOAT; }
bool Plain(DXGI_FORMAT f) { return f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8X8_UNORM || f == DXGI_FORMAT_R10G10B10A2_UNORM; }

void Set(float* v, float a, float b, float c, float d) { v[0] = a; v[1] = b; v[2] = c; v[3] = d; }
void Set3(float* v, const float* p, float d) { memcpy(v, p, 12); v[3] = d; }
float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void ReadTimers() {
    for (auto& t : g_tm) {
        if (!t.used) continue;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d; UINT64 a, b;
        if (g_ctx->GetData(t.dis, &d, sizeof d, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK || g_ctx->GetData(t.a, &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK || g_ctx->GetData(t.b, &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) continue;
        t.used = false;
        if (!d.Disjoint && b > a) { float ms = (float)((b - a) * 1000.0 / d.Frequency), was = g_cost; g_cost = was > 0 ? was + (ms - was) * 0.05f : ms; }
    }
}

bool Draw(ID3D11DeviceContext* ctx, const Frame& f, const Config& c, float time, float dt, ID3D11RenderTargetView* to, ID3D11DepthStencilView* dsv) {
    ID3D11Device* dev = nullptr; to->GetDevice(&dev); if (!dev) return false;
    const bool piped = Pipeline(dev); dev->Release();       // the game keeps the device alive
    if (!piped) return false;
    g_ctx = ctx;
    // ---- the picture
    ID3D11Resource* res = nullptr; ID3D11Texture2D* src = nullptr;
    to->GetResource(&res); if (res) res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&src); Drop(res);
    if (!src) return false;
    D3D11_TEXTURE2D_DESC d; src->GetDesc(&d);
    D3D11_RENDER_TARGET_VIEW_DESC rv; to->GetDesc(&rv);
    const DXGI_FORMAT view = rv.Format == DXGI_FORMAT_UNKNOWN ? d.Format : rv.Format;
    if (d.Width < 64 || d.Height < 64 || d.ArraySize != 1 || (rv.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2D && rv.Texture2D.MipSlice) || !(Srgb(view) || Float(view) || Plain(view))) {
        static bool told = false; if (!told) { told = true; LOG("shaders: a target of %ux%u, format %d/%d is not supported", d.Width, d.Height, d.Format, view); }
        src->Release(); return false;
    }
    const int w = d.Width, h = d.Height;
    // ---- the depth
    ID3D11Texture2D* zsrc = nullptr; DXGI_FORMAT zc = DXGI_FORMAT_UNKNOWN, zr = DXGI_FORMAT_UNKNOWN; D3D11_TEXTURE2D_DESC zd{};
    if (dsv && f.ok) {
        dsv->GetResource(&res); if (res) res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&zsrc); Drop(res);
        if (zsrc) { zsrc->GetDesc(&zd); if ((int)zd.Width != w || (int)zd.Height != h || zd.ArraySize != 1 || zd.MipLevels != 1 || !DepthFormats(zd.Format, zc, zr)) Drop(zsrc); }
    }
    const bool depth = zsrc != nullptr;
    bool ok = true;
    if (w != g_w || h != g_h || (int)view != g_fmt) {
        DropSized();
        ok = Make(g_col, w, h, d.Format, false, view);
        const int hw = (w + 1) / 2, hh = (h + 1) / 2;
        const DXGI_FORMAT H = DXGI_FORMAT_R16G16B16A16_FLOAT;
        ok = ok && Make(g_lin, hw, hh, DXGI_FORMAT_R32_FLOAT, true) && Make(g_ao[0], hw, hh, H, true) && Make(g_ao[1], hw, hh, H, true) && Make(g_air, hw, hh, H, true) && Make(g_wet, hw, hh, H, true)
            && Make(g_rays, w / 4, h / 4, DXGI_FORMAT_R11G11B10_FLOAT, true) && Make(g_eye[0], 1, 1, DXGI_FORMAT_R32_FLOAT, true) && Make(g_eye[1], 1, 1, DXGI_FORMAT_R32_FLOAT, true);
        for (int i = 0; i < kLv && ok; ++i) ok = Make(g_down[i], w >> (i + 1), h >> (i + 1), H, true) && (i == kLv - 1 || Make(g_up[i], w >> (i + 1), h >> (i + 1), H, true));
        g_eyeNew = true; g_haveWas = false;
        if (ok) { g_w = w; g_h = h; g_fmt = view; LOG("shaders: picture %dx%d, format %d/%d, samples %u, depth format %d (%d), samples %u, linear %d", w, h, d.Format, view, d.SampleDesc.Count, zd.Format, depth, zd.SampleDesc.Count, f.linear); }
    }
    if (ok && depth && ((int)zc != g_rawFmt || (int)zd.SampleDesc.Count != g_rawMs)) {
        ok = Make(g_raw, w, h, zc, false, zr, zd.SampleDesc.Count, zd.SampleDesc.Quality);
        if (ok) { g_rawFmt = zc; g_rawMs = zd.SampleDesc.Count; }
    }
    if (!ok) { LOG("shaders: no memory for the pictures"); DropSized(); src->Release(); Drop(zsrc); g_failed = true; return false; }

    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ReadTimers();
    Timer& tm = g_tm[g_tmAt = (g_tmAt + 1) % 4];
    const bool count = tm.dis && tm.a && tm.b && !tm.used;
    if (count) { ctx->Begin(tm.dis); ctx->End(tm.a); }
    if (d.SampleDesc.Count > 1) ctx->ResolveSubresource(g_col.tex, 0, src, 0, view); else ctx->CopySubresourceRegion(g_col.tex, 0, 0, 0, 0, src, 0, nullptr);
    if (depth) ctx->CopyResource(g_raw.tex, zsrc);
    src->Release(); Drop(zsrc);

    ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(g_vs, nullptr, 0); ctx->GSSetShader(nullptr, nullptr, 0); ctx->HSSetShader(nullptr, nullptr, 0); ctx->DSSetShader(nullptr, nullptr, 0);
    ctx->RSSetState(g_rs); ctx->OMSetDepthStencilState(g_ds, 0); ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    ID3D11SamplerState* sm[2] = {g_smL, g_smP};
    ctx->PSSetSamplers(0, 2, sm); ctx->PSSetConstantBuffers(0, 1, &g_cb);

    // ---- numbers
    const int q = std::clamp(c.shQuality, 0, 2);
    const float tanX = f.tanY * w / h;
    float jump = 0; for (int i = 0; i < 3; ++i) jump += std::fabs(f.pos[i] - g_was.pos[i]);
    const bool same = g_haveWas && jump < 2.f && std::fabs(f.tanY - g_was.tanY) < 0.02f && time - g_wasTime < 0.2f;
    const Frame& o = same ? g_was : f;
    Cb& v = g_v; v = {};
    Set3(v.cam, f.pos, f.tanY); Set3(v.right, f.right, tanX); Set3(v.up, f.up, f.nearZ); Set3(v.fwd, f.fwd, f.farZ);
    Set3(v.pcam, o.pos, o.tanY); Set3(v.pright, o.right, o.tanY * w / h); Set3(v.pup, o.up, 0); Set3(v.pfwd, o.fwd, 0);
    Set3(v.sun, f.sun, f.sunOn ? 1.f : 0.f);
    float lc[3]; for (int i = 0; i < 3; ++i) lc[i] = c.shSunCol[i] * c.shSunCol[i];
    const float facing = f.sunOn ? Dot(f.sun, f.fwd) : 0.f, front = std::clamp((facing + 0.05f) * 2.5f, 0.f, 1.f);
    const bool rays = depth && c.shRays > 0.f && front > 0.f, wet = depth && c.shWet > 0.f, air = depth && (c.shHaze > 0.f || c.shHazeFloor > 0.f), occ = depth && (c.shAo > 0.f || c.shBounce > 0.f);
    Set3(v.sunCol, lc, rays ? c.shRays * 0.9f : 0.f);
    Set(v.full, (float)w, (float)h, 1.f / w, 1.f / h);
    static const float occN[3] = {8, 14, 24}, airN[3] = {6, 10, 18}, rayN[3] = {16, 28, 48}, movN[3] = {6, 10, 16};
    Set(v.ao, occ ? c.shAo : 0.f, std::max(0.05f, c.shAoR), occ ? c.shBounce : 0.f, occN[q]);
    Set(v.haze, air ? c.shHaze : 0.f, air ? c.shHazeFloor : 0.f, airN[q], wet ? c.shWet : 0.f);
    float hc[3]; for (int i = 0; i < 3; ++i) hc[i] = c.shHazeCol[i] * c.shHazeCol[i];
    Set3(v.hazeCol, hc, rayN[q]);
    Set(v.bloom, c.shBloom, c.shBloomFrom, c.shMotion, movN[q]);
    Set(v.tone, c.shExposure, c.shAdapt, c.shContrast, c.shSat);
    Set(v.tone2, c.shWarm, (float)c.shTone, c.shSharp, c.shRelief);
    Set(v.lens, c.shVignette, c.shGrain, c.shAberr, c.shTape);
    Set(v.misc, std::fmod(time, 3600.f), depth ? 1.f : 0.f, f.linear && !Plain(view) ? 0.f : 1.f, c.shSplit ? 1.f : 0.f);

    // ---- passes
    if (depth) Pass(g_rawMs > 1 ? PS_LinMs : PS_Lin, g_lin, {g_raw.srv});
    Pass(PS_First, g_down[0], {g_col.srv});
    int lv = 1; while (lv < kLv && g_down[lv - 1].h > 12) { Pass(PS_Down, g_down[lv], {g_down[lv - 1].srv}); ++lv; }
    const Tex& small_ = g_down[lv - 1];
    for (int i = lv - 2; i >= 0; --i) Pass(PS_Up, g_up[i], {g_down[i].srv, nullptr, nullptr, nullptr, i == lv - 2 ? small_.srv : g_up[i + 1].srv});
    const Tex& glow = g_up[0];
    if (c.shAdapt > 0.f) {
        v.arg[0] = g_eyeNew ? 1.f : 1.f - std::exp(-std::clamp(dt, 0.f, 0.2f) * 1.6f);
        const int n = g_eyeAt ^ 1;
        Pass(PS_Eye, g_eye[n], {nullptr, nullptr, nullptr, nullptr, small_.srv, nullptr, g_eyeNew ? nullptr : g_eye[g_eyeAt].srv});
        g_eyeAt = n; g_eyeNew = false;
    } else g_eyeNew = true;
    if (occ) {
        Pass(PS_Occ, g_ao[0], {g_col.srv, g_lin.srv});
        Set(v.arg, 1, 0, 0, 0); Pass(PS_Soft, g_ao[1], {nullptr, g_lin.srv, g_ao[0].srv});
        Set(v.arg, 0, 1, 0, 0); Pass(PS_Soft, g_ao[0], {nullptr, g_lin.srv, g_ao[1].srv});
    }
    if (air) Pass(PS_Air, g_air, {nullptr, g_lin.srv, nullptr, nullptr, small_.srv});
    if (wet) Pass(PS_Wet, g_wet, {g_col.srv, g_lin.srv});
    if (rays) {
        const float sz = std::max(facing, 0.05f);
        Set(v.arg, std::clamp(Dot(f.sun, f.right) / (sz * tanX) * 0.5f + 0.5f, -3.f, 4.f), std::clamp(0.5f - Dot(f.sun, f.up) / (sz * f.tanY) * 0.5f, -3.f, 4.f), front, 0);
        Pass(PS_Rays, g_rays, {g_col.srv, g_lin.srv});
    }
    Set(v.arg, std::clamp((1.f / 60.f) / std::max(dt, 0.002f), 0.25f, 2.f), 0, 0, 0);
    Pass(PS_Last, to, w, h, {g_col.srv, depth ? g_lin.srv : nullptr, occ ? g_ao[0].srv : nullptr, air ? g_air.srv : nullptr, glow.srv, rays ? g_rays.srv : nullptr, c.shAdapt > 0.f ? g_eye[g_eyeAt].srv : nullptr, wet ? g_wet.srv : nullptr});
    if (count) { ctx->End(tm.b); ctx->End(tm.dis); tm.used = true; }
    g_was = f; g_haveWas = f.ok; g_wasTime = time;
    return true;
}

} // namespace

void Prepare(const std::string& dir) {
    g_mark = dir + "shaders.try";
    const std::wstring w = WidePath(g_mark);
    g_crashed = GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (g_crashed) { DeleteFileW(w.c_str()); LOG("shaders: the last start did not end well, switched off"); }
    int none = 0;
    if (g_compiled.compare_exchange_strong(none, 1)) if (HANDLE t = CreateThread(nullptr, 0, CompileThread, nullptr, 0, nullptr)) CloseHandle(t);
}
bool Crashed() { return g_crashed; }
void Retry() { g_crashed = false; if (g_compiled != 3) g_failed = false; }
void Alive() { if (g_good > 0 && g_good < 400) DeleteFileW(WidePath(g_mark).c_str()); }
State Now() { return (State)g_state.load(); }
float Cost() { return g_cost; }

bool Run(ID3D11DeviceContext* ctx, const Frame& f, const Config& c, float time, float dt, ID3D11RenderTargetView* to) {
    if (!ctx || g_failed) { g_state = SS_Failed; return false; }
    if (g_compiled == 0) { g_compiled = 1; CompileAll(); }
    if (g_compiled == 1) { g_state = SS_Wait; return false; }
    if (g_compiled == 3) { g_state = SS_Failed; g_failed = true; return false; }
    if (g_good == 0 && !g_mark.empty()) if (FILE* m = _wfopen(WidePath(g_mark).c_str(), L"wb")) fclose(m);
    ID3D11RenderTargetView* rtv = nullptr; ID3D11DepthStencilView* dsv = nullptr;
    ctx->OMGetRenderTargets(1, &rtv, &dsv);
    bool done = false, depth = false;
    if (ID3D11RenderTargetView* t = to ? to : rtv) {
        Keep keep(ctx);
        depth = f.ok && !to && dsv;
        done = Draw(ctx, f, c, time, dt, t, to ? nullptr : dsv);
    }
    Drop(rtv); Drop(dsv);
    if (done) {
        g_state = depth && g_v.misc[1] > 0.5f ? SS_Full : SS_Flat;
        if (++g_good == 1) LOG("shaders: first frame, depth %d", g_v.misc[1] > 0.5f);
        if (g_good == 400 && !g_mark.empty()) DeleteFileW(WidePath(g_mark).c_str());
    } else if (g_failed) g_state = SS_Failed;
    return done;
}

void Shutdown() {
    DropSized();
    Drop(g_vs); for (auto*& p : g_ps) Drop(p);
    Drop(g_cb); Drop(g_smL); Drop(g_smP); Drop(g_rs); Drop(g_ds);
    for (auto& t : g_tm) { Drop(t.dis); Drop(t.a); Drop(t.b); t.used = false; }
    g_dev = nullptr; g_haveWas = false; g_eyeNew = true;
}

// ---------------------------------------------------------------- ready looks
namespace {
struct Item { float Config::*f; float v[8]; };
//                                        video  film   horror mist   noir   tape   bright light
const char* const kNames[] = {"Максимальная красота", "Кино", "Хоррор", "Туман", "Нуар", "Старая плёнка", "Сочный", "Лёгкий"};
const Item kLook[] = {
    {&Config::shSunPower,  {1.35f, 1.1f,  0.35f, 0.7f,  1.2f,  0.9f,  1.3f,  1.1f}},
    {&Config::shSunHigh,   {27.f,  34.f,  16.f,  30.f,  24.f,  32.f,  42.f,  34.f}},
    {&Config::shRays,      {0.50f, 0.35f, 0.45f, 0.7f,  0.6f,  0.3f,  0.4f,  0.f}},
    {&Config::shAo,        {1.0f,  0.8f,  1.4f,  0.8f,  1.3f,  0.8f,  0.7f,  0.7f}},
    {&Config::shAoR,       {0.7f,  0.6f,  0.9f,  0.7f,  0.8f,  0.6f,  0.5f,  0.5f}},
    {&Config::shBounce,    {0.7f,  0.6f,  0.2f,  0.4f,  0.2f,  0.4f,  0.9f,  0.f}},
    {&Config::shHaze,      {0.40f, 0.20f, 0.45f, 1.5f,  0.35f, 0.25f, 0.05f, 0.f}},
    {&Config::shHazeFloor, {0.45f, 0.15f, 0.9f,  1.3f,  0.4f,  0.1f,  0.f,   0.f}},
    {&Config::shBloom,     {0.55f, 0.6f,  0.45f, 0.7f,  0.7f,  0.8f,  0.7f,  0.4f}},
    {&Config::shBloomFrom, {0.65f, 0.7f,  0.6f,  0.6f,  0.6f,  0.55f, 0.8f,  0.8f}},
    {&Config::shMotion,    {0.65f, 0.4f,  0.5f,  0.3f,  0.4f,  0.3f,  0.2f,  0.f}},
    {&Config::shWet,       {0.f,   0.f,   0.45f, 0.2f,  0.7f,  0.f,   0.15f, 0.f}},
    {&Config::shExposure,  {1.25f, 1.20f, 1.00f, 1.1f,  1.20f, 1.1f,  1.2f,  1.10f}},
    {&Config::shAdapt,     {0.35f, 0.3f,  0.1f,  0.2f,  0.2f,  0.2f,  0.3f,  0.f}},
    {&Config::shContrast,  {1.12f, 1.12f, 1.20f, 0.96f, 1.3f,  0.95f, 1.12f, 1.1f}},
    {&Config::shSat,       {0.82f, 1.0f,  0.55f, 0.75f, 0.f,   0.7f,  1.35f, 1.05f}},
    {&Config::shWarm,      {0.35f, 0.12f, -0.35f, -0.1f, 0.f,  0.3f,  0.1f,  0.1f}},
    {&Config::shSharp,     {0.45f, 0.3f,  0.35f, 0.1f,  0.4f,  0.f,   0.35f, 0.3f}},
    {&Config::shRelief,    {0.45f, 0.2f,  0.4f,  0.1f,  0.35f, 0.f,   0.2f,  0.f}},
    {&Config::shVignette,  {0.35f, 0.35f, 0.75f, 0.3f,  0.65f, 0.5f,  0.15f, 0.2f}},
    {&Config::shGrain,     {0.10f, 0.15f, 0.35f, 0.1f,  0.5f,  0.6f,  0.f,   0.f}},
    {&Config::shAberr,     {0.10f, 0.15f, 0.35f, 0.1f,  0.f,   0.8f,  0.f,   0.f}},
    {&Config::shTape,      {0.f,   0.f,   0.f,   0.f,   0.f,   0.9f,  0.f,   0.f}},
};
const float kSunCol[8][3] = {{1.f, 0.80f, 0.55f}, {1.f, 0.88f, 0.72f}, {0.62f, 0.75f, 1.f}, {0.95f, 0.95f, 1.f}, {1.f, 1.f, 1.f}, {1.f, 0.82f, 0.58f}, {1.f, 0.92f, 0.74f}, {1.f, 0.9f, 0.76f}};
const float kHazeCol[8][3] = {{0.95f, 0.86f, 0.74f}, {0.95f, 0.92f, 0.86f}, {0.70f, 0.82f, 0.95f}, {0.90f, 0.93f, 0.96f}, {0.9f, 0.9f, 0.9f}, {0.95f, 0.86f, 0.72f}, {0.95f, 0.95f, 0.95f}, {0.95f, 0.92f, 0.88f}};
const int kTone[8] = {1, 1, 1, 2, 1, 2, 2, 2};
}
int Presets() { return (int)std::size(kNames); }
const char* PresetName(int i) { return i >= 0 && i < Presets() ? kNames[i] : ""; }
void PresetSet(int i, Config& c) {
    if (i < 0 || i >= Presets()) return;
    for (auto& k : kLook) c.*k.f = k.v[i];
    for (int n = 0; n < 3; ++n) { c.shSunCol[n] = kSunCol[i][n]; c.shHazeCol[n] = kHazeCol[i][n]; }
    c.shTone = kTone[i];
    c.shSun = i != 7;                                  // the light one: no second light in the scene
}
int PresetIs(const Config& c) {
    for (int i = 0; i < Presets(); ++i) {
        bool same = c.shTone == kTone[i] && c.shSun == (i != 7);
        for (auto& k : kLook) same = same && std::fabs(c.*k.f - k.v[i]) < 0.002f;
        for (int n = 0; n < 3; ++n) same = same && std::fabs(c.shSunCol[n] - kSunCol[i][n]) < 0.004f && std::fabs(c.shHazeCol[n] - kHazeCol[i][n]) < 0.004f;
        if (same) return i;
    }
    return -1;
}

} // namespace shd
