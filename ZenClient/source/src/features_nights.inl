// ZenClient - the game side of the long modes (the rules: nights.hpp) and of the houses of their own (house.hpp).
// Included from features.cpp inside its anonymous namespace, after features_pvp.inl, features_world.inl and features_house.inl.
//
// The level is loaded once by pvp::Start. The nights follow one another inside it: a house is built, the player is put
// at its start, the points the enemies patrol are moved into it. Enemies walk, look and catch with the game's own AI.
namespace nt {
namespace N = nights;
using world::P3;
enum Stage { SG_Off, SG_Want, SG_Build, SG_Ready, SG_Night, SG_Rest };
const float kBack = 40.f;               // an enemy who was shot returns after this many seconds
const char* const kWho[2] = {"Гренни", "Дед"};

N::Meta meta;
N::Run saved[N::K_Count];
N::Night night;
N::Outcome last;
N::Places where;
int stage = SG_Off, kind = 0;
bool put = false;                       // the player stands where the night wants them
bool gunDue = false;
std::vector<uint8_t> seen;
std::map<int, int> bodies;              // things of the night -> hs
float spin = 0, titleT = 0, msgT = 0, watchT = 0, lostT = 0, huntT[2] = {}, wakeT[2] = {}; std::string msg;
int arena = 0;                          // the house of another mode: 0 not asked for yet, 1 being built, 2 there, 3 none
struct { int agent[2] = {-1, -1}, points[2] = {-1, -1}, walk[2] = {-1, -1}, run[2] = {-1, -1}, pos[2][4] = {{-1, -1, -1, -1}, {-1, -1, -1, -1}}; const MethodInfo* stop[2] = {}; } O;
float ownWalk[2] = {}, ownRun[2] = {};
uint32_t salt = 1;
bool keys[8] = {};

N::Run& R() { return saved[kind]; }
N::Options Opt() { N::Options o; o.lives = g_cfg.ntLives; o.level = g_cfg.pvpLevel; o.size = g_cfg.ntSize; o.map = g_cfg.ntMap; o.length = g_cfg.ntLength; o.curses = g_cfg.ntCurses; return o; }
void Tell(const std::string& t) { msg = t; msgT = 3.f; }
void Save() { if (!world::WriteAll(N::Path(), N::Text(meta, saved))) LOG("nights: cannot write the file"); }
bool Fighting() { return stage == SG_Night && !night.over; }
int Level() { return Fighting() ? night.rules.level : std::clamp(g_cfg.pvpLevel, 0, 5); }
bool Plays(int i) { return Fighting() && night.out[i]; }

void Share() {
    std::lock_guard<std::mutex> lk(N::g_nights.m);
    N::View& v = N::g_nights.v;
    v.meta = meta; for (int i = 0; i < N::K_Count; ++i) v.saved[i] = saved[i];
}
void Publish() {
    std::lock_guard<std::mutex> lk(N::g_nights.m);
    N::Shared& s = N::g_nights; N::View& v = s.v;
    v.on = pvp::On() && pvp::Long() && stage != SG_Off; v.building = stage == SG_Want || stage == SG_Build || stage == SG_Ready;
    v.run = R(); v.last = last; v.meta = meta; for (int i = 0; i < N::K_Count; ++i) v.saved[i] = saved[i];
    v.fight = Fighting(); v.rules = night.rules; v.things = night.things; v.exit = where.exit; v.engine = where.engine;
    v.open = night.open; v.hidden = night.hidden; v.angry = night.angry; v.dead = night.dead; v.dark = night.dark;
    v.clock = night.clock; v.light = night.light; v.stunT = night.stunT; v.dashT = night.dashT; v.dashWait = night.dashWait; v.leaveT = night.leaveT; v.titleT = titleT;
    v.got = night.got; v.wards = night.wards; v.stuns = night.stuns; v.cans = night.cans; v.carried = night.carried; v.weight = night.weight; v.banked = night.banked; v.capacity = night.capacity; v.lives = R().lives;
    v.sense = night.sense; v.compass = night.compass; v.msg = msgT > 0 ? msg : std::string(); v.msgT = msgT;
    const float when[2] = {night.rules.granny, night.rules.grandpa};
    for (int i = 0; i < 2; ++i) { v.out[i] = night.out[i]; v.wait[i] = when[i] < 0 ? -1.f : std::max(0.f, when[i] - night.clock); v.foeOn[i] = false; }
    v.me = wr::me; v.yaw = wr::yaw;
    for (int i = 0; i < 2; ++i) if (Il2CppObject* ai = il2::GcGet(pvp::foes[i].aiH); Fighting() && il2::Alive(ai) && U::ActiveInHierarchy(U::GameObjectOf(ai))) { v.foe[i] = wr::To(U::Pos(U::TransformOf(ai))); v.foeOn[i] = true; }
    s.away = hs::Away(); s.seen = seen;
}

// ---------------------------------------------------------------- places
std::vector<Il2CppObject*> Points(int i) {      // what the enemy patrols
    std::vector<Il2CppObject*> v;
    Il2CppObject* ai = il2::GcGet(pvp::foes[i].aiH);
    if (!il2::Alive(ai) || O.points[i] < 0) return v;
    Il2CppObject* l = il2::At<Il2CppObject*>(ai, O.points[i]);
    if (!l) return v;
    Il2CppArray* a = reinterpret_cast<Il2CppArray*>(l); int n = 0;
    if (!strncmp(il2::ObjClassName(l), "List", 4)) { a = il2::At<Il2CppArray*>(l, 0x10); n = il2::At<int>(l, 0x18); }
    else if (strstr(il2::ObjClassName(l), "[]")) n = il2::ArrayLen(a);
    n = std::min(n, il2::ArrayLen(a));
    for (int k = 0; k < n; ++k) if (Il2CppObject* t = U::AnyTransform(reinterpret_cast<Il2CppObject*>(a->items[k]))) v.push_back(t);
    return v;
}
void MovePoints(Il2CppObject* ec) {
    if (where.spots.empty()) return;
    size_t moved = 0;
    for (int i = 0; i < 2; ++i) {
        pvp::AiOf(ec, pvp::foes[i]);
        auto v = Points(i); const size_t n = where.spots.size();
        for (size_t k = 0; k < v.size(); ++k) { U::SetPos(v[k], hs::To3(where.spots[(k * 7 + i * 3) % n])); ++moved; }
        for (int k = 0; k < 4; ++k) if (Il2CppObject* t = U::AnyTransform(pvp::Ref(ec, O.pos[i][k]))) U::SetPos(t, hs::To3(where.spots[n - 1 - (k * 5 + i) % n]));
    }
    LOG("nights: %zu points of the enemies moved, %zu places in the house", moved, where.spots.size());
}
// The house of the game: the places the enemies patrol. The way out is where the player wakes up.
bool Original(Il2CppObject* ec) {
    where = N::Places(); where.start = where.exit = where.engine = wr::me;
    std::vector<P3> v;
    for (int i = 0; i < 2; ++i) { pvp::AiOf(ec, pvp::foes[i]); for (Il2CppObject* t : Points(i)) { P3 p = wr::To(U::Pos(t)); V3 h; if (U::FloorAt(hs::To3(p), 2.f, h)) p = wr::To(h); if (p.y > 11 && p.y < 23.5f && world::Dist(p, wr::me) > 6 && std::none_of(v.begin(), v.end(), [&](P3 q) { return world::Dist(p, q) < 3.5f; })) v.push_back(p); } }
    for (size_t i = 0, n = v.size(); i < n; ++i) for (int k = 0; k < 6; ++k) {       // and the floor around them
        V3 h; const P3 q{v[i].x + (rand() % 121 - 60) * 0.1f, v[i].y, v[i].z + (rand() % 121 - 60) * 0.1f};
        if (!U::FloorAt(hs::To3(q), 1.5f, h)) continue;
        const P3 p = wr::To(h); if (std::fabs(p.y - v[i].y) < 1.5f && world::Dist(p, wr::me) > 6 && std::none_of(v.begin(), v.end(), [&](P3 z) { return world::Dist(p, z) < 2.5f; })) v.push_back(p);
    }
    if (v.size() < 4) { LOG("nights: only %zu places in the house of the game", v.size()); return false; }
    float most = 1; for (P3 p : v) most = std::max(most, world::Dist(p, wr::me));
    size_t mid = 0; for (size_t i = 0; i < v.size(); ++i) if (std::fabs(world::Dist(v[i], wr::me) - 14) < std::fabs(world::Dist(v[mid], wr::me) - 14)) mid = i;
    where.engine = v[mid]; v.erase(v.begin() + mid);
    for (P3 p : v) { where.spots.push_back(p); where.dist.push_back(world::Dist(p, wr::me) / most); }
    LOG("nights: %zu places in the house of the game", v.size());
    return true;
}
P3 Far() {              // a place away from the player
    P3 best = where.exit; float most = -1;
    for (int k = 0; k < 7 && !where.spots.empty(); ++k) { const P3 p = where.spots[rand() % where.spots.size()]; if (const float d = world::Dist(p, wr::me); d > most) { most = d; best = p; } }
    return best;
}

// ---------------------------------------------------------------- enemies
void AiStarted(int i, Il2CppObject* ai) {
    if (O.walk[i] >= 0) ownWalk[i] = il2::At<float>(ai, O.walk[i]);
    if (O.run[i] >= 0) ownRun[i] = il2::At<float>(ai, O.run[i]);
}
void Send(int i, P3 to) {               // he goes there, whatever he was doing
    pvp::Foe& f = pvp::foes[i]; Il2CppObject* ai = il2::GcGet(f.aiH);
    if (!il2::Alive(ai)) return;
    il2::At<V3>(ai, f.target) = hs::To3(to);
    il2::At<bool>(ai, f.walking) = true; il2::At<bool>(ai, f.idle) = il2::At<bool>(ai, f.searching) = il2::At<bool>(ai, f.sound) = false;
}
void Calm(int i) {
    pvp::Foe& f = pvp::foes[i]; Il2CppObject* ai = il2::GcGet(f.aiH);
    if (!il2::Alive(ai)) return;
    if (il2::At<bool>(ai, f.chasing) && O.stop[i]) il2::Invoke(O.stop[i], ai, nullptr);
    il2::At<bool>(ai, f.chasing) = false;
}
void Warp(int i, P3 to) {
    pvp::Foe& f = pvp::foes[i]; Il2CppObject *ai = il2::GcGet(f.aiH), *ag = il2::Alive(ai) ? pvp::Ref(ai, O.agent[i]) : nullptr;
    if (!ag || !U::Enabled(ag)) return;
    U::AgentWarp(ag, hs::To3(to));
    Calm(i);
    if (!where.spots.empty()) Send(i, where.spots[rand() % where.spots.size()]);
}
bool Inside(P3 p) { return !hs::Away() || hs::now.plan.CellAt({p.x - hs::now.at.x, p.y - hs::now.at.y + 0.2f, p.z - hs::now.at.z}) >= 0; }
P3 Of(int i) { Il2CppObject* ai = il2::GcGet(pvp::foes[i].aiH); return il2::Alive(ai) ? wr::To(U::Pos(U::TransformOf(ai))) : P3{0, -999, 0}; }

void Foes(Il2CppObject* ec, float dt, bool dead) {
    if (dead) return;                   // the game shows how the player was caught
    for (int i = 0; i < 2; ++i) {
        pvp::Foe& f = pvp::foes[i]; Il2CppObject *go = pvp::Ref(ec, f.go), *ai = pvp::AiOf(ec, f);
        if (!go || !ai) continue;
        const bool killed = il2::At<bool>(ec, f.killed);
        if (killed && !f.wasKilled) { il2::At<float>(ec, f.timerMax) = kBack; il2::At<float>(ec, f.timer) = 0; if (Fighting()) Tell(std::string(kWho[i]) + ": нет " + std::to_string((int)kBack) + " секунд"); }
        if (!killed && f.wasKilled) wakeT[i] = 0;
        f.wasKilled = killed;
        if (!Plays(i)) { if (U::ActiveSelf(go)) U::SetActive(go, false); wakeT[i] = 0; continue; }
        if (killed) continue;
        if (!U::ActiveSelf(go)) U::SetActive(go, true);
        if (wakeT[i] <= 0) { wakeT[i] = 0.01f; Warp(i, Far()); huntT[i] = 3; LOG("nights: enemy %d is in the house", i); }      // where the game puts him first is a place of the level
        wakeT[i] += dt;
        if (f.lvl >= 0 && f.lvl != Level() && f.start) il2::Invoke(f.start, ai, nullptr);
        if (ownWalk[i] > 0) il2::At<float>(ai, O.walk[i]) = ownWalk[i] * night.foeSpeed;
        if (ownRun[i] > 0) il2::At<float>(ai, O.run[i]) = ownRun[i] * night.foeSpeed;
        const bool ward = night.wards > 0 || night.safeT > 0 || night.stunT > 0;
        if (f.lvl >= 0) il2::At<float>(ai, f.reach) = ward ? -1.f : f.ownReach;
        if (night.hidden && il2::At<bool>(ai, f.chasing)) Calm(i);
        if ((huntT[i] -= dt) <= 0 && night.Hunts() && !Invis() && !il2::At<bool>(ai, f.chasing) && !il2::At<bool>(ai, f.dying) && !il2::At<bool>(ai, f.caught) && !il2::At<bool>(ai, f.blind)) { huntT[i] = 1.5f; Send(i, wr::me); }
    }
    if ((watchT -= dt) <= 0 && hs::Away()) {
        watchT = 1;
        for (int i = 0; i < 2; ++i) if (Plays(i) && !pvp::foes[i].wasKilled && wakeT[i] > 1 && !Inside(Of(i))) { const P3 p = Of(i); LOG("nights: enemy %d was at %.0f %.0f %.0f, brought back", i, p.x, p.y, p.z); Warp(i, Far()); }
    }
}

// ---------------------------------------------------------------- the player
void Stand(P3 at) { wr::Place(at); wr::hist.Clear(); wr::runs.Jumped(); lostT = 0; }
void Rescue(float dt) {                 // through the floor or out of the house
    if (!hs::Away() || Inside(wr::me) || g_cfg.noclip || g_cfg.fly) { lostT = 0; return; }
    if ((lostT += dt) < 0.7f) return;
    LOG("nights: the player was at %.1f %.1f %.1f, brought back", wr::me.x, wr::me.y, wr::me.z);
    Stand(where.start);
}
void Look() {                           // rooms the player has been in
    if (!hs::Away()) return;
    const house::Plan& p = hs::now.plan; seen.resize(p.c.size());
    const int c = p.CellAt({wr::me.x - hs::now.at.x, wr::me.y - hs::now.at.y + 0.2f, wr::me.z - hs::now.at.z});
    if (c < 0 || seen[c] == 2 || !p.Room(c)) return;
    for (size_t i = 0; i < p.c.size(); ++i) if (p.F((int)i) == p.F(c) && p.c[i].room == p.c[c].room && !seen[i]) seen[i] = 1;
    seen[c] = 2;
}
void NewHouse() {                       // the one that was built becomes the one in use
    hs::Enter(); wr::away = true; ++wr::floorRev;
    seen.assign(hs::now.plan.c.size(), 0);
    std::lock_guard<std::mutex> lk(N::g_nights.m);
    N::g_nights.plan = hs::now.plan; N::g_nights.origin = hs::now.at; ++N::g_nights.planRev; N::g_nights.away = true;
}
bool Order(int map, uint32_t seed, int size) {      // asks for a house; false: there will be none
    house::Plan p; std::string why;
    if (!house::Make(map, seed, size, p, why)) {
        LOG("nights: map %d: %s", map, why.c_str());
        Toast(std::string(house::kMapNames[std::clamp(map, 0, (int)house::MP_Count - 1)]) + ": " + why, TK_Error, TC_Game);
        return false;
    }
    return hs::Begin(p);
}

// ---------------------------------------------------------------- the nights
void Modes() {
    const bool f = Fighting();
    g_modeSpeed = f && !night.dead ? night.Moves() : 1.f;
    g_modeInvis = f && night.hidden; g_modeFreeze = f && night.stunT > 0;
    g_modeGod = f && !night.dead && (night.wards > 0 || night.safeT > 0 || night.stunT > 0);
}
const float gold[3] = {1.f, 0.78f, 0.36f}, green[3] = {0.4f, 1.f, 0.55f}, red[3] = {1.f, 0.35f, 0.25f};
auto Body(const N::Thing& t) { return t.kind == N::TH_Soul ? hs::Put(house::SH_Soul, t.p, 5.f, gold) : t.kind == N::TH_Can ? hs::Put(house::SH_Can, t.p, 4.f, red) : hs::Put(N::kLoot[t.loot].shape, t.p); }
void PutThings() {
    hs::ClearThings(); bodies.clear();
    for (auto& t : night.things) bodies[t.id] = Body(t);
    bodies[-1] = hs::Put(house::SH_Gate, where.exit, 7.f, green);
    if (kind == N::K_Dawn) bodies[-2] = hs::Put(house::SH_Engine, where.engine, 6.f, gold);
}
void StartNight() {
    night.Begin(R(), meta, Opt(), where, (uint32_t)GetTickCount64() * 2654435761u ^ ++salt);
    night.roam = !hs::Away();
    PutThings();
    wr::hist.Clear();
    for (int i = 0; i < 2; ++i) { huntT[i] = 3; wakeT[i] = 0; }
    stage = SG_Night; put = true; titleT = 5; gunDue = R().boon[N::B_Gun] > 0; pvp::over = false; pvp::cheated = R().cheated;
    LOG("nights: kind %d night %d, level %d, curses %x, need %d, lives %d, %zu things", kind, R().night, night.rules.level, night.rules.curses, night.rules.need, R().lives, night.things.size());
    Save();
}
void EndNight() {
    R().cheated |= pvp::cheated;
    last = N::EndNight(R(), meta, Opt(), night.won, kind == N::K_Curse ? std::max(0, night.got - night.rules.need) : night.banked, night.hurt);
    LOG("nights: over, won %d, souls %d, money %d, next state %d, helped %d", night.won, last.souls, last.money, R().state, R().cheated);
    stage = SG_Rest; hs::ClearThings(); bodies.clear();
    pvp::over = last.over; pvp::won = night.won; pvp::record = last.record;
    std::fill(std::begin(keys), std::end(keys), true);        // a key held now is not an answer
    Save();
}
void NewLevel() {
    hs::Leave(); wr::away = false; ++wr::floorRev;
    seen.clear(); bodies.clear(); msgT = titleT = 0; put = false; arena = 0; night = N::Night(); last = N::Outcome(); where = N::Places();
    { std::lock_guard<std::mutex> lk(N::g_nights.m); N::g_nights.away = false; }
    if (!pvp::Long()) { stage = SG_Off; Modes(); return; }
    kind = pvp::mode - GM_Curse;
    if (!R().Live()) { N::Begin(R(), kind, meta, Opt(), (uint32_t)GetTickCount64() * 2654435761u ^ ++salt); LOG("nights: a new run, kind %d map %d", kind, R().map); }
    else { R().kind = kind; LOG("nights: the run goes on, kind %d night %d", kind, R().night); }
    stage = R().state == N::ST_Play ? SG_Want : SG_Rest;
    pvp::cheated = R().cheated;
    Save(); Modes();
}
void Quit() {
    stage = SG_Off; night = N::Night(); Modes();
    if (hs::Away() || hs::Busy()) hs::Leave();
    wr::away = false; ++wr::floorRev; arena = 0;
    std::lock_guard<std::mutex> lk(N::g_nights.m);
    N::g_nights.away = false; N::g_nights.v.on = N::g_nights.v.fight = false; N::g_nights.v.things.clear(); ++N::g_nights.planRev;
}
int KeyOf(int bind, int own) { const int k = g_cfg.binds[bind]; if (k) return k; for (int b : g_cfg.binds) if (b == own) return 0; return own; }

void Rest() {
    static const int vk[8] = {'1', '2', '3', '4', '5', '6', 'R', VK_RETURN};
    const bool listen = !g_menuOpen && !pz::shown && GameFocused();
    for (int i = 0; i < 8; ++i) {
        const bool down = Key(vk[i]), hit = down && !keys[i] && listen;
        keys[i] = down;
        if (!hit || R().state == N::ST_Over) continue;
        const bool done = i < 6 ? N::Pick(R(), meta, i) : i == 6 ? N::Reroll(R(), meta) : (R().state == N::ST_Shop || R().offer[0] < 0) && N::Skip(R());
        if (done) Save();
    }
    if (R().state == N::ST_Play) stage = SG_Want;
}

void Tick(Il2CppObject* st, Il2CppObject* ec, Il2CppObject* pick, float dt, bool dead, bool wasDead) {
    (void)st;
    if (!ec) return;
    msgT = std::max(0.f, msgT - dt); if (Fighting()) titleT = std::max(0.f, titleT - dt);
    if (dead) put = false;
    if (stage == SG_Want) {
        const N::Rules q = N::RulesOf(R(), Opt());
        if (q.map == house::MP_Granny) stage = SG_Ready;
        else if (Order(q.map, q.seed, q.size)) stage = SG_Build;
        else { if (!hs::usable) Toast("Свои дома не работают с этой версией игры: ночь пройдёт в доме Гренни", TK_Warning, TC_Game); R().map = house::MP_Granny; stage = SG_Ready; }
    }
    if (stage == SG_Build && dt >= 0) {
        if (const int s = hs::Step(); s > 0) stage = SG_Ready;
        else if (s < 0) { Toast("Дом не построился, причина записана в zen.log. Ночь пройдёт в доме Гренни", TK_Error, TC_Game); R().map = house::MP_Granny; stage = SG_Ready; }
    }
    if (stage == SG_Ready && pvp::dayReady && !dead && wr::Control()) {
        if (hs::next.on) { NewHouse(); where = N::PlacesOf(hs::now.plan, hs::now.build, hs::now.at); MovePoints(ec); Stand(where.start); StartNight(); }
        else if (hs::Away() && R().map != house::MP_Granny) stage = SG_Want;
        else if (hs::Away() ? !where.spots.empty() : Original(ec)) StartNight();
        else { Toast("В этом доме режим не запускается: игра не дала мест для вещей", TK_Error, TC_Game); stage = SG_Off; Publish(); pvp::Leave(); return; }
    }
    if (stage == SG_Night) {
        if (dead && !wasDead && !night.dead) {
            night.Died();
            if (kind != N::K_Thief) {
                if (--R().lives <= 0) { night.over = true; night.won = false; } else Tell("Осталось жизней: " + std::to_string(R().lives));
            }
            LOG("nights: the player is caught, lives %d", R().lives);
            if (!night.over) Save();
        }
        if (!dead && !put && pvp::dayReady && wr::Control() && !night.over) {      // a new morning: back to the start of this night
            put = true; night.Back();
            Stand(where.start);
            for (int i = 0; i < 2; ++i) wakeT[i] = 0;
        }
        if (!night.over && put) {
            N::Input in; in.dt = dt; in.me = wr::me; in.dead = dead; in.hiding = pvp::hidden;
            const bool listen = !g_menuOpen && GameFocused(); static bool held[2] = {};
            const bool d[2] = {listen && Key(KeyOf(BA_NightStun, 'Q')), listen && Key(KeyOf(BA_NightDash, 'F'))};
            in.stun = d[0] && !held[0]; in.dash = d[1] && !held[1]; held[0] = d[0]; held[1] = d[1];
            in.use = listen && Key(KeyOf(BA_NightLeave, 'E'));
            for (int i = 0; i < 2; ++i) {
                pvp::Foe& f = pvp::foes[i]; Il2CppObject* ai = il2::GcGet(f.aiH);
                if (!Plays(i) || f.wasKilled || wakeT[i] <= 0 || !il2::Alive(ai)) continue;
                in.foe[i] = {true, il2::At<bool>(ai, f.chasing), Of(i), f.ownReach + 1.0f};
            }
            for (auto& e : night.Step(in)) switch (e.what) {
                case N::EV_Taken: case N::EV_Gone: if (auto b = bodies.find(e.i); b != bodies.end()) { hs::Take(b->second); bodies.erase(b); } break;
                case N::EV_New: for (auto& t : night.things) if (t.id == e.i) bodies[e.i] = Body(t); break;
                case N::EV_Moved: break;                    // the bodies follow the things below
                case N::EV_Ward: Warp(e.i, Far()); Tell("Оберег сработал"); break;
                case N::EV_Open: Tell("Выход открыт"); break;
                case N::EV_LightOff: Tell("Свет погас: они идут к вам"); break;
                case N::EV_LightOn: Tell("Снова светло"); break;
                case N::EV_Anger: Tell("Хозяева знают, где вы. Уходите!"); break;
                case N::EV_Foe: Tell(std::string(kWho[e.i]) + " в доме"); break;
                case N::EV_Bank: Tell("+" + std::to_string(e.i) + " монет"); break;
                case N::EV_Hour: Tell(std::to_string(e.i) + ":00"); break;
            }
        }
        if (night.over && !(dead && kind != N::K_Thief && R().lives > 0)) EndNight();
    }
    if (stage == SG_Rest) Rest();
    pvp::cheated |= R().cheated;
    if (stage == SG_Night) R().cheated |= pvp::cheated;

    spin += dt;
    for (auto& t : night.things) if (!t.taken && Fighting()) if (auto b = bodies.find(t.id); b != bodies.end()) hs::Move(b->second, {t.p.x, t.p.y + (t.kind == N::TH_Soul ? 0.18f * std::sin(spin * 2 + t.id) : 0.f), t.p.z}, t.kind == N::TH_Soul ? spin * 1.4f : t.id * 1.3f);
    if (gunDue && Fighting() && put && !dead && pick && dt > 0) { gunDue = false; pvp::GiveGun(pick); }
    Modes();
    if (dt > 0) Foes(ec, dt, dead);
    if (hs::Away()) {
        const float full = kind == N::K_Dawn && Fighting() ? night.light : 100.f;
        hs::Light(full <= 0 ? 0.f : 0.45f + 0.55f * std::min(1.f, full / 45.f), Fighting() && night.dark, dt, {wr::me.x, wr::me.y + 3.2f, wr::me.z});
        if (!dead && put) { Rescue(dt); Look(); }
    }
    Publish();
}

// ---------------------------------------------------------------- the other modes in a house of their own
void Arena(Il2CppObject* ec, float dt, bool dead) {
    if (arena == 0) {
        if (!pvp::dayReady) return;
        arena = Order(g_cfg.pvpMap, (uint32_t)GetTickCount64() * 2654435761u ^ ++salt, g_cfg.ntSize) ? 1 : 3;
        if (arena == 3 && !hs::usable) Toast("Свои дома не работают с этой версией игры", TK_Warning, TC_Game);
        return;
    }
    if (arena == 1) {
        if (hs::Busy()) { if (hs::Step() < 0) { arena = 3; Toast("Дом не построился, причина записана в zen.log", TK_Error, TC_Game); } return; }
        if (!hs::next.on || dead || !pvp::dayReady || !wr::Control()) return;
        NewHouse(); where = N::PlacesOf(hs::now.plan, hs::now.build, hs::now.at); MovePoints(ec); arena = 2; put = false;
    }
    if (arena != 2) return;
    if (dead) { put = false; return; }
    if (!put && pvp::dayReady && wr::Control()) { put = true; Stand(where.start); for (int i = 0; i < 2; ++i) Warp(i, Far()); }
    if ((watchT -= dt) <= 0) { watchT = 1; for (int i = 0; i < 2; ++i) if (Il2CppObject* go = pvp::Ref(ec, pvp::foes[i].go); go && U::ActiveSelf(go) && !Inside(Of(i))) Warp(i, Far()); }
    hs::Light(1.f, false, dt, {wr::me.x, wr::me.y + 3.2f, wr::me.z});
    if (put) { Rescue(dt); Look(); }
    std::lock_guard<std::mutex> lk(N::g_nights.m);
    N::View& v = N::g_nights.v; v.on = false; v.me = wr::me; v.yaw = wr::yaw; N::g_nights.seen = seen; v.exit = where.exit;
    for (int i = 0; i < 2; ++i) v.foeOn[i] = false;
}

// ---------------------------------------------------------------- from the interface
void Do(int act, int i) {
    switch (act) {
    case N::NT_Pick: if (stage == SG_Rest && N::Pick(R(), meta, i)) Save(); break;
    case N::NT_Reroll: if (stage == SG_Rest && N::Reroll(R(), meta)) Save(); break;
    case N::NT_Next: if (stage == SG_Rest && N::Skip(R())) Save(); break;
    case N::NT_Perk: if (meta.Buy(i)) { Save(); Toast(std::string("Куплено: ") + N::kPerks[i].name, TK_Success, TC_Game); } else Toast("Не хватает душ", TK_Warning, TC_Game); break;
    case N::NT_Drop:
        if (i < 0 || i >= N::K_Count) break;
        if (stage != SG_Off && kind == i) { stage = SG_Off; night = N::Night(); Modes(); hs::ClearThings(); bodies.clear(); }
        saved[i] = N::Run(); Save();
        break;
    }
    Share();
}

void Init() {
    void* ec = il2::Class(GAME, "", "EnemyController");
    for (int i = 0; i < 2; ++i) {
        void* k = pvp::foes[i].k; const char* who = i ? "Grandpa" : "Granny";
        auto f = [&](const char* n) { return k ? il2::FieldOffset(k, n) : -1; };
        O.agent[i] = f("Agent"); O.points[i] = f("Waypoints"); O.walk[i] = f("Walk_Speed"); O.run[i] = f("Run_Speed"); O.stop[i] = il2::Method(k, "StopChase", 0);
        for (int j = 0; j < 4; ++j) O.pos[i][j] = ec ? il2::FieldOffset(ec, ("Pos" + std::to_string(j + 1) + who).c_str()) : -1;
        LOG("nights: %s agent=%d points=%d speeds=%d/%d places=%d stop=%d", who, O.agent[i], O.points[i], O.walk[i], O.run[i], O.pos[i][0], !!O.stop[i]);
    }
    std::string t;
    if (ReadFileU8(N::Path(), t) && !N::Parse(t, meta, saved)) LOG("nights: the file was not understood");
    Share();
}
} // namespace nt
