// Playing together without the game: the real features_net.inl in the imitation of the level (modes_test.cpp), the other
// player is a real net::Session on the other end of an imitated wire. Included from modes_test.cpp inside its namespace.
static long long g_qpc = 1000000000ll;
static double Clock() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (double)g_qpc / f.QuadPart; }
#define QueryPerformanceCounter(q) ((q)->QuadPart = g_qpc)
#include "../src/features_net.inl"
#undef QueryPerformanceCounter

namespace coop {
using world::P3;
net::Session peer(g_wireB);
std::vector<net::Note> heard;
void Tick(double sec) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    for (double t = 0; t < sec; t += 0.02) {
        g_qpc += f.QuadPart / 50; peer.Tick(Clock());
        for (auto& n : peer.TakeNotes()) heard.push_back(n);
        co::Tick();
        if (!pz::after.empty()) { auto a = pz::after; pz::after.clear(); for (auto& fn : a) fn(); }
    }
}
Obj* Add(const char* klass, P3 p, const char* name = "") { Obj* o = new Obj; o->name = name; o->pos = V3{p.x, p.y, p.z}; g_world[klass].push_back(o); return o; }
Il2CppString* Text(const char* s) { size_t n = strlen(s); auto* r = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2 + 2); r->length = (int)n; for (size_t i = 0; i < n; ++i) r->chars[i] = (unsigned char)s[i]; return r; }
Obj* Door(P3 p, const char* name) { Obj* d = Add("AnimatedStuff", p, (std::string(name) + "Closed").c_str()); F<Il2CppString*>(d, "OpenName") = Text((std::string(name) + "Open").c_str()); F<Il2CppString*>(d, "ClosedName") = Text((std::string(name) + "Closed").c_str()); return d; }
Obj* Item(P3 p, const char* name) { Obj* o = Add("Collider", p, name); o->layer = 11; return o; }
Obj *mom, *momAi, *cellar, *momMesh, *momEyes, *momClip;      // the spider mother
Obj *front, *twinA, *twinB, *puz, *lift, *sauna, *push, *key, *teddy, *battery1, *battery2, *prefabKey;
void House() {      // the same for every run
    g_world.clear();
    front = Door({5, 0, 5}, "Front"); twinA = Door({1, 0, 1}, "Drawer"); twinB = Door({2.5f, 0, 1}, "Drawer");
    puz = Add("HandlePuzzles", {0, 0, 0}); lift = Add("Elevator", {9, 0, 0}); sauna = Add("Sauna", {12, 0, 0}); push = Add("PushSecretDoorTrigger", {3, 3, 3});
    for (int i = 0; i < net::kFlagCount; ++i) if (net::kFlags[i].type == 'g') { Obj* o = new Obj; o->active = false; F<Obj*>(puz, net::kFlags[i].field) = o; }
    Add("CrowManage", {20, 0, 0}); Add("AtticSpider", {20, 5, 0}); Add("StealDoorHit", {21, 0, 0});
    key = Item({4, 1, 4}, "Master Key(Clone)"); teddy = Item({8, 1, 8}, "Teddy"); battery1 = Item({1, 1, 9}, "Battery"); battery2 = Item({9, 1, 9}, "Battery");
}
void Enter() {      // the level is loaded
    L = NewLevel(); g_world["EnemyController"] = {&L->ec}; House(); g_world["EnemyController"] = {&L->ec}; g_world["AI_Granny"] = {&L->ai[0]}; g_world["AI_Grandpa"] = {&L->ai[1]};
    for (int i = 0; i < 2; ++i) { Obj* an = new Obj; an->name = "Animation"; F<Obj*>(&L->ai[i], "Anim") = an; F<Obj*>(&L->ai[i], "EnemyVision") = new Obj; L->go[i].pos = V3{30.f + 5 * i, 0, 30}; Obj* sp = new Obj; sp->name = "Spot"; F<Obj*>(&L->ai[i], "PlayerSpot") = sp; F<Il2CppString*>(&L->ai[i], "NoiseObjectTag") = Text("Noise"); F<float>(F<Obj*>(&L->ai[i], "EnemyVision"), "MaxVisionConvinced") = 5; }
    mom = new Obj; mom->active = false; mom->pos = V3{40, 0, 40}; momAi = new Obj; momAi->name = "AI_MomSpider"; momAi->go = mom; mom->parts = {momAi}; F<Obj*>(&L->ec, "MomSpider") = mom; g_world["AI_MomSpider"] = {momAi};
    cellar = new Obj; momMesh = new Obj; momEyes = new Obj; momClip = new Obj; momClip->name = "Crawl"; for (const char* v : {"Mom1", "Mom2", "Mom3"}) F<Obj*>(cellar, v) = new Obj; F<Obj*>(cellar, "MomMesh") = momMesh;
    { Obj *an = new Obj, *ag = new Obj; an->name = "Animation"; ag->go = mom; F<Obj*>(momAi, "Anim") = an; F<Obj*>(momAi, "Agent") = ag; F<Obj*>(momAi, "Eyes") = momEyes; F<Obj*>(momAi, "SC") = cellar; F<Obj*>(momAi, "WalkAnim") = momClip; F<float>(momAi, "Walk_Anim") = 0.7f; F<float>(momAi, "Run_Anim") = 1.2f; }
    // the things that can be put down, the list of what can be held
    Obj *inv = new Obj, *box = new Obj, *spawn = new Obj; box->name = "ItemDrop"; spawn->name = "ItemSpawn"; spawn->go = box; box->parts = {spawn}; F<Obj*>(&L->pick, "Inventory") = inv; F<Obj*>(inv, "ItemsPrefab") = box;
    prefabKey = new Obj; prefabKey->name = "Master Key"; prefabKey->layer = 11; F<Obj*>(spawn, "carkey") = prefabKey;
    Obj *def = new Obj, *hand = new Obj; hand->active = false; F<Il2CppString*>(def, "itemName") = Text(kGameItems[9].key); F<Obj*>(def, "handObject") = hand; F<int>(def, "itemInt") = 7;
    auto* list = new uint64_t[8]{}; Arr* a = new Arr({def}); a->a = reinterpret_cast<Il2CppArray*>(a->b.data()); list[2] = (uint64_t)a->a; list[3] = 1; F<uint64_t*>(inv, "ItemDefs") = list;
    g_scene = 1; g_inMenu = false; g_inGame = true; static Obj pause; pz::selfH = il2::GcNew(Raw(&pause)); pz::leaving = false; wr::me = {0, 0, 0};
}
void Gone() { if (L) for (Obj* o : {&L->ps, &L->ai[0], &L->ai[1], &L->go[0], &L->go[1], mom, momAi}) o->alive = nullptr; }
void Menu() { static Obj mm; Gone(); L = nullptr; g_world.clear(); g_scene = 0; g_inMenu = true; g_inGame = false; pz::selfH = 0; g_mainMenuH = il2::GcNew(Raw(&mm)); }
bool Open(Obj* d, const char* n) { return d->name == std::string(n) + "Open"; }
net::Event* Heard(int kind, int idx = -1) { for (auto it = heard.rbegin(); it != heard.rend(); ++it) if (it->kind == net::NK_Event && it->e.kind == kind && (idx < 0 || it->e.idx == idx)) return &it->e; return nullptr; }
int FlagOf(const char* f) { for (int i = 0; i < net::kFlagCount; ++i) if (!strcmp(net::kFlags[i].field, f)) return i; return -1; }
int CallOf(const char* m) { for (int i = 0; i < net::kCallCount; ++i) if (!strcmp(net::kCalls[i].method, m)) return i; return -1; }
void Say(int kind, P3 p, float v = 1, int idx = 0, const char* name = "") { net::Event e; e.kind = kind; e.p = p; e.v = v; e.idx = idx; e.name = name; peer.Tell(e); }
void PeerAt(P3 p, uint8_t flags = 0, int held = 255) { net::Pose q; q.p = p; q.flags = flags; q.held = (uint8_t)held; peer.Move(q); }
// The methods of the game: they change the same fields.
void Method(const std::string& n, Obj* o) {
    if (n == "AnimatedStuff.OpenAction" || n == "AnimatedStuff.CloseAction") { o->name = il2::ToUtf8(F<Il2CppString*>(o, n.find("Open") != std::string::npos ? "OpenName" : "ClosedName")); return; }
    if (n == "AI_Granny.SensorPlayer" || n == "AI_Grandpa.SensorPlayer") { F<bool>(&L->ps, "IsJumpscared") = true; il2::At<bool>(Raw(o), pvp::foes[n[4] == 'G' && n[7] == 'n' && n[8] == 'n' ? 0 : 1].caught) = true; return; }
    if (n == "AI_MomSpider.MomCaughtPlayer") { F<bool>(&L->ps, "Killed") = F<bool>(o, "IsEating") = true; return; }
    if (n == "AI_Granny.StopChase") { F<bool>(o, "IsChasing") = false; F<bool>(o, "IsSearching") = true; return; }
    if (n == "AI_Granny.StopAI") { F<bool>(o, "IsChasing") = false; F<bool>(o, "CaughtPlayer") = true; return; }
    if (n == "AI_Granny.ResetAIDecision") { F<bool>(o, "CaughtPlayer") = false; return; }
    if (n == "AI_Granny.MurderNoiseObjs") { g_tagged = nullptr; return; }
    if (n == "AI_MomSpider.HitMom") { F<bool>(o, "IsHit") = true; return; }
    if (n == "Animation.CrossFade") { ((void (*)(Il2CppObject*, Il2CppString*, float, int))g_detour["UnityEngine.Animation::CrossFade(System.String,System.Single,UnityEngine.PlayMode)"])(Raw(o), (Il2CppString*)g_args[0], 0.3f, 0); return; }
    for (int i = 0; i < net::kFlagCount; ++i) {
        const auto& d = net::kFlags[i]; const std::string k = std::string(d.cls) + ".";
        if (d.on && d.off && !strcmp(d.on, d.off) && n == k + d.on) { F<bool>(o, d.field) ^= true; return; }
        if (d.on && n == k + d.on) { if (d.type == 'n') F<float>(o, d.field) += 1; else if (d.type == 'g') F<Obj*>(o, d.field)->active = true; else F<bool>(o, d.field) = true; return; }
        if (d.off && n == k + d.off) { F<bool>(o, d.field) = false; return; }
    }
}
void Hall() {
    g_cfg = Config(); g_cfg.netToasts = false; g_invoke = &Method; g_generic = true; fb::destroy = &fb::Destroy; items::Init(); CHECK(items::ready); il2::g_material = &U::g_mat; U::g_mat.name = "OldWood"; peer.name = "Peer"; peer.version = ZEN_VERSION; co::attached = true;
    Menu(); Tick(0.5); CHECK(!co::ses.InRoom() && Pref("GameSeed") == 77);

    // ================================================================ I am the host
    g_hostA = true; g_together = true; g_room = 5; g_events.push_back({steam::EV_Entered}); Tick(1);
    CHECK(co::able && co::ses.InRoom() && co::ses.IsHost() && co::ses.members.size() == 1 && peer.members.size() == 1);
    for (int i = 0; i < net::kFlagCount; ++i) CHECK(co::flags[i].good); for (int i = 0; i < net::kCallCount; ++i) CHECK(co::calls[i].good); CHECK(co::B.ok && co::F[0].good && co::F[1].good && co::F[2].good && co::D.k);
    CHECK(Pref("GameSeed") == 77);                                    // the menu shows the player's own settings
    { const int n = g_calls["MainMenu.OnClickPlay"]; co::Do(NT_Start, 0, ""); Tick(0.1); CHECK(g_calls["MainMenu.OnClickPlay"] == n + 1 && co::starting); }
    g_scene = 1; CHECK(Pref("RandomSeed") == 0 && Pref("GameSeed") == co::nextSeed && Pref("Diff") == 77); const int seed = co::nextSeed;
    // the random numbers of the scripts that lay the things out: the same for the same seed
    { auto start = [](UpdateFn* o) { static std::vector<int> v; v.clear(); *o = [](Il2CppObject*, const MethodInfo*) { for (int i = 0; i < 6; ++i) v.push_back(((int (*)(int, int))g_detour["UnityEngine.Random::RandomRangeInt(System.Int32,System.Int32)"])(0, 100)); }; Obj s; s.name = "OM"; ((UpdateFn)g_detour["ObjectsManager.Start/0"])(Raw(&s), nullptr); return v; };
      const auto a = start(&co::o_Layer[0]), b = start(&co::o_Layer[0]); CHECK(a == b && a.size() == 6 && *std::max_element(a.begin(), a.end()) < 100 && std::set<int>(a.begin(), a.end()).size() > 2); const int was = co::nextSeed; co::nextSeed = was + 1; CHECK(start(&co::o_Layer[0]) != a); co::nextSeed = was; }
    g_cfg.netDays = true; Enter(); Tick(0.2); CHECK((co::ses.run.rules & net::RB_Days) && (peer.run.rules & net::RB_Days)); g_cfg.netDays = false; co::ses.run.rules &= ~net::RB_Days; CHECK(co::ses.run.id && co::ses.run.seed == seed && co::ses.run.prefs.size() > 10 && peer.run.id == co::ses.run.id && peer.run.seed == seed && !co::based);
    CHECK(!Config().netDays);                         // off until it is asked for
    Tick(3); CHECK(co::based && co::ses.mine == co::ses.run.id && co::doors.size() == 3 && co::spots.size() > 55 && co::things.size() == 4 && co::prefabs.size() == 1); CHECK(co::nextSeed != seed);
    g_scene = 1; CHECK(Pref("GameSeed") == seed); pz::leaving = true; CHECK(Pref("GameSeed") == co::nextSeed); pz::leaving = false;
    peer.Ready(peer.run.id); PeerAt({3, 0, 3}); Tick(0.5); CHECK(co::ses.members.begin()->second.ready);

    // ---- days without an end: the game's own end of the run must never come
    { float& day = F<float>(F<Obj*>(&L->ps, "Days"), "CurrentDay"); const float was = day; int over = 0; auto caught = [&] { if (day == 5) ++over; else day += 1; const int n = (int)day; Tick(0.1); return n; };      // Days.StartNew
      day = 1; Tick(0.1); for (int i = 0; i < 4; ++i) caught(); CHECK(day == 5 && !over && !co::Endless()); caught(); CHECK(over == 1);                       // without the rule all is as in the game
      over = 0; day = 1; co::ses.run.rules |= net::RB_Days; Tick(0.1); CHECK(co::Endless() && co::dayNo == 1 && day == 1); caught(); CHECK(co::dayNo == 2 && day == 2); caught(); CHECK(co::dayNo == 3 && day == 3);
      for (int i = 0; i < 40; ++i) { CHECK(caught() <= 4 && day == 3); } CHECK(!over && co::dayNo == 43 && co::chat.back().text.find("День 43") == 0);
      { const int r = co::ses.mine; co::ses.mine = 0; Tick(0.1); CHECK(!co::Endless()); day = 4; Tick(0.1); CHECK(day == 4); co::ses.mine = r; }                      // not a shared house: nothing is touched
      co::ses.run.rules &= ~net::RB_Days; Tick(0.1); CHECK(co::dayNo == 0); day = was; }
    // ---- doors, there and back; two alike stand near each other
    front->name = "FrontOpen"; Tick(0.5); { auto* e = Heard(net::WE_Door); CHECK(e && e->name == "FrontOpen" && e->v == 1); }
    Say(net::WE_Door, {2.5f, 0, 1}, 1, 0, "DrawerOpen"); Tick(0.5); CHECK(Open(twinB, "Drawer") && !Open(twinA, "Drawer"));
    Say(net::WE_Door, {5, 0, 5}, 0, 0, "FrontOpen"); Tick(0.5); CHECK(!Open(front, "Front")); heard.clear(); Tick(1); CHECK(!Heard(net::WE_Door));                       // what came is not told back
    Say(net::WE_Door, {50, 0, 5}, 1, 0, "FrontOpen"); Tick(0.3); CHECK(!Open(front, "Front"));
    // ---- every lock and every puzzle, both ways
    for (int i = 0; i < net::kFlagCount; ++i) {
        const auto& d = net::kFlags[i]; Obj* o = g_world[d.cls][0]; const P3 at{o->pos.x, o->pos.y, o->pos.z}; heard.clear();
        auto read = [&]() -> float { return d.type == 'b' ? F<bool>(o, d.field) : d.type == 'g' ? F<Obj*>(o, d.field)->active : F<float>(o, d.field); };
        const float was = read();
        if (d.type == 'b') F<bool>(o, d.field) = true; else if (d.type == 'g') F<Obj*>(o, d.field)->active = true; else { if (d.gate) F<bool>(o, d.gate) = true; F<float>(o, d.field) = 1.5f; }
        Tick(0.4); auto* e = Heard(net::WE_Flag, i); CHECK(e && was == 0 && e->v == (d.type == 'b' || d.type == 'g' ? 1.f : 1.5f)); if (d.gate) F<bool>(o, d.gate) = false;
        if (!e) printf("  not told: %s.%s\n", d.cls, d.field);
        // the friend does it: from the beginning again
        if (d.type == 'b') F<bool>(o, d.field) = false; else if (d.type == 'g') F<Obj*>(o, d.field)->active = false; else F<float>(o, d.field) = 0;
        for (auto& s : co::spots) if (s.def == i) s.last = read(), s.quiet = 0;
        heard.clear(); Say(net::WE_Flag, at, d.type == 'n' ? 3.f : 1.f, i); Tick(0.3); CHECK(read() == (d.type == 'n' ? 3.f : 1.f) && !Heard(net::WE_Flag, i));
        if (read() == 0) printf("  not done: %s.%s\n", d.cls, d.field);
        if (d.off) { Say(net::WE_Flag, at, 0, i); Tick(0.3); CHECK(read() == 0); }
    }
    // ---- things that only happen
    { const int i = CallOf("ClickButton"), n = g_calls["PushSecretDoorTrigger.ClickButton"]; heard.clear(); ((UpdateFn)g_detour["PushSecretDoorTrigger.ClickButton/0"])(Raw(push), nullptr); Tick(0.2); CHECK(Heard(net::WE_Call, i)); Say(net::WE_Call, {3, 3, 3}, 1, i); Tick(0.3); CHECK(g_calls["PushSecretDoorTrigger.ClickButton"] == n + 1); }
    { const int n = g_calls["EnemyController.GrannyDeathS"]; heard.clear(); pvp::hk_DeathS<0>(Raw(&L->ec), nullptr); Tick(0.2); CHECK(Heard(net::WE_Call, 0)); F<bool>(&L->ec, "GrannyKilled") = false; L->go[0].active = true; Say(net::WE_Call, {0, 0, 0}, 1, 0); Tick(0.3); CHECK(g_calls["EnemyController.GrannyDeathS"] == n + 1);
      F<bool>(&L->ec, "GrannyKilled") = true; Say(net::WE_Call, {0, 0, 0}, 1, 0); Tick(0.3); CHECK(g_calls["EnemyController.GrannyDeathS"] == n + 1); F<bool>(&L->ec, "GrannyKilled") = false; }      // dead already
    // ---- things: taken, taken by the friend, put down
    heard.clear(); fb::Destroy(Raw(key), 0); Tick(0.3); { auto* e = Heard(net::WE_ItemGone); CHECK(e && net::PlainName(e->name) == "Master Key" && e->p.x == 4); }
    Say(net::WE_ItemGone, {9, 1, 9}, 0, 0, "Battery"); Tick(0.3); CHECK(!battery2->alive && battery1->alive && !Heard(net::WE_Door)); { auto* e = Heard(net::WE_ItemGone); CHECK(e && e->name != "Battery"); }
    Say(net::WE_ItemGone, {9, 1, 9}, 0, 0, "Hammer"); Tick(6); CHECK(co::missed == 1 && co::late.empty());
    { const size_t n = g_made_things.size(); Say(net::WE_ItemDrop, {3, 0.2f, 3}, 0, 0, "Master Key"); Tick(0.3); CHECK(g_made_things.size() == n + 1 && g_made_things.back()->name == "Master Key(Clone)" && g_made_things.back()->pos.x == 3); heard.clear(); Tick(2); CHECK(!Heard(net::WE_ItemDrop) && !Heard(net::WE_ItemGone)); }
    L->hand.active = true; Tick(0.5); CHECK(co::heldNow >= 0); L->hand.active = false; Item({0.5f, 0.1f, 0.5f}, "Double Shotgun(Clone)"); heard.clear(); Tick(1); { auto* e = Heard(net::WE_ItemDrop); CHECK(e && e->name == "Double Shotgun"); }
    // ---- a death: the new morning shuts the doors, in the shared house they stay as they were
    Say(net::WE_Door, {5, 0, 5}, 1, 0, "FrontOpen"); Tick(0.5); CHECK(Open(front, "Front")); heard.clear(); F<bool>(&L->ps, "Killed") = true; Tick(0.5); front->name = "FrontClosed"; Tick(0.5); F<bool>(&L->ps, "Killed") = false; Tick(4); CHECK(Open(front, "Front") && !Heard(net::WE_Door));
    // ---- the enemies: told to the others; seen friends are followed, the speed goes back
    { Obj *ai = &L->ai[0], *own = F<Obj*>(ai, "PlayerSpot"), *ey = F<Obj*>(ai, "EnemyVision"); auto on = [&](const char* n) -> bool& { return F<bool>(ai, n); }; auto stops = [] { return g_calls["AI_Granny.StopChase"]; };
      auto to = [&] { return F<Obj*>(ai, "PlayerSpot")->pos; }; auto run = [&](P3 p, uint8_t flags, double sec) { for (double t = 0; t < sec; t += 0.1) { PeerAt(p, flags); Tick(0.1); } }; const net::Id me = 1, he = 2;
      ((void (*)(Il2CppObject*, Il2CppString*, float, int))g_detour["UnityEngine.Animation::CrossFade(System.String,System.Single,UnityEngine.PlayMode)"])(Raw(F<Obj*>(ai, "Anim")), Text("GrannyWalk"), 0.2f, 0); L->go[0].pos = V3{7, 0, 7}; Tick(0.5);
      CHECK(peer.foes[0].on && std::fabs(peer.foes[0].p.x - 7) < 0.1f && peer.foes[0].anim == "GrannyWalk" && !peer.foes[0].chase);
      run({3, 0, 3}, net::PF_SeenG, 3); CHECK(co::pup[0].hunting && on("IsChasing") && F<Obj*>(ai, "PlayerSpot") != own && std::fabs(to().x - 3) < 0.01f && peer.foes[0].chase && peer.foes[0].target == he && !co::pup[1].hunting);
      // out of sight, not hidden: he keeps on as long as the game would, to where they are now
      run({4, 0, 3}, 0, 3); CHECK(co::pup[0].hunting && std::fabs(to().x - 4) < 0.01f);
      // hidden: to where they went out of sight, then he gives up
      { const int n = stops(); run({9, 0, 9}, net::PF_Hidden, 1); CHECK(co::pup[0].hunting && std::fabs(to().x - 4) < 0.01f); run({9, 0, 9}, net::PF_Hidden, 2.5); CHECK(!co::pup[0].hunting && F<Obj*>(ai, "PlayerSpot") == own && stops() == n + 1 && !on("IsChasing") && on("IsSearching") && !peer.foes[0].chase); }
      // I am chased (9.9 away): a friend who is nearer and in sight takes over, one who is farther does not
      on("IsChasing") = true; F<bool>(ey, "Seeing") = true; run({20, 0, 20}, net::PF_SeenG, 1); CHECK(!co::pup[0].hunting && peer.foes[0].target == me && peer.foes[0].chase);
      run({20, 0, 20}, 0, 0.5); run({3, 0, 3}, 0, 1); CHECK(peer.foes[0].target == me); run({3, 0, 3}, net::PF_SeenG, 0.5); CHECK(co::pup[0].hunting && peer.foes[0].target == he);                     // near is not enough, he has to be seen
      // and back: I am nearer and seen
      run({22, 0, 22}, net::PF_SeenG, 0.5); CHECK(!co::pup[0].hunting && peer.foes[0].target == me && on("IsChasing") && F<Obj*>(ai, "PlayerSpot") == own);
      // the one he chases is kept if the other one is not in sight
      F<bool>(ey, "Seeing") = false; on("IsChasing") = false; run({22, 0, 22}, 0, 1); CHECK(!peer.foes[0].chase); run({22, 0, 22}, net::PF_SeenG, 0.5); CHECK(peer.foes[0].target == he); run({22, 0, 22}, 0, 1); CHECK(peer.foes[0].target == he && co::pup[0].hunting);
      // nobody is preferred: the same distance changes nothing
      F<bool>(ey, "Seeing") = true; run({14, 0, 14}, net::PF_SeenG, 0.5); CHECK(peer.foes[0].target == he); F<bool>(ey, "Seeing") = false;
      // ---- the friend is caught: he stays there with them for everybody, does not see me, then goes on
      { const int halt = g_calls["AI_Granny.StopAI"], again = g_calls["AI_Granny.ResetAIDecision"]; net::Event e; e.kind = net::WE_Caught; e.idx = 0; e.p = {13, 0, 14}; e.v = 1; e.name = "Smack"; peer.Tell(e); F<bool>(ey, "Seeing") = true; run({14, 0, 14}, net::PF_Dead, 2);
        CHECK(g_calls["AI_Granny.StopAI"] == halt + 1 && F<Obj*>(ai, "PlayerSpot") == own && std::fabs(L->go[0].pos.x - 13) < 0.01f && peer.foes[0].busy && !peer.foes[0].chase && peer.foes[0].anim == "Smack" && std::fabs(peer.foes[0].p.x - 13) < 0.01f && !on("IsChasing") && !co::chat.empty() && co::chat.back().text.find("Гренни поймала игрока Peer") == 0);
        { const auto& b = co::bodies.begin()->second; CHECK(b.shown && Of(il2::GcGet(b.go[co::BP_Head]))->pos.y < 1); }                                     // lies on the floor
        F<bool>(ey, "Seeing") = false; run({14, 0, 14}, net::PF_Dead, 3); CHECK(g_calls["AI_Granny.ResetAIDecision"] == again + 1 && !on("CaughtPlayer") && !peer.foes[0].busy && !co::pup[0].hunting); PeerAt({3, 0, 3}); Tick(1); }
      // ---- a noise in the house of the guest
      { on("IsSearching") = false; const int n = g_calls["GameObject.set_tag"]; Say(net::WE_Noise, {5, 0, 6}, 0, 0); Tick(0.2); CHECK(g_calls["GameObject.set_tag"] == n + 1); on("IsChasing") = true; Say(net::WE_Noise, {5, 0, 6}, 0, 0); Tick(0.2); CHECK(g_calls["GameObject.set_tag"] == n + 1); on("IsChasing") = false; }
      F<bool>(&L->ec, "GrannyKilled") = true; Tick(0.4); CHECK(!peer.foes[0].on); F<bool>(&L->ec, "GrannyKilled") = false; }
    // ---- the spider mother: asleep; a guest wakes her; she runs to a friend she sees and forgets one who hides; a hit is told
    { auto f = [&](const char* n) -> bool& { return F<bool>(momAi, n); }; Tick(0.3); CHECK(!peer.foes[2].on && !mom->active); heard.clear(); Say(net::WE_Wake, {}); Tick(0.3); CHECK(mom->active && !momMesh->active && g_calls["AudioSource.set_mute"] == 3 && peer.foes[2].on && std::fabs(peer.foes[2].p.x - 40) < 0.1f);
      Say(net::WE_Wake, {}); Tick(0.2); CHECK(g_calls["AudioSource.set_mute"] == 3); f("IsIdle") = true;
      for (int i = 0; i < 5; ++i) { PeerAt({3, 0, 3}, net::PF_SeenM); Tick(0.1); } CHECK(co::pup[2].hunting && f("RunningToPoint") && !f("IsIdle") && std::fabs(F<V3>(momAi, "CurrentTarget").x - 3) < 0.01f && peer.foes[2].chase && peer.foes[2].target && !co::pup[0].hunting);
      f("IsHit") = true; Tick(0.1); CHECK(!co::pup[2].hunting); f("IsHit") = false; for (int i = 0; i < 50; ++i) { PeerAt({3, 0, 3}); Tick(0.1); } f("IsChasing") = true; Tick(0.2); CHECK(!co::pup[2].hunting && peer.foes[2].chase && peer.foes[2].target == 1);
      for (int i = 0; i < 5; ++i) { PeerAt({38, 0, 38}, net::PF_SeenM); Tick(0.1); } CHECK(co::pup[2].hunting && peer.foes[2].target == 2 && !f("IsChasing") && !momEyes->enabled);                      // nearer than me
      for (int i = 0; i < 50; ++i) { PeerAt({3, 0, 3}, net::PF_SeenM | net::PF_Hidden); Tick(0.1); } CHECK(!co::pup[2].hunting && !peer.foes[2].chase && momEyes->enabled);
      ((void (*)(Il2CppObject*, Il2CppString*, float, int))g_detour["UnityEngine.Animation::CrossFade(System.String,System.Single,UnityEngine.PlayMode)"])(Raw(F<Obj*>(momAi, "Anim")), Text("Crawl"), 0.2f, 0); Tick(0.2); CHECK(peer.foes[2].anim == "Crawl" && peer.foes[0].anim == "Smack");
      const int h = CallOf("HitMom"), n = g_calls["AI_MomSpider.HitMom"]; Say(net::WE_Call, {0, 0, 0}, 1, h); Tick(0.2); CHECK(g_calls["AI_MomSpider.HitMom"] == n + 1 && f("IsHit")); Say(net::WE_Call, {0, 0, 0}, 1, h); Tick(0.2); CHECK(g_calls["AI_MomSpider.HitMom"] == n + 1); f("IsHit") = false; }
    // ---- the figure
    PeerAt({3, 0, 3}); Tick(0.5); { auto& s = net::g_net; CHECK(s.figures.size() == 1 && s.figures[0].solid && s.figures[0].name == "Peer" && co::bodies.size() == 1); const auto& b = co::bodies.begin()->second; CHECK(std::fabs(Of(il2::GcGet(b.go[co::BP_Head]))->pos.x - 3) < 0.05f && !b.go[co::BP_Hat]); }
    // as high as the people of the game: the eyes of a friend are where mine are; crouching does not make everybody small; the slider
    { auto head = [] { return Of(il2::GcGet(co::bodies.begin()->second.go[co::BP_Head]))->pos.y; }; co::sizedOnce = false; co::upright = 0; g_cam.pos = V3{0, 3.6f, 0}; Tick(6); PeerAt({3, 0, 3}); Tick(0.3); { const uint32_t h = co::bodies.begin()->second.go[0]; for (int i = 0; i < 70; ++i) { g_cam.pos = V3{0, i < 35 ? 3.7f : 3.6f, 0}; PeerAt({3, 0, 3}); Tick(0.1); } CHECK(co::bodies.begin()->second.go[0] == h); }      // a small change is no reason for a new figure
       CHECK(std::fabs(co::tall - 3.6f) < 0.05f && std::fabs(head() + 0.14f * co::Size() - 3.6f) < 0.15f && std::fabs(net::g_net.figures[0].k - co::Size()) < 0.01f);
      PeerAt({3, 0, 3}); Tick(0.3); const float one = head(); F<bool>(&L->ps, "HidingUnderThings") = true; g_cam.pos = V3{0, 1.5f, 0}; Tick(2); CHECK(std::fabs(co::tall - 3.6f) < 0.05f); F<bool>(&L->ps, "HidingUnderThings") = false; g_cam.pos = V3{0, 60, 0}; Tick(3); CHECK(std::fabs(co::tall - 3.6f) < 0.05f); g_cam.pos = V3{0, 3.6f, 0};
      g_cfg.netTall = 0.7f; g_cfg.netWide = 1.5f; PeerAt({3, 0, 3}); Tick(0.6); CHECK(std::fabs(head() / one - 0.7f) < 0.03f && co::bodies.begin()->second.wide == 1.5f && co::bodies.size() == 1); g_cfg.netTall = g_cfg.netWide = 1; PeerAt({3, 0, 3}); Tick(0.6); CHECK(std::fabs(head() / one - 1) < 0.03f); }
    peer.look.shape = 2; peer.Hello(); Tick(1.5); CHECK(co::bodies.begin()->second.go[co::BP_Hat]); g_cfg.netFigure = 1; Tick(0.2); CHECK(!co::bodies.begin()->second.shown && !net::g_net.figures[0].solid); g_cfg.netFigure = 0; Tick(0.2); CHECK(co::bodies.begin()->second.shown);
    // ---- chat, marks, the escape
    peer.Chat("привет"); peer.Ping({1, 1, 1}); Tick(0.3); CHECK(!co::chat.empty() && co::chat.back().text == "привет" && co::chat.back().name == "Peer" && co::pings.size() == 1); heard.clear(); co::Do(NT_Chat, 0, "  сюда \n"); co::Do(NT_Ping, 0, ""); Tick(0.3);
    { bool c = false, p = false; for (auto& n : heard) c |= n.kind == net::NK_Chat && n.text == "сюда", p |= n.kind == net::NK_Ping; CHECK(c && p); }
    heard.clear(); co::Escaped(1); Tick(0.2); CHECK(Heard(net::WE_Escape, 1)); g_world["Escapes"] = {new Obj}; { const int n = g_calls["Escapes.EscapeDoor"]; Say(net::WE_Escape, {}, 1, 0); Tick(0.3); CHECK(g_calls["Escapes.EscapeDoor"] == n + 1); }
    // ---- they leave with a key in the hands: it stays
    PeerAt({6, 0, 6}, 0, 9); Tick(0.3); { const size_t n = g_made_things.size(); g_together = false; Tick(0.5); CHECK(co::ses.members.empty() && co::bodies.empty() && g_made_things.size() == n + 1 && std::fabs(g_made_things.back()->pos.x - 6) < 0.5f); if (g_made_things.size() > n) CHECK(F<float>(g_made_things.back()->parts[0], "CountItem") == 7); }
    // ---- a mode of its own ends the shared run
    { const uint32_t id = co::ses.run.id; CHECK(id); pvp::phase = pvp::PH_Run; Tick(0.2); CHECK(!co::ses.run.id && !co::Playing()); pvp::phase = pvp::PH_Off; }
    Menu(); Tick(0.3); co::Do(NT_Leave, 0, ""); Tick(0.2); CHECK(!co::ses.InRoom() && !co::levelH && co::doors.empty()); peer.Close();

    // ================================================================ I am the guest
    g_hostA = false; g_together = true; g_room = 6; g_events.push_back({steam::EV_Entered}); Tick(1); CHECK(co::ses.InRoom() && !co::ses.IsHost() && peer.IsHost());
    co::Do(NT_Start, 0, ""); Tick(0.2); CHECK(!co::starting && !co::pending);                                                                                   // nobody plays yet
    { net::Run r; r.id = 900; r.seed = 4321; r.prefs = {{"Diff", 2}, {"Granny", 1}, {"Extras", 0}}; const int n = g_calls["MainMenu.OnClickPlay"]; peer.Begin(r); peer.Ready(900); Tick(0.5); CHECK(g_calls["MainMenu.OnClickPlay"] == n + 1 && co::starting); }
    CHECK(Pref("Diff") == 2 && Pref("Extras") == 0 && Pref("GameSeed") == 4321 && Pref("RandomSeed") == 0 && Pref("Coins") == 77);
    { net::Event e; e.kind = net::WE_Door; e.v = 1; e.p = {5, 0, 5}; e.name = "FrontOpen"; peer.Tell(e); }                                                               // before my house is there
    Enter(); Tick(2); CHECK(co::based && co::Playing() && Open(front, "Front") && peer.members.begin()->second.ready);
    // ---- the enemies follow the host; they catch by themselves; hidden players are left alone
    auto foes = [&](P3 p, bool on, double sec) { for (double t = 0; t < sec; t += 0.1) { net::FoeState f[net::kFoes]; f[0].on = on; f[0].p = p; f[0].anim = "GrannyRun"; peer.Foes(f); Tick(0.1); } };
    { Obj *ai = &L->ai[0], *ag = F<Obj*>(ai, "Agent"); foes({15, 0, 15}, true, 1); CHECK(!ai->enabled && !ag->enabled && std::fabs(L->go[0].pos.x - 15) < 0.1f && g_calls["Animation.CrossFade"] > 0 && !L->go[1].active);
      foes({15, 0, 15}, false, 1.5); CHECK(!L->go[0].active); foes({15, 0, 15}, true, 0.5); CHECK(L->go[0].active);
      F<bool>(F<Obj*>(ai, "EnemyVision"), "Seeing") = true; foes({12, 0, 12}, true, 0.3); CHECK(peer.members.begin()->second.pose.flags & net::PF_SeenG); F<bool>(F<Obj*>(ai, "EnemyVision"), "Seeing") = false;
      const int n = g_calls["AI_Granny.SensorPlayer"]; F<bool>(&L->ps, "HidingUnderThings") = true; foes({1.05f, 0, 0}, true, 1); CHECK(g_calls["AI_Granny.SensorPlayer"] == n); F<bool>(&L->ps, "HidingUnderThings") = false;
      g_wall = true; foes({1.05f, 0, 0}, true, 0.5); CHECK(g_calls["AI_Granny.SensorPlayer"] == n); g_wall = false; g_cfg.god = true; foes({0.8f, 0, 0}, true, 0.5); CHECK(g_calls["AI_Granny.SensorPlayer"] == n); g_cfg.god = false;
      F<Obj*>(ai, "EnemyVision")->enabled = false; heard.clear(); foes({0.8f, 0, 0}, true, 0.5); CHECK(g_calls["AI_Granny.SensorPlayer"] == n + 1 && co::dead && F<Obj*>(ai, "EnemyVision")->enabled); { auto* e = Heard(net::WE_Caught); CHECK(e && e->idx == 0 && std::fabs(e->p.x - 0.8f) < 0.3f); } foes({0.8f, 0, 0}, true, 1); CHECK(g_calls["AI_Granny.SensorPlayer"] == n + 1);                       // once
      F<bool>(&L->ps, "IsJumpscared") = false; foes({15, 0, 15}, true, 4); CHECK(!co::dead && std::fabs(L->go[0].pos.x - 15) < 0.1f && !ai->enabled && !il2::At<bool>(Raw(ai), pvp::foes[0].caught));
      { static Obj noise; noise.pos = V3{2, 0, 2}; g_tagged = &noise; heard.clear(); foes({15, 0, 15}, true, 0.6); auto* e = Heard(net::WE_Noise, 0); CHECK(e && e->p.x == 2 && !g_tagged); }
      Tick(3.5); CHECK(ai->enabled && ag->enabled); foes({15, 0, 15}, true, 0.5); CHECK(!ai->enabled);                                                                 // the host is silent: he thinks for himself
      // a new run of the host: my game starts anew by itself
      pz::done = -1; net::Run r; r.id = 901; r.seed = 99; peer.Begin(r); peer.Ready(901); static Obj ps; pz::selfH = il2::GcNew(Raw(&ps)); Tick(0.5); CHECK(pz::done == BA_Restart && co::starting && ai->enabled); CHECK(Pref("GameSeed") == 99); }
    { Gone(); Enter(); Tick(2); CHECK(co::Playing() && co::ses.mine == 901); }
    // ---- the spider mother in the house of a guest
    { auto f = [&](const char* n) -> bool& { return F<bool>(momAi, n); }; Obj* ag = F<Obj*>(momAi, "Agent"); float x = 20; auto go = [&](float to, bool on, double sec) { for (double t = 0; t < sec; t += 0.1) { x = to; net::FoeState q[net::kFoes]; q[2].on = on; q[2].p = {x, 0, 20}; q[2].anim = "Crawl"; peer.Foes(q); Tick(0.1); } };
      auto got = [&] { return (peer.members.begin()->second.pose.flags & net::PF_SeenM) != 0; }; const int mute = g_calls["AudioSource.set_mute"], n = g_calls["AI_MomSpider.MomCaughtPlayer"], sp = g_calls["Animation.get_Item"];
      go(20, false, 0.5); CHECK(!mom->active && !Heard(net::WE_Wake)); go(20, true, 1); CHECK(mom->active && !momMesh->active && g_calls["AudioSource.set_mute"] == mute + 3 && !momAi->enabled && !ag->enabled && std::fabs(mom->pos.x - 20) < 0.1f && g_calls["Animation.get_Item"] > sp);
      F<bool>(momEyes, "Seeing") = f("PlayerClose") = true; go(20, true, 0.4); CHECK(!got() && g_calls["AI_MomSpider.MomCaughtPlayer"] == n);                      // I am not in the cellar
      F<bool>(cellar, "Entered_SC") = true; F<bool>(&L->ps, "HidingFromMom") = true; go(20, true, 0.4); CHECK(!got() && g_calls["AI_MomSpider.MomCaughtPlayer"] == n); F<bool>(&L->ps, "HidingFromMom") = false;
      f("PlayerClose") = false; go(20, true, 0.4); CHECK(got() && g_calls["AI_MomSpider.MomCaughtPlayer"] == n); g_cfg.god = true; f("PlayerClose") = true; go(20, true, 0.4); CHECK(g_calls["AI_MomSpider.MomCaughtPlayer"] == n); g_cfg.god = false;
      go(20, true, 1); CHECK(g_calls["AI_MomSpider.MomCaughtPlayer"] == n + 1 && co::dead); f("PlayerClose") = F<bool>(momEyes, "Seeing") = false; F<bool>(&L->ps, "Killed") = false; go(15, true, 4); CHECK(!co::dead && !f("IsEating") && std::fabs(mom->pos.x - 15) < 0.1f && !momAi->enabled);
      heard.clear(); ((UpdateFn)g_detour["AI_MomSpider.HitMom/0"])(Raw(momAi), nullptr); go(15, true, 0.3); CHECK(Heard(net::WE_Call, CallOf("HitMom")));                      // my spray, the spider of the host
      Tick(3.5); CHECK(momAi->enabled && ag->enabled); go(15, true, 0.5); CHECK(!momAi->enabled); go(15, false, 1); CHECK(Heard(net::WE_Wake)); go(15, false, 5); CHECK(!mom->active); }      // awake here, asleep at the host: he is told
    // ---- without the automatic start: the button
    Menu(); Tick(0.3); CHECK(co::ses.mine == 0 && !peer.members.begin()->second.ready); g_cfg.netAuto = false; { net::Run r; r.id = 902; r.seed = 5; const int n = g_calls["MainMenu.OnClickPlay"]; peer.Begin(r); Tick(0.5); CHECK(g_calls["MainMenu.OnClickPlay"] == n && net::g_net.waits); co::Do(NT_Start, 0, ""); Tick(0.2); CHECK(g_calls["MainMenu.OnClickPlay"] == n + 1); }
    Enter(); Tick(2); CHECK(co::Playing()); { Obj* ai = &L->ai[0]; foes({15, 0, 15}, true, 0.5); CHECK(!ai->enabled); g_room = 0; g_together = false; g_events.push_back({steam::EV_Left, 0, 0, "x"}); Tick(0.5); CHECK(!co::ses.InRoom() && ai->enabled && co::bodies.empty() && Pref("GameSeed") == 77); }
    // ---- a run that was begun before the room: the host is told to begin together
    Menu(); Tick(0.3); Enter(); Tick(1); g_hostA = g_together = true; g_room = 7; g_events.push_back({steam::EV_Entered}); Tick(1); CHECK(co::ses.IsHost() && !co::ses.run.id && !co::Playing()); front->name = "FrontOpen"; heard.clear(); Tick(0.5); CHECK(!Heard(net::WE_Door));
    pz::done = -1; co::Do(NT_Start, 0, ""); Tick(0.2); CHECK(pz::done == BA_Restart); Gone(); Enter(); Tick(1.5); CHECK(co::Playing() && peer.run.id == co::ses.run.id);
    Menu(); Tick(0.5); CHECK(!co::ses.mine && !peer.run.id); co::Do(NT_Leave, 0, ""); g_generic = false; g_invoke = nullptr; g_room = 0; g_world.clear(); Tick(0.2);
}
} // namespace coop
