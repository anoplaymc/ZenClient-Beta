// ZenClient - the ordinary game in a house of its own (the plan of it: homes.hpp).
// Included from features.cpp inside its anonymous namespace, after features_nights.inl. Unity main thread only.
//
// The level, its rules and its scripts are the game's own. When the first morning is over a house is built far away from the
// level (features_house.inl) and what the game needs is moved into it: the front door with its locks, the garage with the car,
// the hatch to the mother of the spiders, the things. Her cellar stays where it is: the shaft under the hatch leads there.
// The objects move by their own animations, in the space of their parents. So the parent is replaced by a copy of it that
// stands elsewhere, and everything below keeps its numbers.
namespace hm {
using world::P3;
struct Thing { uint32_t h = 0; P3 home; bool need = false, got = false; };
struct Drawn { uint32_t r = 0; P3 was, d; int shape = -1; P3 at; };      // a part of a mesh the engine has joined with others: looked at later
struct Node { std::string name, parent; uint32_t go = 0; };

homes::Home house_;
int stage = 0;                          // 0 not asked for yet, 1 being built, 2 the player is in it, 3 there is none
bool put = false, lair = false, landed = false, firstDay = true;
float watchT = 0, stillT = 0, hold = 0, chaseT = 0, wardT = 0, checkT = -1, keepT = 0, lastY = 0;
P3 back;                                // where the ladder stands in the cellar
int ladder = -1;
std::vector<Node> nodes;
std::vector<Thing> things;
std::vector<Drawn> drawn;
struct { bool ok = false, fog = false; int mode = 0; Color amb{}; float power = 1; } own;       // the light of the level
int found = 0, total = 0;

// ---- the engine
void (*setParent)(Il2CppObject*, Il2CppObject*, bool) = nullptr;
void (*lossy)(Il2CppObject*, V3*) = nullptr;
void (*setScale)(Il2CppObject*, V3*) = nullptr;
void (*batchRoot)(Il2CppObject*, Il2CppObject*) = nullptr;
bool (*batched)(Il2CppObject*) = nullptr;
void (*drawOn)(Il2CppObject*, bool) = nullptr;
bool (*drawnNow)(Il2CppObject*) = nullptr;
void (*occlusion)(Il2CppObject*, bool) = nullptr;
void (*sync)() = nullptr;
void (*velocity)(Il2CppObject*, V3*) = nullptr;
Il2CppObject* (*jointBody)(Il2CppObject*) = nullptr;
void (*getAnchor)(Il2CppObject*, V3*) = nullptr;
void (*setAnchor)(Il2CppObject*, V3*) = nullptr;
void (*autoAnchor)(Il2CppObject*, bool) = nullptr;
void *kBody = nullptr, *kJoint = nullptr, *kExitSc = nullptr;
const MethodInfo* mExitSc = nullptr;
bool usable = false;

void Init() {
    fb::R(setParent, "UnityEngine.Transform::SetParent(UnityEngine.Transform,System.Boolean)");
    fb::R(lossy, "UnityEngine.Transform::get_lossyScale_Injected(UnityEngine.Vector3&)");
    fb::R(setScale, "UnityEngine.Transform::set_localScale_Injected(UnityEngine.Vector3&)");
    fb::R(batchRoot, "UnityEngine.Renderer::set_staticBatchRootTransform(UnityEngine.Transform)");
    fb::R(batched, "UnityEngine.Renderer::get_isPartOfStaticBatch()");
    fb::R(drawOn, "UnityEngine.Renderer::set_enabled(System.Boolean)");
    fb::R(drawnNow, "UnityEngine.Renderer::get_enabled()");
    fb::R(occlusion, "UnityEngine.Camera::set_useOcclusionCulling(System.Boolean)");
    fb::R(sync, "UnityEngine.Physics::SyncTransforms()");
    fb::R(velocity, "UnityEngine.Rigidbody::set_velocity_Injected(UnityEngine.Vector3&)");
    fb::R(jointBody, "UnityEngine.Joint::get_connectedBody()");
    fb::R(getAnchor, "UnityEngine.Joint::get_connectedAnchor_Injected(UnityEngine.Vector3&)");
    fb::R(setAnchor, "UnityEngine.Joint::set_connectedAnchor_Injected(UnityEngine.Vector3&)");
    fb::R(autoAnchor, "UnityEngine.Joint::set_autoConfigureConnectedAnchor(System.Boolean)");
    const char* phys = "UnityEngine.PhysicsModule.dll";
    kBody = il2::Class(phys, "UnityEngine", "Rigidbody"); kJoint = il2::Class(phys, "UnityEngine", "Joint");
    kExitSc = il2::Class(GAME, "", "Exit_SC"); mExitSc = kExitSc ? il2::Method(kExitSc, "OnTriggerEnter", 1) : nullptr;
    usable = setParent && lossy && setScale && fb::trGetRot && fb::trSetRot;
    LOG("homes: usable=%d batch=%d%d draw=%d%d occlusion=%d sync=%d body=%d%d joint=%d%d%d%d%d exit=%d", usable, !!batchRoot, !!batched, !!drawOn, !!drawnNow, !!occlusion, !!sync, !!kBody, !!velocity, !!kJoint, !!jointBody, !!getAnchor, !!setAnchor, !!autoAnchor, !!mExitSc);
}
void Sync() { if (sync) sync(); }

// ---------------------------------------------------------------- the objects of the level
// Everything that may be needed, found once by its name and the name of its parent, switched off or not.
void Collect() {
    for (auto& n : nodes) il2::GcFree(n.go);
    nodes.clear();
    static const char* names[] = {"ExitDoor", "DoorLocks", "Clock", "DoorBell", "PlankFrontDoor", "DoorWireLock", "DoorLock", "PadlockCodeLockFrontDoor", "BatteryLockFrontDoor", "ExtremeSwitchLockFrontDoor",
        "LockActive", "LockDeActive", "LockMotor", "ColliderMotor", "SwitchExtremePanelDoor", "SwitchExtreme", "ScrewsExtraTraps", "ColliderCover", "MotorColliderDown", "FuseHolder", "Garage_EscapeTunnel", "Car", "Car_Tunnel",
        "InsideCar", "GrannyEndCarEscapePosition", "GrandpaEndCarEscapePosition", "SpiderCellarHatch", "Crossbow", "UniqueDarts", "PepperSpray", "SpiderMomKeyParent"};
    std::vector<uint32_t> roots;
    Il2CppArray* a = U::FindObjectsOfType(U::C.Transform);
    for (int i = 0; i < il2::ArrayLen(a); ++i) if (Il2CppObject* t = (Il2CppObject*)a->items[i]; il2::Alive(t) && !il2::Alive(U::Parent(t))) roots.push_back(il2::GcNew(U::GameObjectOf(t)));
    int all = 0;
    for (uint32_t h : roots) {
        Il2CppArray* l = U::ComponentsIn(il2::GcGet(h), U::C.Transform, true, true);
        for (int i = 0; i < il2::ArrayLen(l); ++i, ++all) {
            Il2CppObject* t = (Il2CppObject*)l->items[i]; if (!il2::Alive(t)) continue;
            const std::string n = U::Name(t);
            bool want = false; for (const char* w : names) want = want || n == w;
            for (int k = 0; k < homes::kItemCount && !want; ++k) want = n.rfind(homes::kItems[k].object, 0) == 0;
            if (!want) continue;
            Il2CppObject* p = U::Parent(t);
            nodes.push_back({n, il2::Alive(p) ? U::Name(p) : std::string(), il2::GcNew(U::GameObjectOf(t))});
        }
        il2::GcFree(h);
    }
    LOG("homes: %d objects in the level, %zu of interest", all, nodes.size());
}
std::vector<Il2CppObject*> Find(const char* name, const char* parent, bool begins = false) {      // used at once: the handles keep them alive
    std::vector<Il2CppObject*> v;
    for (auto& n : nodes) if ((begins ? n.name.rfind(name, 0) == 0 : n.name == name) && (!parent || n.parent == parent)) if (Il2CppObject* o = il2::GcGet(n.go); il2::Alive(o)) v.push_back(o);
    return v;
}
Il2CppObject* One(const char* name, const char* parent) { auto v = Find(name, parent); if (v.empty()) LOG("homes: no object %s", name); return v.empty() ? nullptr : v[0]; }
bool There(const char* name, const char* parent) { for (Il2CppObject* o : Find(name, parent)) if (U::ActiveInHierarchy(o)) return true; return false; }

// ---------------------------------------------------------------- moving
// d: how far. The object gets a copy of its parent that stands elsewhere. fallback: our own shape when the picture stays behind.
void Shift(Il2CppObject* go, P3 d, int fallback = -1, P3 at = {}) {
    if (!il2::Alive(go)) return;
    Il2CppObject *t = U::AnyTransform(go), *p = U::Parent(t); if (!t) return;
    if (kJoint && jointBody && getAnchor && setAnchor && autoAnchor) {      // hinges that hang on the world itself
        Il2CppArray* l = U::ComponentsIn(go, kJoint, true, true);
        for (int i = 0; i < il2::ArrayLen(l); ++i) if (Il2CppObject* j = (Il2CppObject*)l->items[i]; il2::Alive(j) && !il2::Alive(jointBody(j))) { V3 v{}; getAnchor(j, &v); autoAnchor(j, false); v = v + hs::To3(d); setAnchor(j, &v); }
    }
    // what is drawn as a part of a joined mesh stands where the mesh does
    std::vector<Drawn> mine;
    if (batched) {
        Il2CppArray* l = U::ComponentsIn(go, U::C.Renderer, true, true);
        for (int i = 0; i < il2::ArrayLen(l); ++i) if (Il2CppObject* r = (Il2CppObject*)l->items[i]; il2::Alive(r) && batched(r)) mine.push_back({il2::GcNew(r), wr::To(U::RendererBounds(r).center), d, fallback, at});
    }
    V3 pos{}, scale{1, 1, 1}; Quat rot{0, 0, 0, 1};
    if (il2::Alive(p)) { pos = U::Pos(p); lossy(p, &scale); fb::trGetRot(p, &rot); }
    Il2CppObject* node = hs::NewGo("ZenClient Node", hs::Sum(wr::To(pos), d), 0, nullptr); if (!node) return;
    Il2CppObject* base = U::AnyTransform(node);
    fb::trSetRot(base, &rot); setScale(base, &scale);
    if (il2::Alive(p) && !U::ActiveInHierarchy(U::GameObjectOf(p))) U::SetActive(node, false);
    setParent(t, base, false);
    if (!mine.empty()) {
        Il2CppObject* root = hs::NewGo("ZenClient Batch", d, 0, nullptr);
        for (auto& m : mine) {
            Il2CppObject* r = il2::GcGet(m.r);
            if (batchRoot && root && il2::Alive(r)) { batchRoot(r, U::AnyTransform(root)); if (drawOn && drawnNow && drawnNow(r)) { drawOn(r, false); drawOn(r, true); } }
            drawn.push_back(m);
        }
    }
}
// A moment later: is the picture where the object is? If not, it is hidden and a shape of our own takes its place.
void CheckDrawn() {
    int good = 0, bad = 0; bool shown[house::SH_Count] = {};
    for (auto& m : drawn) {
        Il2CppObject* r = il2::GcGet(m.r);
        if (il2::Alive(r)) {
            const P3 now = wr::To(U::RendererBounds(r).center), want = hs::Sum(m.was, m.d);
            if (world::Dist(now, want) < 1.5f) ++good;
            else {
                ++bad; LOG("homes: %s is drawn at %.1f %.1f %.1f instead of %.1f %.1f %.1f", U::Name(r).c_str(), now.x, now.y, now.z, want.x, want.y, want.z);
                if (drawOn) drawOn(r, false);
                if (m.shape >= 0 && !shown[m.shape]) { shown[m.shape] = true; hs::Put(m.shape, m.at); }
            }
        }
        il2::GcFree(m.r);
    }
    LOG("homes: joined meshes: %d moved, %d replaced", good, bad);
    drawn.clear();
}

// ---------------------------------------------------------------- the exits
P3 Sub(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
P3 World(const homes::Site& s) { return hs::Sum(s.d, hs::now.at); }
void MoveExits() {
    using namespace house;
    auto all = [](const char* name, const char* parent, P3 d) { for (Il2CppObject* o : Find(name, parent)) Shift(o, d); };
    if (house_.door.cell >= 0) {
        const P3 d = World(house_.door), e = World(house_.fuse);
        Shift(One("ExitDoor", nullptr), d, SH_DoorLeaf, hs::Sum({-0.5f, 13.3f, 14.02f}, d));
        for (const char* n : {"Clock", "DoorBell", "PlankFrontDoor", "DoorWireLock"}) all(n, "DoorLocks", d);
        all("DoorLock", "Granny_SomeOthers", d); all("PadlockCodeLockFrontDoor", nullptr, d); all("BatteryLockFrontDoor", nullptr, d);
        const char* ex = "ExtremeSwitchLockFrontDoor"; const bool on = There(ex, nullptr);
        all("LockActive", ex, d); all("LockDeActive", ex, d); all("ColliderMotor", "LockMotor", d);
        if (house_.panel.cell >= 0) {
            const P3 q = World(house_.panel);
            for (const char* n : {"SwitchExtremePanelDoor", "SwitchExtreme", "ScrewsExtraTraps"}) all(n, ex, q);
            all("ColliderCover", "LockMotor", q); all("MotorColliderDown", "LockMotor", q);
            if (on) hs::Put(SH_PanelBox, hs::Sum({25.5f, 15.2f, -2.3f}, q));
        }
        if (on) {       // one picture for the motor at the door and the box on the wall of another room: ours take its place
            hs::Put(SH_DoorMotor, hs::Sum({-1.6f, 18.f, 13.97f}, d));
            for (Il2CppObject* o : Find("LockMotor", ex)) { Il2CppArray* l = U::ComponentsIn(o, U::C.Renderer, false, true); for (int i = 0; i < il2::ArrayLen(l); ++i) if (drawOn) drawOn((Il2CppObject*)l->items[i], false); }
        }
        all("FuseHolder", nullptr, e); hs::Put(SH_FuseBox, hs::Sum({-0.5f, 11.5f, -8.45f}, e));
    }
    if (house_.garage.cell >= 0) {
        const P3 d = World(house_.garage);
        Shift(One("Garage_EscapeTunnel", "Garage"), d); Shift(One("Car", "Garage"), d); Shift(One("InsideCar", nullptr), d);
        Shift(One("Car_Tunnel", nullptr), d, SH_Tunnel, hs::Sum({11.6f, 1.6f, 0}, d));
        for (const char* n : {"GrannyEndCarEscapePosition", "GrandpaEndCarEscapePosition"}) if (Il2CppObject* o = One(n, nullptr)) { Il2CppObject* t = U::AnyTransform(o); U::SetPos(t, U::Pos(t) + hs::To3(d)); }
    }
    if (house_.hatch.cell >= 0) Shift(One("SpiderCellarHatch", nullptr), World(house_.hatch));
    Sync(); checkT = 0.4f;
}

// ---------------------------------------------------------------- the things
bool Bounds(Il2CppObject* go, U::Bounds& b) {
    Il2CppArray* l = U::ComponentsIn(go, U::C.Collider, true, true);
    for (int i = 0; i < il2::ArrayLen(l); ++i) if (Il2CppObject* c = (Il2CppObject*)l->items[i]; il2::Alive(c) && !U::ColliderIsTrigger(c) && U::ColliderEnabled(c)) { b = U::ColliderBounds(c); if (U::Len(b.extents) > 0.01f) return true; }
    l = U::ComponentsIn(go, U::C.Renderer, true, true);
    if (il2::ArrayLen(l) > 0) { b = U::RendererBounds((Il2CppObject*)l->items[0]); return U::Len(b.extents) > 0.01f; }
    return false;
}
void Lay(Il2CppObject* go, P3 at) {     // on this place: the lowest point of the thing touches it
    U::Bounds b{}; Il2CppObject* t = U::AnyTransform(go); const V3 p = U::Pos(t); V3 to = hs::To3(at); to.y += 0.05f;
    if (Bounds(go, b)) to = to + V3{p.x - b.center.x, p.y - (b.center.y - b.extents.y), p.z - b.center.z};
    U::SetPos(t, to);
    if (kBody && velocity) { Il2CppArray* l = U::ComponentsIn(go, kBody, false, true); V3 zero{0, 0, 0}; if (il2::ArrayLen(l) > 0) velocity((Il2CppObject*)l->items[0], &zero); }
}
Il2CppObject* Ready(Il2CppObject* go) {
    if (!il2::Alive(go)) return nullptr;
    if (!U::ActiveSelf(go)) U::SetActive(go, true);
    if (!U::ActiveInHierarchy(go)) setParent(U::AnyTransform(go), nullptr, true);        // lies in something that is switched off
    return go;
}
Il2CppObject* ItemObject(int k) {
    const homes::ItemDef& d = homes::kItems[k];
    if (k == homes::SpiderKey()) { Il2CppObject* o = One(d.parent, nullptr); if (o) setParent(U::AnyTransform(o), nullptr, true); return Ready(o); }
    auto v = Find(d.object, d.parent, true); if (v.empty()) { LOG("homes: no thing %s", d.object); return nullptr; }
    for (Il2CppObject* o : v) if (U::ActiveInHierarchy(o)) return o;
    return Ready(v[0]);
}
P3 Deep(int i) {                        // places in the cellar where the mother of the spiders walks
    static const P3 at[] = {{0.3f, 2.7f, -18.2f}, {17.1f, 2.7f, -8.9f}, {16.8f, 2.7f, -28.5f}, {16.8f, 2.7f, -18.1f}, {12.f, 2.7f, -27.f}, {-9.8f, 2.7f, -18.f}};
    P3 p = at[i % 6]; V3 h; if (U::FloorAt(hs::To3(p), 3.f, h)) p = wr::To(h);
    return p;
}
void PlaceItems(uint32_t seed) {
    const Config& c = g_cfg; const bool door = house_.door.cell >= 0, car = house_.garage.cell >= 0, hatch = house_.hatch.cell >= 0;
    const int el = U::PrefGetInt("EL", 0), version = U::PrefGetInt("CURVERSION", 0);
    std::vector<int> need = homes::Needs(door, car, hatch, hatch, el, version, pvp::Level());
    auto also = [&](const char* key) { for (int i = 0; i < homes::kItemCount; ++i) if (!strcmp(homes::kItems[i].key, key) && std::find(need.begin(), need.end(), i) == need.end()) { need.push_back(i); LOG("homes: %s added, its lock is on the door", key); } };
    if (door) { if (There("PadlockCodeLockFrontDoor", nullptr)) also("Code"); if (There("BatteryLockFrontDoor", nullptr)) also("Battery"); if (There("ExtremeSwitchLockFrontDoor", nullptr)) also("Screwdriver"); }
    std::vector<int> others; for (int i = 0; i < homes::kItemCount; ++i) if (i != homes::SpiderKey() && std::find(need.begin(), need.end(), i) == need.end()) others.push_back(i);
    house::Rng r(seed ^ 0x19u); auto mix = [&](std::vector<int>& v) { for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[r.Int((int)i)]); };
    mix(others); if ((int)others.size() > c.hmExtra) others.resize(c.hmExtra);
    struct Go { Il2CppObject* go; int item; bool need; }; std::vector<uint32_t> hold_; std::vector<Go> list;
    auto add = [&](Il2CppObject* o, int item, bool n) { if (o) { list.push_back({o, item, n}); hold_.push_back(il2::GcNew(o)); } };
    std::string text; for (int i : need) { add(ItemObject(i), i, true); text += std::string(" ") + homes::kItems[i].key; }
    for (int i : others) add(ItemObject(i), i, false);
    auto weapon = [&](Il2CppObject* o) {
        if (!Ready(o)) return;
        add(o, -1, false);
        Il2CppArray* l = U::ComponentsIn(o, U::C.Collider, true, true); for (int i = 0; i < il2::ArrayLen(l); ++i) U::SetColliderEnabled((Il2CppObject*)l->items[i], true);
    };
    if (c.hmBow) { weapon(One("Crossbow", "CrossbowUtility")); for (Il2CppObject* o : Find("UniqueDarts", "Syringe_Darts")) weapon(o); }
    if (c.hmSpray) weapon(One("PepperSpray", "Objects"));
    Sync();
    // ---- some of the needed ones lie in the cellar
    std::vector<int> deep; if (hatch) { for (int i = 0; i < (int)list.size(); ++i) if (list[i].need && list[i].item != homes::SpiderKey()) deep.push_back(i); mix(deep); if ((int)deep.size() > c.hmDeep) deep.resize(c.hmDeep); }
    std::vector<float> size; std::vector<int> which;
    for (int i = 0; i < (int)list.size(); ++i) {
        if (auto k = std::find(deep.begin(), deep.end(), i); k != deep.end()) { const P3 p = Deep((int)(k - deep.begin()) * 2 + r.Int(2)); Lay(list[i].go, p); things.push_back({il2::GcNew(list[i].go), p, true, false}); continue; }
        U::Bounds b{}; size.push_back(Bounds(list[i].go, b) ? std::max(b.extents.x, b.extents.z) : 0.3f); which.push_back(i);
    }
    const auto spots = homes::Spots(house_); const auto at = homes::Choose(spots, size, c.hmSpread, seed); int lost = 0;
    for (size_t k = 0; k < which.size(); ++k) {
        if (at[k] < 0) { ++lost; continue; }
        const P3 p = hs::Sum(spots[at[k]].p, hs::now.at); Lay(list[which[k]].go, p);
        things.push_back({il2::GcNew(list[which[k]].go), p, list[which[k]].need, false});
    }
    for (uint32_t h : hold_) il2::GcFree(h);
    Sync(); found = 0; total = 0; for (auto& t : things) total += t.need;
    LOG("homes: EL %d version %d difficulty %d, needed:%s; %zu things laid out in %zu places, %zu in the cellar, %d without a place", el, version, pvp::Level(), text.c_str(), things.size(), spots.size(), deep.size(), lost);
}
// Taken ones are counted; what fell out of the house comes back.
void WatchItems() {
    found = 0;
    for (auto& t : things) {
        Il2CppObject* o = il2::GcGet(t.h); if (!il2::Alive(o) || !U::ActiveSelf(o)) t.got = true;
        if (t.need) found += t.got;
        if (!il2::Alive(o) || !U::ActiveInHierarchy(o)) continue;
        const P3 p = wr::To(U::Pos(U::AnyTransform(o)));
        if (p.x > 400 && p.y < hs::now.at.y - 3) { LOG("homes: %s fell out of the house", U::Name(o).c_str()); Lay(o, t.home.x > 400 ? t.home : nt::where.start); Sync(); }
    }
}

// ---------------------------------------------------------------- the cellar of the mother
void LevelLight() {
    if (!own.ok || g_cfg.fullBright) return;
    fb::setAmbMode(own.mode); fb::setAmb(&own.amb); fb::setAmbInt(own.power); fb::setFog(own.fog);
}
void Calm() {                           // the game itself does this when one leaves her cellar
    Il2CppArray* a = mExitSc ? U::FindObjectsOfType(kExitSc) : nullptr;
    Il2CppObject* body = wr::Body(il2::GcGet(g_playerH));
    if (il2::ArrayLen(a) > 0 && body) { void* v[1] = {body}; bool ok = false; il2::Invoke(mExitSc, (Il2CppObject*)a->items[0], v, &ok); LOG("homes: the mother is calmed ok=%d", ok); }
}
void Down() {
    const P3 to = Sub(wr::me, World(house_.hatch));
    LOG("homes: down to the cellar at %.1f %.1f %.1f", to.x, to.y, to.z);
    lair = true; landed = false; stillT = hold = 0; nt::Stand(to); ++wr::floorRev;
    for (int i = 0; i < 2; ++i) nt::Calm(i);
    LevelLight();
}
void UpAgain() {
    LOG("homes: back to the house from %.1f %.1f %.1f", wr::me.x, wr::me.y, wr::me.z);
    Calm(); lair = false; hold = 0; hs::Take(ladder); ladder = -1;
    const P3 m = hs::now.plan.Mid(hs::now.plan.pit); nt::Stand(hs::Sum({m.x + 1.9f, 0, m.z}, hs::now.at)); ++wr::floorRev;
}
void InLair(float dt) {
    const P3 p = wr::me;
    if (p.x < -24 || p.x > 40 || p.z < -46 || p.z > 3 || p.y > 14 || p.y < -6) { if (!g_cfg.noclip && !g_cfg.fly) UpAgain(); return; }
    if (!landed) {
        stillT = std::fabs(p.y - lastY) < 0.02f && p.y < 9 ? stillT + dt : 0; lastY = p.y;
        if (stillT > 0.3f) {
            static const float glow[3] = {0.45f, 1.f, 0.6f};
            landed = true; back = p; V3 h; for (float a = 0; a < 6.2f; a += 0.785f) { const P3 q{p.x + 1.3f * std::cos(a), p.y, p.z + 1.3f * std::sin(a)}; if (U::FloorAt(hs::To3(q), 0.4f, h) && std::fabs(h.y - p.y) < 0.6f) { back = wr::To(h); break; } }
            ladder = hs::Put(house::SH_Ladder, back, 6.f, glow); LOG("homes: the ladder is at %.1f %.1f %.1f", back.x, back.y, back.z);
        }
        return;
    }
    const bool near_ = world::Dist(p, back) < 2.4f, key = near_ && !g_menuOpen && GameFocused() && Key(nt::KeyOf(BA_NightLeave, 'E'));
    hold = key ? hold + dt : 0; if (hold >= 0.8f) UpAgain();
}

// ---------------------------------------------------------------- flow
void Free() {
    for (auto& n : nodes) il2::GcFree(n.go);
    for (auto& t : things) il2::GcFree(t.h);
    for (auto& d : drawn) il2::GcFree(d.r);
    nodes.clear(); things.clear(); drawn.clear();
}
void Share() {
    std::lock_guard<std::mutex> lk(homes::g_home.m); homes::Shared& s = homes::g_home;
    s.on = pvp::On() && pvp::Home() && stage == 2; s.building = pvp::On() && pvp::Home() && stage < 2 && pvp::phase == pvp::PH_Run; s.lair = lair; s.hidden = g_modeInvis; s.found = found; s.total = total;
    s.hold = std::min(1.f, hold / 0.8f); s.hint = lair && landed && world::Dist(wr::me, back) < 2.4f ? "чтобы вернуться в дом" : "";
    for (int i = 0; i < 2; ++i) { Il2CppObject* ai = stage == 2 ? il2::GcGet(pvp::foes[i].aiH) : nullptr; s.foeOn[i] = il2::Alive(ai) && U::ActiveInHierarchy(U::GameObjectOf(ai)); if (s.foeOn[i]) s.foe[i] = nt::Of(i); }
}
void NewLevel() {
    Free(); stage = 0; put = lair = landed = false; firstDay = true; ladder = -1; hold = stillT = chaseT = wardT = 0; checkT = -1; found = total = 0; own.ok = false; house_ = homes::Home();
    { std::lock_guard<std::mutex> lk(homes::g_home.m); homes::g_home.marks.clear(); }
    Share();
}
void Quit() { NewLevel(); g_modeInvis = false; }

bool Order() {
    Config& c = g_cfg; std::string why; hs::Init();
    if (!usable || !hs::usable) { Toast("Свои дома не работают с этой версией игры: идёт обычный забег", TK_Error, TC_Game); return false; }
    if (c.hmFresh) { c.hmSeed = 1 + (int)(((uint32_t)GetTickCount64() * 2654435761u ^ ++nt::salt) % 999999u); ConfigMarkDirty(); }
    homes::Options o; o.map = c.hmMap; o.size = c.hmSize; o.look = c.hmLook; o.want = {c.hmDoor, c.hmCar, c.hmLair, true};
    if (!o.want.door && !o.want.car && !o.want.hatch) o.want.door = true;
    if (!homes::Compose(o, (uint32_t)c.hmSeed, house_, why)) { LOG("homes: %s", why.c_str()); Toast(why + ": идёт обычный забег", TK_Error, TC_Game); return false; }
    LOG("homes: map %d number %d, door %d panel %d wire %d garage %d hatch %d", c.hmMap, c.hmSeed, house_.door.cell, house_.panel.cell, house_.fuse.cell, house_.garage.cell, house_.hatch.cell);
    if (!hs::Begin(house_.plan)) { Toast("Дом не построился, причина записана в zen.log. Идёт обычный забег", TK_Error, TC_Game); return false; }
    return true;
}
void MoveIn(Il2CppObject* ec, Il2CppObject* days) {
    if (fb::ok) { own.ok = true; own.fog = fb::getFog(); own.mode = fb::getAmbMode(); fb::getAmb(&own.amb); own.power = fb::getAmbInt(); }
    nt::NewHouse(); nights::Places w = nights::PlacesOf(hs::now.plan, hs::now.build, hs::now.at), v = w; v.spots.clear(); v.dist.clear(); v.room.clear();
    for (size_t i = 0; i < w.spots.size(); ++i) {       // the enemies walk neither into the car nor over the hatch
        const int cell = hs::now.plan.CellAt({w.spots[i].x - hs::now.at.x, w.spots[i].y - hs::now.at.y + 0.2f, w.spots[i].z - hs::now.at.z});
        if (cell == hs::now.plan.pit || (cell >= 0 && hs::now.plan.c[cell].room == homes::kGarageRoom)) continue;
        v.spots.push_back(w.spots[i]); if (i < w.dist.size()) v.dist.push_back(w.dist[i]); if (i < w.room.size()) v.room.push_back(w.room[i]);
    }
    nt::where = v; if (ec) nt::MovePoints(ec);
    Collect(); MoveExits(); PlaceItems((uint32_t)g_cfg.hmSeed * 31u + (uint32_t)GetTickCount64());
    if (days && off_curDay >= 0 && g_cfg.hmDays >= 1 && g_cfg.hmDays <= 4) {      // how many days are left
        const int most = off_extraDay >= 0 && il2::At<bool>(days, off_extraDay) ? 6 : 5; il2::At<float>(days, off_curDay) = (float)(most + 1 - g_cfg.hmDays);
    }
    std::lock_guard<std::mutex> lk(homes::g_home.m); auto& m = homes::g_home.marks; m.clear(); const house::Plan& p = hs::now.plan;
    auto mark = [&](int kind, const homes::Site& s, float x, float y, float z) { if (s.cell >= 0) { const P3 q = p.Mid(s.cell); m.push_back({kind, s.cell, hs::Sum({q.x + x, y, q.z + z}, hs::now.at)}); } };
    mark(homes::MK_Door, house_.door, 0, 3.f, 2.7f); if (There("ExtremeSwitchLockFrontDoor", nullptr)) mark(homes::MK_Panel, house_.panel, 0, 3.4f, 2.6f);
    mark(homes::MK_Fuse, house_.fuse, 0, 3.f, -2.6f); mark(homes::MK_Hatch, house_.hatch, 0, 0.4f, 0);
    if (p.gate >= 0) { homes::Mark k; k.kind = homes::MK_Car; k.cell = p.gate - 1; const P3 q = p.Mid(k.cell); k.p = hs::Sum({q.x, 2.4f, q.z + 3.f}, hs::now.at); m.push_back(k); }
}
// In a wardrobe nobody sees the player who got in unseen.
void Wardrobes(float dt) {
    bool chased = false; for (int i = 0; i < 2; ++i) if (Il2CppObject* ai = il2::GcGet(pvp::foes[i].aiH); il2::Alive(ai) && U::ActiveInHierarchy(U::GameObjectOf(ai))) chased |= il2::At<bool>(ai, pvp::foes[i].chasing);
    chaseT = chased ? 1.5f : std::max(0.f, chaseT - dt);
    bool in = false; for (auto& h : nt::where.hides) in |= std::hypot(h.x - wr::me.x, h.z - wr::me.z) < house::kHideR && std::fabs(h.y - wr::me.y) < 1.5f;
    wardT = in ? wardT + dt : 0; g_modeInvis = in && chaseT <= 0 && wardT > 0.6f;
}
void Tick(Il2CppObject* st, Il2CppObject* ec, Il2CppObject* days, float dt, bool dead) {
    (void)st;
    if (stage == 0) { if (pvp::dayReady && !dead) stage = Order() ? 1 : 3; Share(); return; }
    if (stage == 1) {
        if (hs::Busy()) { if (hs::Step() < 0) { stage = 3; Toast("Дом не построился, причина записана в zen.log. Идёт обычный забег", TK_Error, TC_Game); } Share(); return; }
        if (!hs::next.on) { stage = 3; Share(); return; }
        if (dead || !pvp::dayReady || !wr::Control()) { Share(); return; }
        MoveIn(ec, days); stage = 2; put = false;
    }
    if (stage != 2) return;
    if (days && dead && off_curDay >= 0 && g_cfg.hmDays == 5) il2::At<float>(days, off_curDay) = 1.f;       // without an end
    if (dead) { put = false; g_modeInvis = false; if (lair) { lair = false; hs::Take(ladder); ladder = -1; } Share(); return; }
    const bool control = wr::Control();
    if (!put && pvp::dayReady && control) {
        put = true; nt::Stand(nt::where.start); for (int i = 0; i < 2; ++i) nt::Warp(i, nt::Far());
        if (firstDay) { firstDay = false; Toast(std::string(hs::now.plan.name.empty() ? "Дом" : hs::now.plan.name) + ": найдите вещи и выберитесь", TK_Info, TC_Game); }
        Share(); return;                // where the player stands is read in the next tick
    }
    if (checkT > 0 && (checkT -= dt) <= 0) CheckDrawn();
    if ((watchT -= dt) <= 0) {
        watchT = 1; WatchItems(); if (occlusion) if (Il2CppObject* cam = U::MainCamera()) occlusion(cam, false);
        for (int i = 0; i < 2; ++i) if (Il2CppObject* go = ec ? pvp::Ref(ec, pvp::foes[i].go) : nullptr; go && U::ActiveSelf(go) && !il2::At<bool>(ec, pvp::foes[i].killed) && !nt::Inside(nt::Of(i))) nt::Warp(i, nt::Far());
    }
    if (put && control && dt > 0) {
        if (lair) InLair(dt);
        else {
            const house::Plan& p = hs::now.plan; const P3 q = Sub(wr::me, hs::now.at); bool hole = false;
            if (p.pit >= 0 && q.y < -0.3f) { const P3 m = p.Mid(p.pit); hole = std::fabs(q.x - m.x) < house::kPitX + 0.3f && std::fabs(q.z - m.z) < house::kPitZ + 0.3f; }
            if (hole && q.y < -1.2f) Down(); else if (!hole) nt::Rescue(dt);
            nt::Look(); Wardrobes(dt);
        }
    }
    if (!lair) hs::Light(1.f, false, dt, {wr::me.x, wr::me.y + 3.2f, wr::me.z});
    if (lair) g_modeInvis = false;
    Share();
    std::lock_guard<std::mutex> lk(nights::g_nights.m); nights::View& v = nights::g_nights.v; v.on = false; v.me = wr::me; v.yaw = wr::yaw; nights::g_nights.seen = nt::seen; nights::g_nights.away = !lair;
}
} // namespace hm
