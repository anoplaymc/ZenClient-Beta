// ZenClient - builds a house of house.hpp out of the engine's own parts: meshes with the materials of the level, box
// colliders, a floor for the enemies (NavMeshSurface) and lamps.
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
//
// The house stands far away from the level. Two places are used in turn: the next house is built and its floor is checked
// while the player is still in the old one. Whatever goes wrong is written to the log and ends as "failed".
namespace hs {
using world::P3;
using house::Plan;
struct Lamp { uint32_t light = 0; P3 p; };
struct Set {
    bool on = false;
    Plan plan; house::Build build; P3 at;
    std::vector<uint32_t> gos, meshes;
    std::vector<Lamp> lamps;
    uint32_t surface = 0;
};
Set now, next;                          // the house in use, the one being built
int slot = 0, wait = -1;
bool inited = false, usable = false;
void *kMesh = nullptr, *kFilter = nullptr, *kRender = nullptr, *kBox = nullptr, *kSurface = nullptr, *kV3 = nullptr, *kV2 = nullptr, *kInt = nullptr;
const MethodInfo *mMesh = nullptr, *mVerts = nullptr, *mUv = nullptr, *mTris = nullptr, *mNormals = nullptr, *mTangents = nullptr, *mBounds = nullptr, *mSetMesh = nullptr, *mGetMat = nullptr,
                 *mSetMat = nullptr, *mLayer = nullptr, *mTag = nullptr, *mCenter = nullptr, *mSize = nullptr, *mBake = nullptr, *mProbes = nullptr;
struct { int agent = -1, collect = -1, size = -1, center = -1, geometry = -1, over = -1, voxel = -1; } S;
void (*lightRange)(Il2CppObject*, float) = nullptr;
std::unordered_map<std::string, uint32_t> mats;     // of the level
uint32_t shapes[house::SH_Count] = {}, lantern = 0, lanternGo = 0;
std::vector<uint32_t> things;                       // everything put into the house, by index
float flick = 0;

V3 To3(P3 p) { return {p.x, p.y, p.z}; }
bool Away() { return now.on; }

void Init() {
    if (inited) return;
    inited = true;
    const char *core = "UnityEngine.CoreModule.dll", *phys = "UnityEngine.PhysicsModule.dll";
    kMesh = il2::Class(core, "UnityEngine", "Mesh"); kFilter = il2::Class(core, "UnityEngine", "MeshFilter"); kRender = il2::Class(core, "UnityEngine", "MeshRenderer");
    kBox = il2::Class(phys, "UnityEngine", "BoxCollider"); kSurface = il2::Class("Unity.AI.Navigation.dll", "Unity.AI.Navigation", "NavMeshSurface");
    kV3 = il2::Class(core, "UnityEngine", "Vector3"); kV2 = il2::Class(core, "UnityEngine", "Vector2"); kInt = il2::Class("mscorlib.dll", "System", "Int32");
    mMesh = il2::Method(kMesh, ".ctor", 0); mVerts = il2::Method(kMesh, "set_vertices", 1); mUv = il2::Method(kMesh, "set_uv", 1); mTris = il2::Method(kMesh, "set_triangles", 1);
    mNormals = il2::Method(kMesh, "RecalculateNormals", 0); mTangents = il2::Method(kMesh, "RecalculateTangents", 0); mBounds = il2::Method(kMesh, "RecalculateBounds", 0);
    mSetMesh = il2::Method(kFilter, "set_sharedMesh", 1); mGetMat = il2::Method(U::C.Renderer, "get_sharedMaterial", 0); mSetMat = il2::Method(U::C.Renderer, "set_sharedMaterial", 1);
    mProbes = il2::Method(U::C.Renderer, "set_lightProbeUsage", 1);
    mLayer = il2::Method(U::C.GameObject, "set_layer", 1); mTag = il2::Method(U::C.GameObject, "set_tag", 1);
    mCenter = il2::Method(kBox, "set_center", 1); mSize = il2::Method(kBox, "set_size", 1); mBake = il2::Method(kSurface, "BuildNavMesh", 0);
    auto f = [&](const char* n) { return kSurface ? il2::FieldOffset(kSurface, n) : -1; };
    S.agent = f("m_AgentTypeID"); S.collect = f("m_CollectObjects"); S.size = f("m_Size"); S.center = f("m_Center"); S.geometry = f("m_UseGeometry"); S.over = f("m_OverrideVoxelSize"); S.voxel = f("m_VoxelSize");
    lightRange = reinterpret_cast<decltype(lightRange)>(il2::ResolveICall("UnityEngine.Light::set_range(System.Single)"));
    usable = kMesh && kFilter && kRender && kBox && kSurface && kV3 && kV2 && kInt && mMesh && mVerts && mUv && mTris && mNormals && mBounds && mSetMesh && mGetMat && mSetMat && mLayer && mTag && mCenter && mSize && mBake
        && S.collect >= 0 && S.size >= 0 && S.center >= 0 && S.geometry >= 0 && fb::createGo && fb::addComp && fb::destroy && fb::trSetRot && il2::HasArrays() && U::HasFloor();
    LOG("house: usable=%d mesh=%d%d%d%d%d box=%d%d surface=%d%d fields=%d/%d/%d/%d/%d arrays=%d floor=%d range=%d tangents=%d probes=%d", usable, !!mMesh, !!mVerts, !!mUv, !!mTris, !!mSetMesh, !!mCenter, !!mSize, !!kSurface, !!mBake,
        S.collect, S.size, S.center, S.geometry, S.voxel, il2::HasArrays(), U::HasFloor(), lightRange != nullptr, !!mTangents, !!mProbes);
}

// ---------------------------------------------------------------- parts
Il2CppObject* NewGo(const char* name, P3 at, int layer, const char* tag) {
    Il2CppObject* go = il2::New(U::C.GameObject);
    if (!go) return nullptr;
    fb::createGo(go, il2::Str(name));
    if (!il2::Alive(go)) return nullptr;
    U::SetPos(U::AnyTransform(go), To3(at));
    void* a[1] = {&layer};
    il2::Invoke(mLayer, go, a);
    if (tag) { void* t[1] = {il2::Str(tag)}; il2::Invoke(mTag, go, t); }
    return go;
}
Il2CppObject* Add(Il2CppObject* go, void* k) { Il2CppObject* c = go ? fb::addComp(go, il2::TypeObject(k)) : nullptr; return il2::Alive(c) ? c : nullptr; }
Il2CppArray* Array(void* k, const void* data, size_t n, size_t size) {
    Il2CppArray* a = il2::ArrayNew(k, n);
    if (a && n) memcpy(reinterpret_cast<uint8_t*>(a) + offsetof(Il2CppArray, items), data, n * size);
    return a;
}
Il2CppObject* NewMesh(const house::Mesh& m) {
    if (m.v.empty() || m.v.size() > 65000) { LOG("house: a mesh of %zu points", m.v.size()); return nullptr; }
    Il2CppObject* o = il2::New(kMesh);
    bool ok = false, all = true;
    il2::Invoke(mMesh, o, nullptr, &ok); if (!ok || !il2::Alive(o)) return nullptr;
    std::vector<int> t(m.t.begin(), m.t.end());
    void* a[1];
    a[0] = Array(kV3, m.v.data(), m.v.size(), 12); if (!a[0]) return nullptr;
    il2::Invoke(mVerts, o, a, &ok); all &= ok;
    a[0] = Array(kV2, m.uv.data(), m.uv.size() / 2, 8); if (!a[0]) return nullptr;
    il2::Invoke(mUv, o, a, &ok); all &= ok;
    a[0] = Array(kInt, t.data(), t.size(), 4); if (!a[0]) return nullptr;
    il2::Invoke(mTris, o, a, &ok); all &= ok;
    il2::Invoke(mNormals, o, nullptr); if (mTangents) il2::Invoke(mTangents, o, nullptr); il2::Invoke(mBounds, o, nullptr);
    if (!all) { fb::destroy(o, 0.f); return nullptr; }
    return o;
}
void ReadMaterials() {
    for (auto& [k, h] : mats) il2::GcFree(h);
    mats.clear();
    Il2CppArray* a = U::FindObjectsOfType(U::C.Renderer);
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* m = il2::Invoke(mGetMat, a->items[i], nullptr);
        if (!il2::Alive(m)) continue;
        std::string n = U::Name(m);
        if (!n.empty() && !mats.count(n)) mats[n] = il2::GcNew(m);
    }
    LOG("house: %zu materials in the level", mats.size());
}
Il2CppObject* Material(std::initializer_list<const char*> names) {
    for (const char* n : names) if (auto it = mats.find(n); it != mats.end()) if (Il2CppObject* m = il2::GcGet(it->second); il2::Alive(m)) return m;
    return nullptr;
}
Il2CppObject* WallMaterial(int look, int mat) {
#define FLOOR "TexturesCom_WoodPlanksFloors0026_1_seamless_S2", "TexturesCom_WoodPlanksOld0292_7_seamless_S2", "TexturesCom_WoodFine0077_6_seamless_S2"
#define WALL "TexturesCom_PlasterPaintWorn0094_1_seamless_S", "TexturesCom_PlywoodPainted0055_1_seamless_S", "Brick_Bigger_0"
#define WOOD "OldWood", "TCom_WoodPlanksOld0247_3_seamless_S", "TexturesCom_WoodFine0077_6_seamless_S2", "WoodFine0072_3_S"
    static const std::initializer_list<const char*> t[house::LK_Count][house::MT_Count] = {
        {{FLOOR}, {WALL}, {"TCom_WoodPlanksBeamed0056_1_seamless_S", FLOOR}, {"TexturesCom_WoodFine0077_6_seamless_S2", WOOD}, {WOOD}},
        {{"TCom_MetalFloorsBare0026_1_seamless_S", "TexturesCom_ConcreteMossy0090_7_seamless_S", FLOOR}, {"TexturesCom_PlywoodPainted0055_1_seamless_S", WALL}, {WALL}, {"MetalPainted0064_2_S", "iron2", WOOD}, {"MetalBase0046_3_M", "iron2", WOOD}},
        {{"TexturesCom_ConcreteMossy0090_7_seamless_S", "TCom_ConcreteBare0113_5_S", FLOOR}, {"TCom_BrickLargeSpecial0153_1_seamless_S", "Brick_Bigger_0", WALL}, {"TCom_ConcreteBare0113_5_S", "TexturesCom_ConcreteMossy0090_7_seamless_S", WALL}, {"TCom_Rust0141_1_seamless_S", "iron2", WOOD}, {"TCom_WoodPlanksOld0247_3_seamless_S", WOOD}},
        {{"TexturesCom_WoodPlanksOld0292_7_seamless_S", FLOOR}, {"TCom_WoodPlanksOverlapping0049_1_seamless_S", "TCom_WoodPlanksOld0247_3_seamless_S", WALL}, {"TCom_WoodPlanksOld0042_11_seamless_S", "TCom_WoodPlanksBeamed0056_1_seamless_S", FLOOR}, {"WoodFine0072_3_S", WOOD}, {WOOD}}};
#undef FLOOR
#undef WALL
#undef WOOD
    if (Il2CppObject* m = Material(t[std::clamp(look, 0, (int)house::LK_Count - 1)][std::clamp(mat, 0, (int)house::MT_Count - 1)])) return m;
    for (auto& [k, h] : mats) if (k.find("seamless") != std::string::npos) if (Il2CppObject* m = il2::GcGet(h); il2::Alive(m)) return m;      // any wall of the level
    return nullptr;
}
Il2CppObject* ThingMaterial(int shape) {
    switch (shape) {
    case house::SH_Soul: return Material({"YellowBulb", "EyeGOLD", "GoldCoin", "TexturesCom_BronzeCopper0097_1_S"});
    case house::SH_Coins: case house::SH_Cup: case house::SH_Candle: return Material({"GoldCoin", "EyeGOLD", "TexturesCom_BronzeCopper0097_1_S", "iron2"});
    case house::SH_Gem: return Material({"EyeGOLD", "Red_0", "GoldCoin", "iron2"});
    case house::SH_Vase: case house::SH_Figure: return Material({"TexturesCom_BronzeCopper0097_1_S", "GoldCoin", "iron2"});
    case house::SH_Can: return Material({"TexturesCom_RustPaint0305_1_seamless_S", "Red_0", "iron2"});
    case house::SH_Tunnel: return Material({"TexturesCom_ConcreteMossy0090_7_seamless_S", "TCom_ConcreteBare0113_5_S", "Brick_Bigger_0"});
    case house::SH_DoorMotor: case house::SH_PanelBox: case house::SH_FuseBox: case house::SH_Gate: case house::SH_Engine: return Material({"iron2", "MetalBase0046_3_M", "MetalPainted0064_2_S"});
    }
    return Material({"OldWood", "WoodFine0072_3_S", "TexturesCom_WoodFine0077_6_seamless_S2"});
}
bool Show(Il2CppObject* go, Il2CppObject* mesh, Il2CppObject* mat) {
    Il2CppObject *f = Add(go, kFilter), *r = Add(go, kRender);
    if (!f || !r || !mesh || !mat) return false;
    void *a[1] = {mesh}, *b[1] = {mat}; int off = 0; void* p[1] = {&off};
    il2::Invoke(mSetMesh, f, a); il2::Invoke(mSetMat, r, b);
    if (mProbes) il2::Invoke(mProbes, r, p);        // the probes of the real house mean nothing here
    return true;
}
void Free(std::vector<uint32_t>& v, bool destroy) { for (uint32_t h : v) { Il2CppObject* o = il2::GcGet(h); if (destroy && il2::Alive(o)) fb::destroy(o, 0.f); il2::GcFree(h); } v.clear(); }
void Clear(Set& s) {
    Free(s.gos, true); Free(s.meshes, true);
    for (auto& l : s.lamps) il2::GcFree(l.light);
    il2::GcFree(s.surface);
    s = Set();
}
void ClearThings() { Free(things, true); }

Il2CppObject* PointLight(P3 at, float range, float power, const float* col, std::vector<uint32_t>& owner) {
    if (!fb::kLight || !fb::lightType || !fb::lightIntensity || !lightRange) return nullptr;
    Il2CppObject *go = NewGo("ZenClient Lamp", at, 0, nullptr), *l = Add(go, fb::kLight);
    if (go) owner.push_back(il2::GcNew(go));
    if (!l) return nullptr;
    fb::lightType(l, 2);                            // Point
    if (fb::lightShadows) fb::lightShadows(l, 0);
    if (fb::lightRenderMode) fb::lightRenderMode(l, 1);
    if (fb::lightCulling) fb::lightCulling(l, -1);
    Color c{col[0], col[1], col[2], 1.f};
    if (fb::lightColor) fb::lightColor(l, &c);
    lightRange(l, range); fb::lightIntensity(l, power);
    return l;
}

// ---------------------------------------------------------------- the house
P3 Sum(P3 a, P3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
bool Build(Set& s) {
    s.build = house::Boxes(s.plan);
    if (mats.empty() || !Material({"TexturesCom_WoodPlanksFloors0026_1_seamless_S2", "OldWood"})) ReadMaterials();
    // ---- what is seen: one body per room and material
    for (auto& part : house::Meshes(s.build)) {
        Il2CppObject *mesh = NewMesh(part.m), *mat = WallMaterial(s.plan.look, part.mat);
        if (!mesh || !mat) { LOG("house: no %s for part %d/%d", mesh ? "material" : "mesh", part.chunk, part.mat); return false; }
        s.meshes.push_back(il2::GcNew(mesh));
        Il2CppObject* go = NewGo("ZenClient House", s.at, 6, nullptr);
        if (!go) return false;
        s.gos.push_back(il2::GcNew(go));
        if (!Show(go, mesh, mat)) return false;
    }
    // ---- what is walked on and into: one body for the floors of a room, one for its walls, one for each flight of steps
    std::map<std::pair<int, bool>, Il2CppObject*> bodies; int count = 0;
    for (auto& b : s.build.boxes) {
        if (!b.solid) continue;
        Il2CppObject* go = nullptr; V3 c = To3(b.c), size{b.half.x * 2, b.half.y * 2, b.half.z * 2};
        if (b.slope >= 0) {
            go = NewGo("ZenClient Steps", Sum(s.at, b.c), 6, "golv");
            if (!go) return false;
            s.gos.push_back(il2::GcNew(go));
            float q[4]; house::SlopeRot(b.slope, q); Quat r{q[0], q[1], q[2], q[3]};
            fb::trSetRot(U::AnyTransform(go), &r); c = V3{0, 0, 0};
        } else {
            Il2CppObject*& have = bodies[{b.chunk, b.floor}];
            if (!have) { have = NewGo(b.floor ? "ZenClient Floor" : "ZenClient Wall", s.at, 6, b.floor ? "golv" : nullptr); if (!have) return false; s.gos.push_back(il2::GcNew(have)); }
            go = have;
        }
        Il2CppObject* box = Add(go, kBox);
        if (!box) { LOG("house: no collider"); return false; }
        void *a[1] = {&c}, *d[1] = {&size};
        il2::Invoke(mCenter, box, a); il2::Invoke(mSize, box, d); ++count;
    }
    for (auto& l : s.build.lights) {
        const P3 at = Sum(s.at, l); Il2CppObject* o = PointLight(at, 13.f, 1.f, g_cfg.ntLampCol, s.gos);
        s.lamps.push_back({o ? il2::GcNew(o) : 0, at});
    }
    LOG("house: '%s' look %d %dx%dx%d, %zu bodies, %d colliders, %zu lamps at %.0f %.0f %.0f", s.plan.name.c_str(), s.plan.look, s.plan.w, s.plan.h, s.plan.f, s.gos.size(), count, s.lamps.size(), s.at.x, s.at.y, s.at.z);
    return true;
}
bool Bake(Set& s) {
    const P3 mid{s.at.x + s.plan.w * house::kCell / 2, s.at.y + s.plan.f * house::kTall / 2, s.at.z + s.plan.h * house::kCell / 2};
    Il2CppObject* go = NewGo("ZenClient Ground", mid, 0, nullptr);
    if (!go) return false;
    s.gos.push_back(il2::GcNew(go));
    Il2CppObject* f = Add(go, kSurface);
    if (!f) { LOG("house: no surface"); return false; }
    s.surface = il2::GcNew(f);
    if (S.agent >= 0) il2::At<int>(f, S.agent) = 0;      // the enemies: "Humanoid"
    il2::At<int>(f, S.collect) = 1;                       // Volume
    il2::At<int>(f, S.geometry) = 1;                      // PhysicsColliders
    il2::At<V3>(f, S.size) = V3{s.plan.w * house::kCell + 4, s.plan.f * house::kTall + 6, s.plan.h * house::kCell + 4};
    il2::At<V3>(f, S.center) = V3{0, 0, 0};
    if (S.over >= 0 && S.voxel >= 0) { il2::At<bool>(f, S.over) = true; il2::At<float>(f, S.voxel) = 0.18f; }
    LARGE_INTEGER a, b, q; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&a);
    bool ok = false; il2::Invoke(mBake, f, nullptr, &ok);
    QueryPerformanceCounter(&b);
    LOG("house: floor for the enemies ok=%d in %.0f ms", ok, (b.QuadPart - a.QuadPart) * 1000.0 / q.QuadPart);
    return ok;
}
// Is there floor for the enemies where the plan says it is?
bool Good(Set& s) {
    int all = 0, good = 0; bool ends = true;
    for (int i = 0; i < (int)s.plan.c.size(); ++i) {
        if (!s.plan.Walk(i) || s.plan.c[i].stair >= 0 || i == s.plan.pit) continue;
        const P3 p = Sum(s.at, s.plan.Spot(i)); V3 h; ++all;
        const bool ok = U::FloorAt(To3(p), 1.5f, h) && std::fabs(h.y - p.y) < 0.8f;
        good += ok; if (i == s.plan.start || i == s.plan.exit) ends &= ok;
    }
    LOG("house: floor in %d of %d cells, start and exit %d", good, all, ends);
    return ends && all && good >= all * 0.9f;
}

bool Busy() { return wait >= 0; }
bool Begin(const Plan& p) {
    Init();
    if (!usable) return false;
    Clear(next);
    slot ^= 1;
    next.plan = p; next.at = {500, 12, slot ? 0.f : 300.f};
    if (!Build(next)) { Clear(next); return false; }
    next.on = true; wait = 0;
    return true;
}
// 0: not ready yet, 1: the house is there, now is the new one, -1: it did not work.
int Step() {
    if (wait < 0) return -1;
    ++wait;
    if (wait == 3 && !Bake(next)) { Clear(next); wait = -1; return -1; }
    if (wait < 5) return 0;
    wait = -1;
    if (!Good(next)) { Clear(next); return -1; }
    return 1;
}
void Enter() { ClearThings(); Clear(now); now = std::move(next); next = Set(); }

// The level is gone or the player goes back to the house of the game.
void Leave() {
    ClearThings(); Clear(now); Clear(next); wait = -1;
    for (auto& [k, h] : mats) il2::GcFree(h);
    mats.clear();
    for (uint32_t& h : shapes) { Il2CppObject* o = il2::GcGet(h); if (il2::Alive(o)) fb::destroy(o, 0.f); il2::GcFree(h); h = 0; }
    if (Il2CppObject* o = il2::GcGet(lanternGo); il2::Alive(o)) fb::destroy(o, 0.f);
    il2::GcFree(lantern); il2::GcFree(lanternGo); lantern = lanternGo = 0;
}

// power: 0..1 of the lamps; dark: most of them are out
void Light(float power, bool dark, float dt, P3 eye) {
    if (!now.on) return;
    flick += dt;
    const Config& c = g_cfg;
    for (size_t i = 0; i < now.lamps.size(); ++i) {
        Il2CppObject* l = il2::GcGet(now.lamps[i].light);
        if (!il2::Alive(l)) continue;
        float k = dark && i % 4 ? 0.f : dark ? 0.6f : 1.f;
        if (c.ntFlicker) { const float t = std::sin(flick * 11.f + i * 2.4f) * std::sin(flick * 3.7f + i * 1.3f); if (i % 3 == 0 || power < 0.35f) k *= t > 0.72f ? 0.35f : 1.f; }
        Color col{c.ntLampCol[0], c.ntLampCol[1], c.ntLampCol[2], 1.f};
        if (fb::lightColor) fb::lightColor(l, &col);
        fb::lightIntensity(l, k * power * c.ntBright * 1.6f);
    }
    if (fb::ok && !c.fullBright) {
        const float a = c.ntAmbient * (dark ? 0.35f : 0.35f + 0.65f * power); Color amb{a * 0.95f, a * 0.97f, a, 1.f};
        fb::setAmbMode(3); fb::setAmb(&amb); fb::setAmbInt(1.f);
        if (fb::getFog() && !pvp::Foggy()) fb::setFog(false);
    }
    Il2CppObject* l = il2::GcGet(lantern);
    if (!il2::Alive(l) && c.ntLantern) {
        std::vector<uint32_t> own; static const float warm[3] = {1.f, 0.88f, 0.70f};
        l = PointLight(eye, 9.f, 0.8f, warm, own);
        il2::GcFree(lantern); lantern = l ? il2::GcNew(l) : 0; if (!own.empty()) { il2::GcFree(lanternGo); lanternGo = own[0]; }
    }
    if (il2::Alive(l)) { fb::lightIntensity(l, c.ntLantern ? c.ntLanternK : 0.f); U::SetPos(U::TransformOf(l), To3(eye)); }
}

// ---------------------------------------------------------------- things
int Put(int shape, P3 at, float glow = 0, const float* col = nullptr) {       // the index of the thing, -1: not shown
    if (!usable || shape < 0 || shape >= house::SH_Count) return -1;
    Il2CppObject* mesh = il2::GcGet(shapes[shape]);
    if (!il2::Alive(mesh)) { il2::GcFree(shapes[shape]); mesh = NewMesh(house::ShapeMesh(shape)); shapes[shape] = mesh ? il2::GcNew(mesh) : 0; }
    if (mats.empty()) ReadMaterials();
    Il2CppObject* go = NewGo("ZenClient Thing", at, 0, nullptr);
    if (!go) return -1;
    things.push_back(il2::GcNew(go));
    if (!Show(go, mesh, ThingMaterial(shape))) LOG("house: thing %d cannot be seen", shape);
    if (glow > 0 && col && fb::kLight && lightRange) {       // the light belongs to the same body
        if (Il2CppObject* l = Add(go, fb::kLight)) {
            fb::lightType(l, 2); if (fb::lightShadows) fb::lightShadows(l, 0); if (fb::lightRenderMode) fb::lightRenderMode(l, 1);
            Color c{col[0], col[1], col[2], 1.f}; if (fb::lightColor) fb::lightColor(l, &c);
            lightRange(l, glow); fb::lightIntensity(l, 1.1f);
        }
    }
    return (int)things.size() - 1;
}
void Move(int i, P3 at, float yaw) {
    Il2CppObject* go = i >= 0 && i < (int)things.size() ? il2::GcGet(things[i]) : nullptr;
    if (!il2::Alive(go)) return;
    Il2CppObject* t = U::AnyTransform(go); U::SetPos(t, To3(at));
    Quat q{0, std::sin(yaw / 2), 0, std::cos(yaw / 2)}; fb::trSetRot(t, &q);
}
void Take(int i) {
    if (i < 0 || i >= (int)things.size()) return;
    Il2CppObject* go = il2::GcGet(things[i]);
    if (il2::Alive(go)) fb::destroy(go, 0.f);
    il2::GcFree(things[i]); things[i] = 0;
}
} // namespace hs
