// ZenClient - the picture of a model for the menu: poses and a small software renderer. Part of models.cpp.

// ======================================================================== poses
// Turns of single bones about their joints in the bind space, then down the tree.
static void Solve(const M34 (&turn)[kBones], V shift, Pose& out) {
    M34 world[kBones];
    bool done[kBones] = {};
    std::function<void(int)> go = [&](int b) {
        if (done[b]) return;
        done[b] = true;
        M34 up = Move(shift);
        if (kBone[b].parent >= 0) { go(kBone[b].parent); up = world[kBone[b].parent]; }
        world[b] = up * About(Joint(b), turn[b]);
    };
    for (int b = 0; b < kBones; ++b) { go(b); memcpy(out[b], world[b].m, sizeof world[b].m); }
}
static void Stand(M34 (&t)[kBones], float armDown) {
    for (auto& s : kSide) {
        t[s.upper] = Turn({0, 1, 0}, s.s * armDown);
        t[s.fore] = Turn({0, 0, 1}, s.s * -0.12f) * Turn({0, 1, 0}, s.s * 0.10f);
        t[s.thigh] = Turn({0, 1, 0}, s.s * 0.21f);
        t[s.foot] = Turn({0, 1, 0}, s.s * -0.21f);
        for (auto& f : s.finger) for (int b : f) t[b] = Turn({0, 1, 0}, s.s * 0.18f);
    }
}
void IdlePose(float t, Pose& out) {
    M34 r[kBones];
    float a = std::sin(t * 1.7f);
    Stand(r, 1.22f + 0.02f * a);
    r[B_Spine2] = Turn({1, 0, 0}, 0.012f * a);
    r[B_Head] = Turn({0, 0, 1}, 0.10f * std::sin(t * 0.6f)) * Turn({1, 0, 0}, 0.02f * a);
    Solve(r, {}, out);
}
void WalkPose(float t, Pose& out) {
    M34 r[kBones];
    Stand(r, 1.2f);
    for (auto& s : kSide) {
        float p = std::sin(t * 5 + (s.s > 0 ? kPi : 0));
        r[s.thigh] = Turn({1, 0, 0}, 0.55f * p) * r[s.thigh];
        r[s.calf] = Turn({1, 0, 0}, 0.35f - 0.35f * std::cos(t * 5 + (s.s > 0 ? kPi : 0)));
        r[s.upper] = Turn({1, 0, 0}, -0.5f * p) * r[s.upper];
        r[s.fore] = Turn({0, 0, 1}, s.s * -0.7f);
    }
    r[B_Spine] = Turn({1, 0, 0}, 0.10f);
    r[B_Head] = Turn({0, 0, 1}, 0.3f * std::sin(t));
    Solve(r, {0, 0, 0}, out);
}

// ======================================================================== the renderer
void Render(const Model& m, const Pose& pose, const View& view, int w, int h, std::vector<uint32_t>& out) {
    const int SS = 2, W2 = w * SS, H2 = h * SS;
    // plain locals: with MinGW a thread_local vector is destroyed after its memory is gone when a thread ends
    std::vector<uint32_t> col;
    std::vector<float> dep;
    struct P { float x, y, z, u, v, l; };
    std::vector<P> pt;
    out.assign((size_t)std::max(w, 0) * std::max(h, 0), 0);
    if (w < 4 || h < 4 || m.tw < 1 || m.tex.size() < (size_t)m.tw * m.th) return;
    col.assign((size_t)W2 * H2, 0);
    dep.assign((size_t)W2 * H2, -1e9f);
    pt.resize(m.v.size());

    float cy = std::cos(view.yaw), sy = std::sin(view.yaw), cp = std::cos(view.pitch), sp = std::sin(view.pitch);
    float scale = H2 / std::max(1.f, view.z1 - view.z0) * view.zoom, mid = (view.z0 + view.z1) * 0.5f;
    V key = Norm({-0.45f, -0.75f, 0.6f}), rim = Norm({0.8f, 0.55f, 0.35f});
    for (size_t i = 0; i < m.v.size(); ++i) {
        const Vert& s = m.v[i];
        V p{s.p[0], s.p[1], s.p[2]}, n{s.n[0], s.n[1], s.n[2]}, q, r;
        for (int k = 0; k < 4; ++k) if (s.w[k] > 0) {
            M34 a; memcpy(a.m, pose[s.b[k]], sizeof a.m);
            q = q + a.Pt(p) * s.w[k]; r = r + a.Dir(n) * s.w[k];
        }
        // turn about the vertical axis, then tilt; the viewer is at -Y
        auto spin = [&](V a) { V b{a.x * cy - a.y * sy, a.x * sy + a.y * cy, a.z}; return V{b.x, b.y * cp - b.z * sp, b.y * sp + b.z * cp}; };
        V e = spin({q.x, q.y - 2.8f, q.z - mid}), nn = Norm(spin(r));
        float l = 0.42f + 0.62f * std::max(0.f, Dot(nn, key)) + 0.22f * std::max(0.f, Dot(nn, rim)) + 0.10f * nn.z;
        // the space is left-handed: for a viewer who looks along +Y the right hand is -X
        pt[i] = {W2 * 0.5f - e.x * scale, H2 * 0.5f - e.z * scale, -e.y, s.uv[0] * m.tw, s.uv[1] * m.th, l};
    }
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
        const P &a = pt[m.idx[t]], &b = pt[m.idx[t + 1]], &c = pt[m.idx[t + 2]];
        float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (area <= 1e-4f) continue;                         // seen from behind
        int x0 = std::max(0, (int)std::floor(std::min({a.x, b.x, c.x}))), x1 = std::min(W2 - 1, (int)std::ceil(std::max({a.x, b.x, c.x})));
        int y0 = std::max(0, (int)std::floor(std::min({a.y, b.y, c.y}))), y1 = std::min(H2 - 1, (int)std::ceil(std::max({a.y, b.y, c.y})));
        float inv = 1 / area;
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float wb = ((px - a.x) * (c.y - a.y) - (py - a.y) * (c.x - a.x)) * inv, wc = ((b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x)) * inv, wa = 1 - wb - wc;
            if (wa < -1e-4f || wb < -1e-4f || wc < -1e-4f) continue;
            float z = a.z * wa + b.z * wb + c.z * wc;
            size_t at = (size_t)y * W2 + x;
            if (z <= dep[at]) continue;
            dep[at] = z;
            int tx = (int)std::floor(a.u * wa + b.u * wb + c.u * wc), ty = (int)std::floor(a.v * wa + b.v * wb + c.v * wc);
            tx %= m.tw; ty %= m.th; if (tx < 0) tx += m.tw; if (ty < 0) ty += m.th;
            uint32_t s = m.tex[(size_t)ty * m.tw + tx];
            float l = a.l * wa + b.l * wb + c.l * wc;
            auto ch = [&](int sh) { return (uint32_t)std::min(255.f, (s >> sh & 255) * l); };
            col[at] = 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
        }
    }
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        uint32_t r = 0, g = 0, b = 0, n = 0;
        for (int j = 0; j < SS; ++j) for (int i = 0; i < SS; ++i) {
            uint32_t c = col[(size_t)(y * SS + j) * W2 + x * SS + i];
            if (c >> 24) { r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; ++n; }
        }
        if (n) out[(size_t)y * w + x] = (n * 255 / (SS * SS)) << 24 | (b / n) << 16 | (g / n) << 8 | r / n;
    }
}
