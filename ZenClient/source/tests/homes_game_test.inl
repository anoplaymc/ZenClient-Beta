// The real features_homes.inl against a small level (or the list of the nodes of the real one, see main of modes_test.cpp).
// Included from modes_test.cpp inside its anonymous namespace.

// One node a line, the depth is the number of spaces: "name (off) @x y z".
const char* const kScene =
    "Objects @0 0 0\n MainItemSelection (off) @1 1 1\n  MapItems @2 2 2\n   Main_Hammer / 2 @5 14 3\n   Main_PadlockKey / 1 @6 14 3\n   Main_CuttingPliers / 2 @7 14 3\n   Main_PadlockCode / 1 @8 14 3\n   Main_Battery / 1 @9 14 3\n   Main_MasterKey / 1 @5 14 4\n"
    "   Main_EnginePart / 1 @5 14 5\n   Main_Wrench / 1 @5 14 6\n   Main_CarBattery / 1 @5 14 7\n   Main_SparkPlug / 1 @5 14 8\n   Main_Gasoline / 1 @5 14 9\n   Main_CarKey / 2 @5 20 3\n   Main_WheelCrank / 3 @5 20 4\n   Main_WoodenStick / 1 @5 20 5\n   Main_ChainCutter / 2 @5 20 6\n"
    "   Main_RustyPadlockKey / 1 @5 20 7\n   Main_SafeKey / 3 @5 20 8\n   Main_WeaponKey / 3 @5 20 9\n   Main_WinchHandle / 3 @6 20 9\n   Main_Watermelon / 3 @7 20 9\n   Main_PlayHouseKey / 3 @8 20 9\n   Main_RedCogwheel(1) / 3 @9 20 9\n   Main_OrangeCogwheel(2) / 3 @9 20 8\n"
    "   Main_Book / 3 @9 20 7\n   Main_SpiderMeat / 3 @9 20 6\n   Main_SpecialKey / 3 @9 20 5\n   Main_RemoteControl / 3 @9 20 4\n   Main_BirdSeedBox / 3 @9 20 3\n Screwdriver @5.8 23.5 11.5\n CrossbowUtility @1 11 -5\n  Crossbow @-7.9 20 -25.1\n  Syringe_Darts @1 11 -5\n"
    "   UniqueDarts @-8 21 -25.5\n   UniqueDarts @-8 21 -25.2\n   UniqueDarts @-8 21 -24.9\n PepperSpray @4.3 15.8 3.3\nGranny's House @0 0 0\n SpiderCellarHatch @-17.3 13.3 -7.2\n Car_Tunnel @28.5 1.6 -0.1\n Granny_SomeOthers @-0.5 13.3 0.6\n  DoorLocks @-0.5 13.3 0.6\n"
    "   Clock @-2.8 19.3 13.4\n   DoorBell @-2.8 19.3 13.6\n   PlankFrontDoor @-0.6 15 13.8\n   DoorWireLock @-0.5 13.3 0.6\n   DoorBellOutside @-2.8 19 20\n  DoorLock @-0.5 13.3 0.6\n   DoorLock @1.4 17.3 13.9\n  FuseHolder @-0.5 13.3 0.6\n   Mesh_ObjectFuse @-0.5 11.3 -8.2\n"
    "  Garage @-0.5 13.3 0.6\n   Car @2.8 3.1 0\n    Wheel @4 2 1\n   Garage_EscapeTunnel @-0.5 13.3 0.6\n    BrickWallStart @11.4 4 0\n ExitDoor @-0.5 13.3 13.9\nDifficulty Objects @58 48 -6\n PadlockCodeLockFrontDoor @-0.5 13.3 0.6\n BatteryLockFrontDoor (off) @-0.5 13.3 0.5\n ExtremeSwitchLockFrontDoor @-0.5 13.3 0.6\n"
    "  LockActive @-1.6 18 13.8\n  LockDeActive (off) @-1.6 18.6 13.8\n  SwitchExtremePanelDoor @25.5 15.7 -2.8\n  LockMotor @-1.6 19.1 13.9\n   ColliderCover @25.1 15.7 -2.5\n   ColliderCover @26 15.7 -2.5\n   ColliderMotor @-1.6 18.7 13.8\n   MotorColliderDown @25.5 13.8 -2.6\n  SwitchExtreme @25.4 15.7 -2.4\n  ScrewsExtraTraps @25.1 16.1 -2.8\n"
    "Details @0 0 0\n InsideCar @3 3.8 -0.2\n  PlayerOutsideCarPos @3.3 2 2.7\nEntities @0 0 0\n GrannyEndCarEscapePosition @3.6 1.4 0\n GrandpaEndCarEscapePosition @3.6 1.5 -1.6\n SpiderMomKeyParent (off) @-37.4 16.6 9.3\n  SpiderKey @-37.4 16.6 9.3\n";
std::string g_sceneFile;
std::vector<Obj*> g_nodes;
void MakeScene() {
    for (Obj* o : g_nodes) o->alive = nullptr;
    g_nodes.clear(); g_sceneAll.clear();
    static std::string file; if (!g_sceneFile.empty() && file.empty()) CHECK(ReadFileU8(g_sceneFile, file));
    const std::string t = file.empty() ? kScene : file;
    std::vector<Obj*> up; size_t at = 0;
    while (at < t.size()) {
        size_t e = t.find('\n', at); if (e == std::string::npos) e = t.size();
        const std::string l = t.substr(at, e - at); at = e + 1;
        const size_t d = l.find_first_not_of(' '), q = l.find(" @"); if (d == std::string::npos || q == std::string::npos || q < d) continue;
        Obj* o = new Obj; o->scene = true; o->name = l.substr(d, q - d);
        if (const size_t f = o->name.find(" (off)"); f != std::string::npos) { o->name.erase(f); o->active = false; }
        sscanf(l.c_str() + q + 2, "%f %f %f", &o->pos.x, &o->pos.y, &o->pos.z);
        for (const char* j : {"ExitDoor", "DoorBell", "Car_Tunnel", "Mesh_ObjectFuse", "LockMotor"}) o->joined |= o->name == j;
        o->seen = o->pos;
        if (up.size() > d) up.resize(d);
        if (!up.empty()) { o->parent = up.back(); up.back()->kids.push_back(o); }
        while (up.size() <= d) up.push_back(o);
        g_nodes.push_back(o);
    }
    for (Obj* o : g_nodes) if (OnTree(o)) g_sceneAll.push_back(o);
}
Obj* Node(const char* n, const char* parent = nullptr) { for (Obj* o : g_nodes) if (o->name == n && (!parent || (o->parent && o->parent->name == parent))) return o; return nullptr; }
void ToMenu() { if (L) L->ps.alive = nullptr; L = nullptr; g_scene = 0; g_inMenu = true; g_inGame = false; static Obj menu; g_mainMenuH = il2::GcNew(Raw(&menu)); pz::selfH = 0; Step(0.1f); }
void EnterHome() {
    ToMenu(); pvp::Start(false, GM_House); Step(0.5f); L = NewLevel(); g_scene = 1; g_inMenu = false; g_inGame = true;
    if (!g_cfg.hmGranny) L->go[0].active = false;
    if (!g_cfg.hmGrandpa) L->go[1].active = false;
    for (int i = 0; i < 2; ++i) if (L->go[i].active) (i ? pvp::hk_AiStart<1> : pvp::hk_AiStart<0>)(Raw(&L->ai[i]), nullptr);
    F<float>(&L->days, "CurrentDay") = 1; Step(0.1f); pvp::DayStarted(Raw(&L->days)); Step(1.f);
}
bool Same(V3 a, V3 b, float e = 0.25f) { return U::Len(a - b) < e; }

void HomesInGame() {
    hm::Init(); CHECK(hm::usable);
    auto cell = [](world::P3 p) { return hs::now.plan.CellAt({p.x - hs::now.at.x, p.y - hs::now.at.y + 0.2f, p.z - hs::now.at.z}); };
    auto room = [&](Obj* o) { const world::P3 q{o->pos.x - hs::now.at.x, 1.f, o->pos.z - hs::now.at.z}; return hs::now.plan.CellAt(q); };
    int houses = 0; size_t laid = 0;
    for (int map = house::MP_Any; map <= house::MP_Maze; ++map) for (int k = 0; k < 6; ++k) {
        const int bad = g_failed; g_batchWorks = k % 2 == 0; MakeScene();
        Config& c = g_cfg; c = Config(); c.hmMap = map; c.hmSeed = 10 + k * 37; c.hmSize = k % 5; c.hmDiff = k; c.hmGrandpa = k % 3; c.hmGranny = k != 4; c.hmDays = k; c.hmDeep = k % 4; c.hmSpread = k % 3; c.hmBow = k & 1; c.hmSpray = (k & 2) != 0; c.hmDoor = k != 2; c.hmCar = k != 3; c.hmLair = k != 1; c.hmFresh = k == 5;
        Obj *car = Node("Car", "Garage"), *wheel = car->kids.empty() ? car : car->kids[0], *plank = Node("PlankFrontDoor"), *inside = Node("InsideCar"), *granny = Node("GrannyEndCarEscapePosition"), *hatch = Node("SpiderCellarHatch"), *panel = Node("SwitchExtremePanelDoor"), *exit = Node("ExitDoor");
        const V3 car0 = car->pos, wheel0 = wheel->pos, plank0 = plank->pos, inside0 = inside->pos, granny0 = granny->pos, hatch0 = hatch->pos;
        const bool lockOn = OnTree(Node("LockMotor")); const int exitCalls = g_calls["Exit_SC.OnTriggerEnter"];
        EnterHome(); ++houses;
        CHECK(pvp::On() && pvp::Home() && !pvp::Arcade());
        CHECK(Pref("Diff") == c.hmDiff && Pref("Granny") == (int)c.hmGranny && Pref("Grandpa") == c.hmGrandpa && Pref("Extras") == 0 && Pref("Dark") == 77 && Pref("Coins") == 77);
        const homes::Home& h = hm::house_;
        CHECK(hm::stage == 2 && hs::Away() && cell(wr::me) == hs::now.plan.start && homes::g_home.on && !homes::g_home.building && L->rat.active && !L->hand.active && !S().over);
        for (int i = 0; i < 2; ++i) if (L->go[i].active) CHECK(cell(wr::To(L->go[i].pos)) >= 0);
        CHECK(L->go[0].active == c.hmGranny && L->go[1].active == (c.hmGrandpa > 0)); if (c.hmGranny) CHECK(SpeedOf(0) == c.hmDiff);
        CHECK(F<float>(&L->days, "CurrentDay") == (k >= 1 && k <= 4 ? 6.f - k : 1.f));
        // ---- the exits
        if (c.hmDoor) {
            CHECK(room(plank) == h.door.cell && room(Node("LockActive")) == h.door.cell && room(exit) == h.door.cell && room(panel) == h.panel.cell && room(Node("SwitchExtreme")) == h.panel.cell && room(Node("Mesh_ObjectFuse")) == h.fuse.cell);
            CHECK(room(Node("ColliderMotor")) == h.door.cell && room(Node("MotorColliderDown")) == h.panel.cell); if (lockOn) CHECK(!Node("LockMotor")->drawn);
            CHECK(g_batchWorks ? exit->drawn && Same(exit->seen, exit->pos) : !exit->drawn);           // the picture is where the door is, or ours takes its place
        } else CHECK(Same(plank->pos, plank0));
        if (c.hmCar) {
            const int q = room(car); CHECK(q >= 0 && hs::now.plan.c[q].room == homes::kGarageRoom); const V3 d = car->pos - car0;
            CHECK(Same(wheel->pos - wheel0, d) && Same(inside->pos - inside0, d) && Same(granny->pos - granny0, d) && Same(Node("Car_Tunnel")->pos - V3{28.5f, 1.6f, -0.1f}, d));
        } else CHECK(Same(car->pos, car0));
        if (c.hmLair) CHECK(std::abs(hs::now.plan.X(room(hatch)) - hs::now.plan.X(h.hatch.cell)) == 0 && std::fabs(hatch->pos.y - hs::now.at.y) < 0.1f); else CHECK(Same(hatch->pos, hatch0));
        // ---- the things: all there, each on its place
        CHECK(hm::total >= (c.hmDoor ? 4 : 0) + (c.hmCar ? 6 : 0) + (c.hmLair ? 4 : 0) && hm::found == 0); int deep = 0, extra = 0; std::set<Obj*> once; std::vector<world::P3> at;
        for (auto& t : hm::things) {
            Obj* o = Of(il2::GcGet(t.h)); CHECK(once.insert(o).second && OnTree(o)); extra += !t.need; ++laid;
            if (t.home.x < 400) { ++deep; CHECK(t.need); continue; }
            const int q = cell(t.home); CHECK(q >= 0 && q != hs::now.plan.pit && hs::now.plan.Steps(hs::now.plan.start)[q] >= 0);
            const float lift = o->kids.empty() ? 0.f : 0.f; CHECK(std::fabs(o->pos.y + 0.15f + lift - t.home.y - 0.05f) < 0.02f && std::fabs(o->pos.x + 0.1f - t.home.x) < 0.02f);
            for (auto& b : at) CHECK(world::Dist(b, t.home) > 0.3f);
            at.push_back(t.home);
        }
        CHECK(deep == (c.hmLair ? c.hmDeep : 0) && extra == c.hmExtra + (c.hmBow ? 4 : 0) + (c.hmSpray ? 1 : 0));
        {   // one is taken, one falls out of the house
            Obj* a = Of(il2::GcGet(hm::things[0].h)); Obj* b = nullptr; for (size_t i = 1; i < hm::things.size() && !b; ++i) if (hm::things[i].home.x > 400) b = Of(il2::GcGet(hm::things[i].h));
            a->active = false; const V3 lay = b->pos; MoveTree(b, V3{0, -20, 0}); Step(1.2f); CHECK(hm::found == 1 && homes::g_home.found == 1 && homes::g_home.total == hm::total && Same(b->pos, lay));
        }
        // ---- out of the house, into the hatch, back
        wr::me = {hs::now.at.x - 50, 5, 0}; Step(1); CHECK(cell(wr::me) == hs::now.plan.start);
        if (c.hmLair) {
            auto fall = [&] {
                const world::P3 m = hs::now.plan.Mid(hs::now.plan.pit); wr::me = {hs::now.at.x + m.x + 0.2f, hs::now.at.y - 1.6f, hs::now.at.z + m.z}; Step(0.1f);
                CHECK(hm::lair && std::fabs(wr::me.x + 16.4f) < 0.05f && std::fabs(wr::me.z + 7.2f) < 0.05f && wr::me.y > 11 && wr::me.y < 12.5f && !nights::g_nights.away);
                wr::me.y = 1.7f; Step(0.6f); CHECK(hm::landed && homes::g_home.lair && !homes::g_home.hint.empty());
            };
            fall(); wr::me = {20, 2, -20}; Step(1); CHECK(hm::lair && homes::g_home.hint.empty());
            wr::me = hm::back; g_keys['E'] = true; Step(1); g_keys['E'] = false; CHECK(!hm::lair && cell(wr::me) == hs::now.plan.pit && g_calls["Exit_SC.OnTriggerEnter"] == exitCalls + 1); Step(1); CHECK(!hm::lair && cell(wr::me) == hs::now.plan.pit);
            fall(); wr::me = {80, 14, 0}; Step(0.1f); CHECK(!hm::lair && cell(wr::me) == hs::now.plan.pit); fall();
        }
        // ---- caught, another morning: the days go on by the rules of the game, only "without an end" stays at the first one
        F<float>(&L->days, "CurrentDay") = 3; Caught(); CHECK(!hm::lair && F<float>(&L->days, "CurrentDay") == (k == 5 ? 1.f : 3.f)); Step(4); CHECK(cell(wr::me) == hs::now.plan.start && !S().over && S().his == 0);
        if (!nt::where.hides.empty()) {
            wr::me = nt::where.hides[0]; Step(1); CHECK(g_modeInvis);
            if (c.hmGranny) { F<bool>(&L->ai[0], "IsChasing") = true; Step(0.2f); CHECK(!g_modeInvis); F<bool>(&L->ai[0], "IsChasing") = false; }
            wr::me = nt::where.start; Step(0.1f); CHECK(!g_modeInvis);
        }
        if (c.hmGranny) { Hit(0); CHECK(Dead(0) && S().mine == 0 && F<float>(&L->ec, "MaxTimerRecoverGranny") == 60); }       // a shot enemy comes back as the game has it
        pvp::Off("test"); CHECK(!hs::Away() && !g_modeInvis && !homes::g_home.on && hm::things.empty() && Pref("Diff") == 77);
        if (g_failed != bad) printf("  house: map %d variant %d number %d\n", map, k, c.hmSeed);
    }
    // ---- no house can be built: the usual game goes on
    MakeScene(); g_cfg = Config(); g_cfg.hmMap = house::MP_Own + 2; EnterHome(); CHECK(hm::stage == 3 && !hs::Away() && pvp::On() && !homes::g_home.building); pvp::Off("test");
    MakeScene(); g_cfg = Config(); U::g_noFloor = true; EnterHome(); U::g_noFloor = false; CHECK(hm::stage == 3 && !hs::Away() && Same(Node("PlankFrontDoor")->pos, V3{-0.6f, 15, 13.8f})); pvp::Off("test");
    g_cfg = Config(); printf("the ordinary game in %d houses, %zu things laid out, %zu nodes in the level\n", houses, laid, g_nodes.size());
}
