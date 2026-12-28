// ZenClient - see homes.hpp.
#include "homes.hpp"
#include "nav.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace homes {
using namespace house;
Shared g_home;
const char* const kMarkNames[MK_Count] = {"Главная дверь", "Рубильник", "Второй провод", "Машина", "Люк к паучихе"};

// ------------------------------------------------------------------ the exits
bool Fit(const Plan& p, const Want& w, uint32_t seed, Home& out, std::string& why) {
    out = Home(); why.clear();
    Rng r(seed ^ 0x7A3C55u); const int up = p.w * p.h;
    const std::vector<int> d = p.Steps(p.start);
    auto usable = [&](int i) { return i >= 0 && i < up && p.Walk(i) && p.c[i].stair < 0 && i != p.start && d[i] > 0; };
    auto solid = [&](int x, int z) { return p.Room(p.At(x, z)); };
    std::vector<int> taken; auto free = [&](int i) { return std::find(taken.begin(), taken.end(), i) == taken.end(); };
    auto pick = [&](auto good, float far) {                 // the best cell; far: how much the distance from the start matters
        int best = -1; float most = -1e9f;
        for (int i = 0; i < up; ++i) if (usable(i) && good(i)) if (const float s = d[i] * far + r.F() * 4; s > most) { most = s; best = i; }
        return best;
    };
    // ---- the garage: 3 x 2 empty cells to the east of a cell, nothing behind them where the car drives away
    int gx = -1, row = -1;
    if (w.car) {
        std::vector<std::pair<int, int>> can;               // cell, row
        for (int i = 0; i < up; ++i) if (usable(i)) for (int k : {p.Z(i) - 1, p.Z(i)}) {
            if (k < 0 || k + 1 >= p.h) continue;
            bool ok = true; for (int x = p.X(i) + 1; x < std::max(p.w, p.X(i) + 1 + kGarageW) && ok; ++x) for (int z = k; z < k + kGarageH; ++z) ok &= !solid(x, z);
            if (ok) can.push_back({i, k});
        }
        if (can.empty()) { why = "В этом доме нет места для гаража"; return false; }
        float most = -1; std::pair<int, int> best = can[0];
        for (auto& c : can) if (const float s = d[c.first] * 0.6f + r.F() * 5; s > most) { most = s; best = c; }
        out.garage.cell = best.first; gx = p.X(best.first) + 1; row = best.second; taken.push_back(best.first);
    }
    // the floor under the car reaches a little into the cells around the garage: no hole there
    auto nearGarage = [&](int i) { return gx >= 0 && p.X(i) >= gx - 1 && p.Z(i) >= row - 1 && p.Z(i) <= row + kGarageH; };
    if (w.door) {
        out.door.cell = pick([&](int i) { return free(i) && !p.Room(p.Next(i, 1)); }, 1.f);
        if (out.door.cell < 0) out.door.cell = pick([&](int i) { return free(i) && p.Border(i, 1) == E_Wall; }, 1.f);
        if (out.door.cell < 0) { why = "В этом доме нет стены для главной двери"; return false; }
        taken.push_back(out.door.cell);
    }
    if (w.hatch) {
        out.hatch.cell = pick([&](int i) { return free(i) && !nearGarage(i) && !StairEnd(p, i); }, 0.4f);
        if (out.hatch.cell < 0) { why = "В этом доме нет места для люка к паучихе"; return false; }
        taken.push_back(out.hatch.cell);
    }
    auto wall = [&](int dir) {                              // the other two may share a cell with the garage or the hatch, but not a wall with the door
        int i = pick([&](int c) { return free(c) && p.Border(c, dir) == E_Wall; }, 0.2f);
        return i >= 0 ? i : pick([&](int c) { return c != out.door.cell && p.Border(c, dir) == E_Wall; }, 0.2f);
    };
    if (w.door) { out.fuse.cell = wall(3); if (out.fuse.cell < 0) { why = "В этом доме нет стены для второго провода"; return false; } taken.push_back(out.fuse.cell); }
    if (w.door && w.panel) { out.panel.cell = wall(1); if (out.panel.cell < 0) { why = "В этом доме нет стены для рубильника"; return false; } }      // the last one: nothing else depends on it

    // ---- the plan with the garage; the numbers of the cells change with the width
    Plan n; n.Size(gx < 0 ? p.w : std::max(p.w, gx + kGarageW), p.h, p.f); n.name = p.name; n.look = p.look;
    auto to = [&](int i) { return i < 0 ? -1 : n.At(p.X(i), p.Z(i), p.F(i)); };
    for (int i = 0; i < (int)p.c.size(); ++i) n.c[to(i)] = p.c[i];
    n.start = to(p.start);
    for (Site* s : {&out.door, &out.panel, &out.fuse, &out.garage, &out.hatch}) if (s->cell >= 0) { s->cell = to(s->cell); n.c[s->cell].prop = PR_None; }
    if (gx >= 0) {
        for (int z = row; z < row + kGarageH; ++z) for (int x = gx; x < gx + kGarageW; ++x) { Cell c; c.room = kGarageRoom; n.c[n.At(x, z)] = c; }
        for (int z = row; z < row + kGarageH; ++z) for (int x = gx; x < gx + kGarageW; ++x) for (int k = 0; k < 4; ++k) {
            const int i = n.At(x, z), j = n.Next(i, k);
            if (n.Room(j)) n.SetBorder(i, k, n.c[j].room == kGarageRoom ? E_Open : j == out.garage.cell ? E_Door : E_Wall);
        }
        n.gate = n.At(gx + kGarageW - 1, row);
        out.garage.d = {(gx + kGarageW) * kCell - 11.35f, -1.6f, row * kCell + 5.f};
    }
    const float in = kCell / 2 - kThick / 2;                // from the middle of a cell to the face of its wall
    if (const int c = out.door.cell; c >= 0) { const P3 m = n.Mid(c); out.door.d = {m.x + 0.7f, -13.3f, m.z + in - 14.02f}; }
    if (const int c = out.panel.cell; c >= 0) { const P3 m = n.Mid(c); out.panel.d = {m.x - 25.5f, 3.f - 15.7f, m.z + in + 2.3f}; }
    if (const int c = out.fuse.cell; c >= 0) { const P3 m = n.Mid(c); out.fuse.d = {m.x + 0.5f, 2.9f - 11.5f, m.z - in + 8.45f}; }
    if (const int c = out.hatch.cell; c >= 0) { const P3 m = n.Mid(c); out.hatch.d = {m.x + 16.6f, -13.3f, m.z + 7.2f}; n.pit = c; }
    n.exit = out.door.cell >= 0 ? out.door.cell : out.garage.cell >= 0 ? out.garage.cell : out.hatch.cell;
    out.plan = std::move(n);
    return true;
}

bool Compose(const Options& o, uint32_t seed, Home& out, std::string& why) {
    for (uint32_t k = 0; k < 12; ++k) {                     // another random house when the first one has no room
        Plan p; const uint32_t s = seed + k * 7919u;
        if (!Make(std::clamp(o.map, 1, (int)MP_Count - 1), s, o.size, p, why)) return false;
        if (o.look > 0) p.look = std::min(o.look, (int)LK_Count) - 1;
        if (Fit(p, o.want, s, out, why)) return true;
    }
    return false;
}

// ------------------------------------------------------------------ the things
std::vector<Spot> Spots(const Home& h) {
    const Plan& p = h.plan; std::vector<Spot> v;
    const auto d = p.Steps(p.start); int most = 1; for (int x : d) most = std::max(most, x);
    for (int i = 0; i < (int)p.c.size(); ++i) {
        if (d[i] <= 0 || p.c[i].stair >= 0 || i == p.pit || i == h.door.cell || StairEnd(p, i)) continue;
        const P3 m = p.Mid(i); const float t = (float)d[i] / most;
        auto put = [&](float x, float y, float z, float room) { v.push_back({{m.x + x, m.y + y, m.z + z}, i, room, t}); };
        if (p.c[i].room == kGarageRoom) {                   // behind the car only
            if (h.garage.cell >= 0 && p.X(i) == p.X(h.garage.cell) + 1) put(-2.f, 0, p.Z(i) == p.Z(p.gate) ? -1.6f : 1.6f, 0.7f);
            continue;
        }
        const int q = Corner(p, i); const float sx = q & 1 ? 1.f : -1.f, sz = q & 2 ? 1.f : -1.f, far = kCell / 2 - kThick / 2 - 0.03f;
        switch (p.c[i].prop) {
        case PR_Table: put(sx * (far - 0.6f), 1.6f, sz * (far - 0.75f), 0.55f); put(sx * (far - 1.65f), 1.6f, sz * (far - 0.75f), 0.5f); break;
        case PR_Crate: put(sx * (far - 0.75f), 2.9f, sz * (far - 0.75f), 0.5f); break;
        case PR_Shelf: for (int s = 1; s < 3; ++s) for (float x : {0.62f, 1.6f}) put(sx * (far - x), 0.42f + 1.02f * s, sz * (far - 0.55f), 0.38f); break;
        }
        if (p.c[i].prop == PR_None || p.c[i].prop == PR_Pillar) { for (int k = 0; k < 4; ++k) put(k & 1 ? 1.75f : -1.75f, 0, k & 2 ? 1.75f : -1.75f, 1.05f); }
        else { const P3 s = p.Spot(i); put(s.x - m.x, 0, s.z - m.z, 1.05f); }
    }
    return v;
}
std::vector<int> Choose(const std::vector<Spot>& s, const std::vector<float>& size, int spread, uint32_t seed) {
    Rng r(seed ^ 0x51ED27u); std::vector<int> out(size.size(), -1); std::vector<char> used(s.size());
    std::vector<int> order(size.size()); for (size_t i = 0; i < order.size(); ++i) order[i] = (int)i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return size[a] > size[b]; });      // the long ones first: they fit in fewer places
    for (int t : order) {
        std::vector<int> can;
        for (int strict = 2; strict >= 0 && can.empty(); --strict) for (int i = 0; i < (int)s.size(); ++i) {
            if (used[i] || (strict > 0 && s[i].room < size[t])) continue;
            bool same = false; if (strict > 1) for (int o : out) same |= o >= 0 && s[o].cell == s[i].cell;
            if (!same) can.push_back(i);
        }
        if (can.empty()) break;
        int best = can[r.Int((int)can.size())];
        if (spread != SP_Any) {
            float most = -1e9f;
            for (int k = 0; k < 8; ++k) {
                const int i = can[r.Int((int)can.size())]; float gap = 30.f;
                for (int o : out) if (o >= 0) gap = std::min(gap, world::Dist(s[o].p, s[i].p));
                if (const float v = gap + (spread == SP_Far ? s[i].dist * 60.f : 0.f); v > most) { most = v; best = i; }
            }
        }
        used[best] = 1; out[t] = best;
    }
    return out;
}

const ItemDef kItems[] = {
    {"Hammer", "Main_Hammer", "MapItems"}, {"PDKey", "Main_PadlockKey", "MapItems"}, {"Pliers", "Main_CuttingPliers", "MapItems"}, {"Code", "Main_PadlockCode", "MapItems"},
    {"Battery", "Main_Battery", "MapItems"}, {"Screwdriver", "Screwdriver", "Objects"}, {"MasterKey", "Main_MasterKey", "MapItems"},
    {"Engine", "Main_EnginePart", "MapItems"}, {"Wrench", "Main_Wrench", "MapItems"}, {"CarBattery", "Main_CarBattery", "MapItems"}, {"SparkPlug", "Main_SparkPlug", "MapItems"},
    {"Gas", "Main_Gasoline", "MapItems"}, {"CarKey", "Main_CarKey", "MapItems"},
    {"SpiderKey", "SpiderKey", "SpiderMomKeyParent"}, {"WheelCrank", "Main_WheelCrank", "MapItems"}, {"WoodenStick", "Main_WoodenStick", "MapItems"},
    {"ChainCutter", "Main_ChainCutter", "MapItems"}, {"RustyKey", "Main_RustyPadlockKey", "MapItems"},
    // ---- not needed here
    {"SafeKey", "Main_SafeKey", "MapItems"}, {"WPKey", "Main_WeaponKey", "MapItems"}, {"Winch", "Main_WinchHandle", "MapItems"}, {"Melon", "Main_Watermelon", "MapItems"},
    {"PlayKey", "Main_PlayHouseKey", "MapItems"}, {"RedCog", "Main_RedCogwheel", "MapItems"}, {"OrangeCog", "Main_OrangeCogwheel", "MapItems"}, {"Book", "Main_Book", "MapItems"},
    {"Meat", "Main_SpiderMeat", "MapItems"}, {"SPKey", "Main_SpecialKey", "MapItems"}, {"Remote", "Main_RemoteControl", "MapItems"}, {"BirdSeed", "Main_BirdSeedBox", "MapItems"}};
const int kItemCount = (int)std::size(kItems), kNeededCount = 18;
static int IndexOf(const char* key) { for (int i = 0; i < kItemCount; ++i) if (!strcmp(kItems[i].key, key)) return i; return -1; }
int SpiderKey() { static const int i = IndexOf("SpiderKey"); return i; }

static nav::Facts FactsOf(int el, int version, int diff) { nav::Facts f; f.live = true; f.el = el; f.version = version; f.diff = diff; for (bool& k : f.known) k = true; return f; }
std::vector<int> Needs(bool door, bool car, bool lair, bool hatch, int el, int version, int diff) {
    const nav::Facts f = FactsOf(el, version, diff); std::vector<int> v;
    auto add = [&](int i) { if (i >= 0 && std::find(v.begin(), v.end(), i) == v.end()) v.push_back(i); };
    for (int i = 0; i < nav::kStepCount; ++i) {
        const nav::StepDef& s = nav::kSteps[i];
        const bool mine = s.exit == nav::EX_Door ? door : s.exit == nav::EX_Car ? car : s.exit == nav::EX_Spider && lair;
        if (mine && s.item[0] && (s.exit == nav::EX_Spider || nav::Needed(f, i))) add(IndexOf(s.item[0]));
    }
    if (hatch) add(SpiderKey());
    return v;
}
bool DoorPanel(int el, int version, int diff) {
    const nav::Facts f = FactsOf(el, version, diff);
    for (int i = 0; i < nav::kStepCount; ++i) if (!strcmp(nav::kSteps[i].flag, "ScrewedSwitchEX")) return nav::Needed(f, i);
    return false;
}
} // namespace homes
