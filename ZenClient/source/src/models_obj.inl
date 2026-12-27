// ZenClient - OBJ models of the player: reading, textures, fitting onto Granny's skeleton, the cache. Part of models.cpp.

static const size_t kMaxVerts = 60000, kMaxTris = 150000;
static const float kTall = 226;

static std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
static std::string Utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static bool ReadAll(const std::wstring& path, std::string& out, size_t limit) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    _fseeki64(f, 0, SEEK_END);
    long long n = _ftelli64(f);
    rewind(f);
    bool ok = n >= 0 && (size_t)n <= limit;
    if (ok) { out.resize((size_t)n); ok = fread(out.data(), 1, out.size(), f) == out.size(); }
    fclose(f);
    return ok;
}
static bool Exists(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }

// A picture as RGBA with the last row first (v = 0 is the bottom), scaled to w x h; 0: its own size, at most 2048.
static bool ReadPicture(const std::wstring& path, int& w, int& h, std::vector<uint32_t>& out) {
    IWICImagingFactory* f = nullptr; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* c = nullptr; IWICBitmapScaler* sc = nullptr;
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) &&
              SUCCEEDED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr));
    UINT pw = 0, ph = 0;
    if (ok) ok = SUCCEEDED(fr->GetSize(&pw, &ph)) && pw && ph && pw <= 16384 && ph <= 16384;
    if (ok && !w) { float k = std::min(1.f, 2048.f / std::max(pw, ph)); w = std::max(1, (int)(pw * k)); h = std::max(1, (int)(ph * k)); }
    if (ok) ok = SUCCEEDED(f->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
    if (ok) ok = SUCCEEDED(f->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(c, w, h, WICBitmapInterpolationModeFant));
    if (ok) {
        std::vector<uint32_t> t((size_t)w * h);
        ok = SUCCEEDED(sc->CopyPixels(nullptr, w * 4, (UINT)(t.size() * 4), (BYTE*)t.data()));
        out.resize(t.size());
        for (int y = 0; y < h; ++y) memcpy(&out[(size_t)y * w], &t[(size_t)(h - 1 - y) * w], (size_t)w * 4);
        for (auto& p : out) p |= 0xFF000000u;
    }
    if (sc) sc->Release();
    if (c) c->Release();
    if (fr) fr->Release();
    if (d) d->Release();
    if (f) f->Release();
    return ok;
}

struct Mtl { std::string name, map; float kd[3] = {0.7f, 0.7f, 0.7f}; };
static std::string Trim(const std::string& s) { size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
template <typename F> static void Lines(const std::string& t, F f) {
    for (size_t p = 0; p < t.size();) {
        size_t e = t.find('\n', p);
        if (e == std::string::npos) e = t.size();
        std::string l = Trim(t.substr(p, e - p));
        if (!l.empty() && l[0] != '#') if (!f(l)) return;
        p = e + 1;
    }
}
// A texture named in the MTL is looked for next to the model only.
static std::wstring FindPicture(const std::wstring& dir, std::string name) {
    std::replace(name.begin(), name.end(), '/', '\\');
    size_t s = name.find_last_of('\\');
    std::string base = s == std::string::npos ? name : name.substr(s + 1);
    bool inside = name.find("..") == std::string::npos && name.find(':') == std::string::npos && !name.empty() && name[0] != '\\';
    if (inside && Exists(dir + Wide(name))) return dir + Wide(name);
    if (base.empty() || base.find(':') != std::string::npos) return L"";
    for (const wchar_t* sub : {L"", L"textures\\", L"texture\\"}) if (Exists(dir + sub + Wide(base))) return dir + sub + Wide(base);
    return L"";
}

// ---- the skeleton guessed from the shape: turns and stretches every limb onto Granny's one
struct Fit {
    V sh[2], tip[2]; float len[2]; V hip[2], knee[2], ankle[2];
    M34 map[kBones], turn[kBones];
};
static void Segment(V a0, V b0, V a1, V b1, M34& map, M34& turn) {
    V d0 = Norm(b0 - a0), d1 = Norm(b1 - a1), ax = Cross(d0, d1);
    float c = std::clamp(Dot(d0, d1), -1.f, 1.f), k = Len(b1 - a1) / std::max(1e-3f, Len(b0 - a0)) - 1;
    turn = Len(ax) > 1e-4f ? Turn(ax, std::acos(c)) : M34();
    M34 s;                                   // stretch along d0 only
    float d[3] = {d0.x, d0.y, d0.z};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) s.m[i * 4 + j] += k * d[i] * d[j];
    map = Move(a1) * turn * s * Move(a0 * -1);
}
static Fit MakeFit(const std::vector<V>& p) {
    Fit f;
    const float H = kTall;
    for (int i = 0; i < 2; ++i) {
        const Side& s = kSide[i];
        float reach = 0;
        for (auto& v : p) if (v.z > 0.30f * H && v.z < 0.97f * H) reach = std::max(reach, v.x * s.s);
        V sum; int n = 0;
        for (auto& v : p) if (v.z > 0.30f * H && v.z < 0.97f * H && v.x * s.s > reach - 0.03f * H) { sum = sum + v; ++n; }
        V tip = n ? sum * (1.f / n) : V{s.s * 0.5f * H, 2.8f, 0.78f * H};
        f.sh[i] = {s.s * 0.104f * H, 2.8f, 0.79f * H};
        if (reach < 0.17f * H) tip = {s.s * std::max(reach * 0.9f, 0.11f * H), 2.8f, 0.46f * H};          // arms along the body
        else if (tip.z > 0.66f * H && tip.z < 0.9f * H) f.sh[i].z = tip.z;                              // T-pose: the arm is level
        f.tip[i] = tip;
        V d = tip - f.sh[i];
        f.len[i] = std::max(Len(d), 0.1f * H);
        V S = Joint(s.upper), E = Joint(s.fore), W1 = Joint(s.hand), T = Joint(s.finger[2][1]), end = W1 + Norm(T - W1) * 25;
        V e0 = f.sh[i] + d * 0.44f, w0 = f.sh[i] + d * 0.80f;
        Segment(f.sh[i], e0, S, E, f.map[s.upper], f.turn[s.upper]);
        Segment(e0, w0, E, W1, f.map[s.fore], f.turn[s.fore]);
        Segment(w0, tip, W1, end, f.map[s.hand], f.turn[s.hand]);

        V foot; n = 0;
        for (auto& v : p) if (v.z < 0.06f * H && v.x * s.s > 0) { foot = foot + v; ++n; }
        float fx = n ? std::fabs(foot.x / n) : 0.06f * H;
        f.hip[i] = {s.s * std::clamp(fx * 0.9f, 0.03f * H, 0.07f * H), 2.8f, 0.51f * H};
        f.ankle[i] = {s.s * std::max(fx, 0.02f * H), 2.8f, 0.064f * H};
        f.knee[i] = Mix(f.hip[i], f.ankle[i], 0.5f);
        V T1 = Joint(s.thigh), C = Joint(s.calf), F = Joint(s.foot);
        Segment(f.hip[i], f.knee[i], T1, C, f.map[s.thigh], f.turn[s.thigh]);
        Segment(f.knee[i], f.ankle[i], C, F, f.map[s.calf], f.turn[s.calf]);
        f.map[s.foot] = Move(V{F.x - f.ankle[i].x, 0, 0});
    }
    return f;
}
static W FitWeights(const Fit& f, V p) {
    const float H = kTall;
    int i = p.x > 0;
    const Side& s = kSide[i];
    V d = Norm(f.tip[i] - f.sh[i]), q = p - f.sh[i];
    float t = Dot(q, d), r = Len(q - d * t), level = std::clamp(std::fabs(d.x) * 1.5f - 0.5f, 0.f, 1.f);
    float lim = (0.055f + 0.07f * level) * H + 0.6f * level * std::max(0.f, t - 0.14f * H);
    float arm = Step(-0.02f * H, 0.045f * H, t) * (1 - Step(lim, lim + 0.03f * H, r)) * (1 - Step(f.len[i] + 0.06f * H, f.len[i] + 0.10f * H, t));
    // arms along the body: what is nearer to the middle than the arm itself belongs to the hips
    float inner = (p.x - (f.sh[i].x + d.x * t)) * s.s;
    arm *= std::max(level, Step(-0.045f * H, -0.032f * H, inner));
    W w;
    if (arm > 0) {
        W a = Chain(t, {{-999, s.upper}, {0.44f * f.len[i], s.fore}, {0.80f * f.len[i], s.hand}}, 0.025f * H);
        for (int k = 0; k < a.n; ++k) w.Add(a.b[k], a.w[k] * arm);
    }
    if (arm < 1) {
        W a = Chain(p.z, {{-999, -1}, {118, B_Spine}, {152, B_Spine2}, {167, B_Spine3}, {186, B_Neck}, {196, B_Head}}, 7);
        float left = std::clamp(0.5f - p.x / (0.035f * H), 0.f, 1.f);
        for (int k = 0; k < a.n; ++k) {
            float v = a.w[k] * (1 - arm);
            if (a.b[k] >= 0) { w.Add(a.b[k], v); continue; }
            for (int j = 0; j < 2; ++j) {
                const Side& l = kSide[j];
                W c = Chain(-p.z, {{-999, l.thigh}, {-0.287f * H, l.calf}, {-0.062f * H, l.foot}}, 6);
                for (int m = 0; m < c.n; ++m) w.Add(c.b[m], c.w[m] * v * (j ? 1 - left : left));
            }
        }
    }
    return w;
}

bool LoadObj(const std::wstring& path, int turn, int up, Model& out, std::string& err) {
    out = Model();
    auto fail = [&](const char* e) { err = e; return false; };
    std::string text;
    if (!ReadAll(path, text, 120u << 20)) return fail(Exists(path) ? "Файл слишком большой (больше 120 МБ) или занят" : "Файл не найден");
    std::wstring dir = path.substr(0, path.find_last_of(L'\\') + 1);

    std::vector<V> pos, nor;
    std::vector<std::array<float, 2>> tex;
    struct Corner { int v, t, n; };
    struct Face { Corner c[3]; int mtl; };
    std::vector<Face> faces;
    std::vector<Mtl> mtl(1);
    std::vector<std::string> libs;
    int cur = 0;
    bool many = false;
    Lines(text, [&](const std::string& l) {
        const char* s = l.c_str();
        char* e;
        auto num = [&]() { float v = strtof(s, &e); s = e; return std::isfinite(v) ? v : 0.f; };
        if (l[0] == 'v' && (l[1] == ' ' || l[1] == '\t')) { s += 2; V v; v.x = num(); v.y = num(); v.z = num(); pos.push_back(v); }
        else if (l[0] == 'v' && l[1] == 't') { s += 2; float u = num(), v = num(); tex.push_back({u, v}); }
        else if (l[0] == 'v' && l[1] == 'n') { s += 2; V v; v.x = num(); v.y = num(); v.z = num(); nor.push_back(v); }
        else if (l[0] == 'f' && (l[1] == ' ' || l[1] == '\t')) {
            ++s;
            std::vector<Corner> c;
            for (;;) {
                while (*s == ' ' || *s == '\t') ++s;
                long v = strtol(s, &e, 10);
                if (e == s) break;
                s = e;
                Corner o{(int)v, 0, 0};
                if (*s == '/') { ++s; long a = strtol(s, &e, 10); if (e != s) o.t = (int)a; s = e; if (*s == '/') { ++s; a = strtol(s, &e, 10); if (e != s) o.n = (int)a; s = e; } }
                auto fix = [](int i, size_t n) { if (i < 0) i += (int)n + 1; return i >= 1 && (size_t)i <= n ? i - 1 : -1; };
                o.v = fix(o.v, pos.size()); o.t = fix(o.t, tex.size()); o.n = fix(o.n, nor.size());
                if (o.v >= 0) c.push_back(o);
                while (*s && *s != ' ' && *s != '\t') ++s;
            }
            for (size_t i = 2; i < c.size(); ++i) faces.push_back({{c[0], c[i - 1], c[i]}, cur});
            if (faces.size() > kMaxTris) { many = true; return false; }
        } else if (!l.compare(0, 7, "usemtl ")) {
            std::string n = Trim(l.substr(7));
            cur = 0;
            for (size_t i = 1; i < mtl.size(); ++i) if (mtl[i].name == n) cur = (int)i;
            if (!cur) { cur = (int)mtl.size(); mtl.push_back({}); mtl.back().name = n; }
        } else if (!l.compare(0, 7, "mtllib ")) libs.push_back(Trim(l.substr(7)));
        return true;
    });
    if (many) return fail("Слишком сложная модель: больше 150 000 треугольников. Упростите её (в Blender: модификатор Decimate)");
    if (faces.empty() || pos.size() < 4) return fail("В файле нет граней: это не модель OBJ или она пустая");

    // ---- materials
    for (auto& lib : libs) {
        std::string t;
        std::wstring f = FindPicture(dir, lib);       // the same "next to the model" rule
        if (f.empty() || !ReadAll(f, t, 4u << 20)) continue;
        Mtl* m = nullptr;
        Lines(t, [&](const std::string& l) {
            if (!l.compare(0, 7, "newmtl ")) { m = nullptr; std::string n = Trim(l.substr(7)); for (auto& x : mtl) if (&x != &mtl[0] && x.name == n) m = &x; }
            else if (m && !l.compare(0, 3, "Kd ")) sscanf(l.c_str() + 3, "%f %f %f", &m->kd[0], &m->kd[1], &m->kd[2]);
            else if (m && !l.compare(0, 7, "map_Kd ")) {
                std::string v = Trim(l.substr(7));
                while (!v.empty() && v[0] == '-') {        // options before the name: -s 1 1 1
                    size_t p = v.find_first_of(" \t");
                    if (p == std::string::npos) { v.clear(); break; }
                    v = Trim(v.substr(p));
                    for (;;) { size_t q = v.find_first_of(" \t"); std::string w = v.substr(0, q); char* e; strtof(w.c_str(), &e); if (q == std::string::npos || (*e && w != "on" && w != "off")) break; v = Trim(v.substr(q)); }
                }
                m->map = v;
            }
            return true;
        });
    }
    std::vector<int> slot(mtl.size(), -1), used;
    for (auto& f : faces) if (slot[f.mtl] < 0) { slot[f.mtl] = (int)used.size(); used.push_back(f.mtl); }
    if (used.size() > 64) return fail("Слишком много материалов: больше 64. Объедините их в одну текстуру");
    std::wstring beside;                                // no picture in the MTL: one with the name of the model
    { std::wstring b = path.substr(0, path.find_last_of(L'.')); for (const wchar_t* e : {L".png", L".jpg", L".jpeg", L".bmp"}) if (beside.empty() && Exists(b + e)) beside = b + e; }
    auto picture = [&](const Mtl& m) { std::wstring f = m.map.empty() ? L"" : FindPicture(dir, m.map); return f.empty() ? beside : f; };
    int grid = 1;
    while (grid * grid < (int)used.size()) ++grid;
    bool one = used.size() == 1;
    if (one) {
        std::wstring f = picture(mtl[used[0]]);
        if (f.empty() || tex.empty() || !ReadPicture(f, out.tw, out.th, out.tex)) {
            const float* k = mtl[used[0]].kd;
            out.tw = out.th = 4;
            auto c = [&](int i) { return (uint32_t)(std::clamp(k[i], 0.f, 1.f) * 255); };
            out.tex.assign(16, 0xFF000000u | c(2) << 16 | c(1) << 8 | c(0));
        }
    } else {
        int cell = grid <= 2 ? 1024 : grid <= 4 ? 512 : 256;
        out.tw = out.th = cell * grid;
        out.tex.assign((size_t)out.tw * out.th, 0xFF808080u);
        for (size_t i = 0; i < used.size(); ++i) {
            const Mtl& m = mtl[used[i]];
            int w = cell, h = cell;
            std::vector<uint32_t> px;
            std::wstring f = picture(m);
            if (f.empty() || tex.empty() || !ReadPicture(f, w, h, px)) {
                auto c = [&](int k) { return (uint32_t)(std::clamp(m.kd[k], 0.f, 1.f) * 255); };
                px.assign((size_t)cell * cell, 0xFF000000u | c(2) << 16 | c(1) << 8 | c(0));
            }
            for (int y = 0; y < cell; ++y) memcpy(&out.tex[((i / grid) * cell + y) * (size_t)out.tw + (i % grid) * cell], &px[(size_t)y * cell], (size_t)cell * 4);
        }
    }

    // ---- into the space of the skeleton
    auto axes = [&](V a) {
        V r = up == 1 ? V{-a.x, a.y, a.z} : V{-a.x, -a.z, a.y};
        for (int i = 0; i < (turn & 3); ++i) r = {-r.y, r.x, r.z};
        return r;
    };
    std::vector<char> live(pos.size());
    for (auto& f : faces) for (auto& c : f.c) live[c.v] = 1;
    V lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    std::vector<V> pts;
    for (size_t i = 0; i < pos.size(); ++i) {
        pos[i] = axes(pos[i]);
        if (!live[i]) continue;
        V a = pos[i];
        lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)}; hi = {std::max(hi.x, a.x), std::max(hi.y, a.y), std::max(hi.z, a.z)};
        pts.push_back(a);
    }
    float tall = hi.z - lo.z;
    if (!(tall > 1e-6f) || !std::isfinite(tall)) return fail("У модели нет высоты");
    std::vector<float> ys;
    for (auto& a : pts) ys.push_back(a.y);
    std::nth_element(ys.begin(), ys.begin() + ys.size() / 2, ys.end());
    float k = kTall / tall, cx = (lo.x + hi.x) * 0.5f, cy = ys[ys.size() / 2];
    auto place = [&](V a) { return V{(a.x - cx) * k, (a.y - cy) * k + 2.8f, (a.z - lo.z) * k}; };
    for (auto& a : pts) a = place(a);
    Fit fit = MakeFit(pts);

    struct Key { int v, t, n, m; bool operator==(const Key& o) const { return v == o.v && t == o.t && n == o.n && m == o.m; } };
    struct KeyHash { size_t operator()(const Key& k) const { return Hash(k.v) * 31u ^ Hash(k.t + 7) * 17u ^ Hash(k.n + 13) ^ Hash(k.m) * 5u; } };
    std::unordered_map<Key, int, KeyHash> seen;
    std::vector<int> from;                              // position index of every vertex
    bool noNormals = nor.empty();
    for (auto& f : faces) {
        // tiles of an atlas cannot repeat: bring the triangle back into the picture
        float su = 0, sv = 0;
        int shiftKey = 0;
        if (!one && f.c[0].t >= 0 && f.c[1].t >= 0 && f.c[2].t >= 0) {
            su = std::floor(std::min({tex[f.c[0].t][0], tex[f.c[1].t][0], tex[f.c[2].t][0]}) + 1e-4f); sv = std::floor(std::min({tex[f.c[0].t][1], tex[f.c[1].t][1], tex[f.c[2].t][1]}) + 1e-4f);
            shiftKey = ((int)std::clamp(su, -50.f, 50.f) * 101 + (int)std::clamp(sv, -50.f, 50.f)) * 64;
        }
        int id[3];
        for (int i = 0; i < 3; ++i) {
            const Corner& c = f.c[i];
            if (c.n < 0) noNormals = true;
            Key key{c.v, c.t, c.n, slot[f.mtl] + shiftKey};
            auto it = seen.find(key);
            if (it != seen.end()) { id[i] = it->second; continue; }
            if (out.v.size() >= kMaxVerts) return fail("Слишком сложная модель: больше 60 000 вершин. Упростите её (в Blender: модификатор Decimate)");
            Vert o{};
            V p = place(pos[c.v]), n = c.n >= 0 ? axes(nor[c.n]) : V{}, q, m;
            FitWeights(fit, p).Put(o);
            for (int j = 0; j < 4; ++j) if (o.w[j] > 0) { q = q + fit.map[o.b[j]].Pt(p) * o.w[j]; m = m + fit.turn[o.b[j]].Dir(n) * o.w[j]; }
            m = Norm(m);
            o.p[0] = q.x; o.p[1] = q.y; o.p[2] = q.z; o.n[0] = m.x; o.n[1] = m.y; o.n[2] = m.z;
            float u = c.t >= 0 ? tex[c.t][0] - su : 0.5f, v = c.t >= 0 ? tex[c.t][1] - sv : 0.5f;
            if (!one) { float pad = 1.f / out.tw; int s = slot[f.mtl]; u = (s % grid + std::clamp(u, 0.f, 1.f) * (1 - 2 * pad * grid)) / grid + pad; v = (s / grid + std::clamp(v, 0.f, 1.f) * (1 - 2 * pad * grid)) / grid + pad; }
            o.uv[0] = u; o.uv[1] = v;
            id[i] = (int)out.v.size();
            seen[key] = id[i];
            from.push_back(c.v);
            out.v.push_back(o);
        }
        if (id[0] != id[1] && id[1] != id[2] && id[0] != id[2]) { out.idx.push_back(id[0]); out.idx.push_back(id[2]); out.idx.push_back(id[1]); }     // the space is mirrored: turn them over
    }
    if (out.idx.empty()) return fail("У модели нет ни одного целого треугольника");
    if (noNormals) {
        std::vector<V> acc(pos.size());
        auto P = [&](int i) { const float* p = out.v[i].p; return V{p[0], p[1], p[2]}; };
        for (size_t t = 0; t + 2 < out.idx.size(); t += 3) {
            const int* i = &out.idx[t];
            V n = Cross(P(i[1]) - P(i[0]), P(i[2]) - P(i[0]));
            for (int j = 0; j < 3; ++j) acc[from[i[j]]] = acc[from[i[j]]] + n;
        }
        for (size_t i = 0; i < out.v.size(); ++i) { V n = Norm(acc[from[i]]); out.v[i].n[0] = n.x; out.v[i].n[1] = n.y; out.v[i].n[2] = n.z; }
    }
    return true;
}

// ======================================================================== Grandpa
bool FitGrandpa(const std::vector<std::string>& names, const std::vector<std::array<float, 12>>& binds, std::vector<int>& bone, std::vector<std::array<float, 12>>& out) {
    size_t n = names.size();
    if (!n || binds.size() < n) return false;
    auto at = [&](const std::string& s) { for (size_t i = 0; i < n; ++i) if (names[i] == s || !names[i].compare(0, s.size() + 1, s + ".")) return (int)i; return -1; };
    // where his joints are in his own mesh: the matrices are turns with one common scale
    auto joint = [&](int i) {
        const auto& m = binds[i];
        float k = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
        if (!(k > 1e-9f)) k = 1;
        return V{-(m[0] * m[3] + m[4] * m[7] + m[8] * m[11]) / k, -(m[1] * m[3] + m[5] * m[7] + m[9] * m[11]) / k, -(m[2] * m[3] + m[6] * m[7] + m[10] * m[11]) / k};
    };
    struct Limb { int upper, fore, hand, mid, thigh, calf, foot; } l[2];
    for (int i = 0; i < 2; ++i) {
        std::string e = i ? ".R" : ".L";
        l[i] = {at("upArm" + e), at("lowArm" + e), at("hand" + e), at("mid1" + e), at("upLeg" + e), at("lowLeg" + e), at("foot" + e)};
        for (int b : {l[i].upper, l[i].fore, l[i].hand, l[i].mid, l[i].thigh, l[i].calf, l[i].foot}) if (b < 0) return false;
    }
    V hip = (joint(l[0].thigh) + joint(l[1].thigh)) * 0.5f, neck = (joint(l[0].upper) + joint(l[1].upper)) * 0.5f;
    V gh = (Joint(B_LThigh) + Joint(B_RThigh)) * 0.5f, gn = (Joint(B_LUpper) + Joint(B_RUpper)) * 0.5f;
    if (!(neck.z - hip.z > 1e-6f)) return false;
    float k = (gn.z - gh.z) / (neck.z - hip.z);
    M34 size;
    size.m[0] = size.m[5] = size.m[10] = k;
    M34 torso = Move(gh) * size * Move(hip * -1), limb[2][6], turn;
    for (int i = 0; i < 2; ++i) {
        const Side& s = kSide[i];
        auto seg = [&](V a, V b, V ga, V gb, M34& to) { Segment(a * k, b * k, ga, gb, to, turn); to = to * size; };
        V S = joint(l[i].upper), E = joint(l[i].fore), H = joint(l[i].hand), M = joint(l[i].mid), T = joint(l[i].thigh), C = joint(l[i].calf), F = joint(l[i].foot);
        V gH = Joint(s.hand), gd = Norm((Joint(s.finger[2][0]) + Joint(s.finger[3][0])) * 0.5f - gH);
        seg(S, E, Joint(s.upper), Joint(s.fore), limb[i][0]); seg(E, H, Joint(s.fore), gH, limb[i][1]); seg(H, M, gH, gH + gd * (Len(M - H) * k), limb[i][2]);
        seg(T, C, Joint(s.thigh), Joint(s.calf), limb[i][3]); seg(C, F, Joint(s.calf), Joint(s.foot), limb[i][4]);
        limb[i][5] = Move(Joint(s.foot)) * size * Move(F * -1);
    }
    bone.assign(n, B_Spine);
    out.assign(n, {});
    for (size_t j = 0; j < n; ++j) {
        const std::string& b = names[j];
        auto is = [&](const char* p) { return !b.compare(0, strlen(p), p); };
        int i = b.find(".R") != std::string::npos;
        const Side& s = kSide[i];
        const M34* t = &torso;
        if (is("Spine1")) bone[j] = B_Spine2;
        else if (is("Spine2")) bone[j] = B_Spine3;
        else if (is("Neck")) bone[j] = B_Neck;
        else if (is("granpaHead")) bone[j] = B_Head;
        else if (is("Shoulder")) bone[j] = s.clav;
        else if (is("upArm")) { bone[j] = s.upper; t = &limb[i][0]; }
        else if (is("lowArm")) { bone[j] = s.fore; t = &limb[i][1]; }
        else if (is("upLeg")) { bone[j] = s.thigh; t = &limb[i][3]; }
        else if (is("lowLeg")) { bone[j] = s.calf; t = &limb[i][4]; }
        else if (is("foot") || is("toe")) { bone[j] = s.foot; t = &limb[i][5]; }
        else if (b.find('.') != std::string::npos) { bone[j] = s.hand; t = &limb[i][2]; }      // the hand and its fingers
        M34 g;
        memcpy(g.m, kBone[bone[j]].bind, sizeof g.m);
        g = g * *t;
        memcpy(out[j].data(), g.m, sizeof g.m);
    }
    return true;
}

// ======================================================================== lists and the cache
const std::vector<Entry>& Builtin() {
    static const std::vector<Entry> v = [] { std::vector<Entry> r; for (auto& c : kChars) r.push_back({c.key, c.name, c.desc}); return r; }();
    return v;
}
std::string Folder() { return g_baseDir + "configs\\models\\"; }
std::vector<Entry> Files() {
    std::vector<Entry> r;
    std::wstring root = Wide(Folder());
    auto scan = [&](const std::wstring& sub, bool dirs) {
        std::vector<std::wstring> in;
        WIN32_FIND_DATAW d;
        HANDLE h = FindFirstFileW((root + sub + L"*").c_str(), &d);
        if (h == INVALID_HANDLE_VALUE) return in;
        do {
            std::wstring n = d.cFileName;
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (dirs && n[0] != L'.') in.push_back(n + L"\\"); continue; }
            if (n.size() > 4 && !_wcsicmp(n.c_str() + n.size() - 4, L".obj") && r.size() < 200) r.push_back({"file:" + Utf8(sub + n), Utf8(n.substr(0, n.size() - 4)), Utf8(sub + n)});
        } while (FindNextFileW(h, &d));
        FindClose(h);
        return in;
    };
    for (auto& s : scan(L"", true)) scan(s, false);
    std::sort(r.begin(), r.end(), [](const Entry& a, const Entry& b) { return a.desc < b.desc; });
    return r;
}
bool Known(const std::string& key) {
    if (key.empty() || key == kGrandpa) return true;
    if (!key.compare(0, 5, "file:")) return key.size() > 9 && key.size() < 300 && key.find("..") == std::string::npos && key.find(':', 5) == std::string::npos && key[5] != '\\' && key.find('/') == std::string::npos;
    for (auto& c : kChars) if (key == c.key) return true;
    return false;
}

struct Slot { State st = MS_None; Ptr m; std::string err; unsigned used = 0; };
static std::mutex g_mtx;
static std::map<std::string, Slot> g_slots;
static unsigned g_use = 0, g_gen = 0;

State Get(const std::string& key, int turn, int up, Ptr& out, std::string* err) {
    out = nullptr;
    if (!Known(key) || key.empty() || key == kGrandpa) return MS_None;
    std::lock_guard<std::mutex> lk(g_mtx);
    bool file = !key.compare(0, 5, "file:");
    std::string id = file ? key + "|" + std::to_string(turn & 3) + std::to_string(up == 1) : key;
    Slot& s = g_slots[id];
    s.used = ++g_use;
    if (s.st == MS_None) {
        if (!file) {
            auto m = std::make_shared<Model>();
            for (int i = 0; i < kCharCount; ++i) if (key == kChars[i].key) BuildCharacter(i, *m);
            s.m = m; s.st = MS_Ready;
        } else {
            s.st = MS_Loading;
            unsigned gen = g_gen;
            std::thread([=] {
                auto m = std::make_shared<Model>();
                std::string e;
                HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                bool ok = false;
                try { ok = LoadObj(Wide(Folder() + key.substr(5)), turn, up, *m, e); } catch (const std::exception&) { e = "Не хватило памяти"; }
                if (SUCCEEDED(co)) CoUninitialize();
                m->key = key;
                size_t a = key.find_last_of("\\:") + 1;
                m->name = key.substr(a, key.size() - a - 4);
                LOG("models: %s ok=%d verts=%zu tris=%zu tex=%dx%d %s", key.c_str(), ok, m->v.size(), m->idx.size() / 3, m->tw, m->th, e.c_str());
                std::lock_guard<std::mutex> lk2(g_mtx);
                if (gen != g_gen) return;                   // the list was refreshed meanwhile
                Slot& t = g_slots[id];
                t.st = ok ? MS_Ready : MS_Failed; t.m = ok ? m : nullptr; t.err = e;
            }).detach();
        }
        // textures are big: only the last few files stay in memory
        int files = 0;
        for (auto& p : g_slots) files += !p.first.compare(0, 5, "file:") && p.second.st != MS_Loading;
        while (files > 4) {
            auto old = g_slots.end();
            for (auto it = g_slots.begin(); it != g_slots.end(); ++it) if (!it->first.compare(0, 5, "file:") && it->second.st != MS_Loading && (old == g_slots.end() || it->second.used < old->second.used)) old = it;
            g_slots.erase(old); --files;
        }
    }
    auto it = g_slots.find(id);
    if (it == g_slots.end()) return MS_Loading;
    out = it->second.m;
    if (err) *err = it->second.err;
    return it->second.st;
}
void Forget() {
    std::lock_guard<std::mutex> lk(g_mtx);
    ++g_gen;
    for (auto it = g_slots.begin(); it != g_slots.end();) if (!it->first.compare(0, 5, "file:")) it = g_slots.erase(it); else ++it;
}
