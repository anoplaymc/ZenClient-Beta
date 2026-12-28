// The long modes without the game: whole runs are played by a simple walker against simple enemies in the generated houses.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/nights_test.cpp src/nights.cpp src/house.cpp src/world.cpp src/state.cpp src/log.cpp -luser32 -lole32 -lshell32 -lcomdlg32 -o nights_test.exe
#include "nights.hpp"
#include "state.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <set>
using namespace nights;
static int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; if (g_failed < 40) printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

static house::Plan g_plan; static house::Build g_build;
static P3 g_at{500, 12, 0}; static bool g_fresh = true;      // another house: the ways are counted again
static int CellOf(P3 p) { return g_plan.CellAt({p.x - g_at.x, p.y - g_at.y + 0.1f, p.z - g_at.z}); }
static const std::vector<int>& StepsTo(int c) { static std::map<int, std::vector<int>> keep; if (g_fresh) { keep.clear(); g_fresh = false; } auto it = keep.find(c); return it != keep.end() ? it->second : keep[c] = g_plan.Steps(c); }
static P3 WorldMid(int c) { P3 m = g_plan.Spot(c); if (const int d = g_plan.c[c].stair; d >= 0) { const int back = g_plan.Next(c, (d + 2) % 4); m.y = back >= 0 && g_plan.c[back].stair == d ? 5.25f : 1.75f; } return {m.x + g_at.x, m.y + g_at.y, m.z + g_at.z}; }
// One step of length d towards a place, from cell to cell.
static void Walk(P3& me, P3 to, float d) {
    const int a = CellOf(me), b = CellOf(to);
    if (a >= 0 && b >= 0 && a != b) { const auto& s = StepsTo(b); int best = a; for (int j : g_plan.From(a)) if (s[j] >= 0 && (best == a || s[j] < s[best])) best = j; to = WorldMid(best); }
    const float x = to.x - me.x, y = to.y - me.y, z = to.z - me.z, l = std::sqrt(x * x + z * z + y * y);
    if (l <= d) me = to; else { me.x += x / l * d; me.y += y / l * d; me.z += z / l * d; }
}
static bool Prepare(const Run& r, const Options& o) { std::string why; const Rules q = RulesOf(r, o); const bool ok = house::Make(q.map, q.seed, q.size, g_plan, why); if (!ok) printf("%s\n", why.c_str()); g_build = house::Boxes(g_plan); g_fresh = true; return ok; }

struct Result { bool won = false; float time = 0; int loot = 0, deaths = 0; bool hurt = false; };
// skill 0: never caught; otherwise the enemies walk with this speed.
static Result PlayNight(Run& r, Meta& m, const Options& o, float foeSpeed, bool idle = false) {
    Result res; CHECK(Prepare(r, o));
    const Places w = PlacesOf(g_plan, g_build, g_at); Night n; n.Begin(r, m, o, w);
    CHECK(CellOf(w.start) == g_plan.start && CellOf(w.exit) == g_plan.exit && !w.spots.empty());
    P3 me = w.start, foe[2] = {w.exit, w.exit}; float lie = 0; std::set<int> ids; bool openSeen = false;
    for (auto& t : n.things) { CHECK(CellOf(t.p) >= 0); CHECK(ids.insert(t.id).second); }
    for (int k = 0; k < 40000 && !n.over; ++k) {
        Input in; in.dt = 0.05f;
        if (n.dead) { if ((lie += 0.05f) > 3) { lie = 0; n.Back(); me = w.start; foe[0] = foe[1] = w.exit; } in.dead = n.dead; }
        else if (!idle) {
            P3 to = w.exit; float best = 1e9f; bool go = false;
            for (auto& t : n.things) if (!t.taken && (t.kind != TH_Loot || n.weight + kLoot[t.loot].weight <= n.capacity) && (t.kind != TH_Can || n.cans < n.capacity)) { const auto& s = StepsTo(CellOf(me) < 0 ? g_plan.start : CellOf(me)); const float d = (float)s[std::max(0, CellOf(t.p))]; if (d >= 0 && d < best) { best = d; to = t.p; go = true; } }
            if (r.kind == K_Curse && n.open) { to = w.exit; go = true; }
            if (r.kind == K_Dawn && n.cans > 0) { to = w.engine; go = true; }
            if (r.kind == K_Thief && (n.clock > n.rules.anger - 60 || !go)) { to = w.exit; in.use = n.Near(me, w.exit, 2.6f) && !n.carried; }
            Walk(me, to, 5.f * n.Moves() * in.dt);
        }
        in.me = me;
        for (int i = 0; i < 2; ++i) if (n.out[i] && foeSpeed > 0) { if (n.stunT <= 0) Walk(foe[i], me, foeSpeed * n.foeSpeed * in.dt); in.foe[i] = {true, true, foe[i], 2.5f}; in.stun |= std::hypot(foe[i].x - me.x, foe[i].z - me.z) < 5; }
        in.dash = in.stun;
        const int wards = n.wards, got = n.got; const float light = n.light;
        for (auto& e : n.Step(in)) {
            if (e.what == EV_Ward) { CHECK(n.wards == wards - 1); foe[e.i] = w.exit; }
            if (e.what == EV_Open) { CHECK(n.got >= n.rules.need); openSeen = true; }
            if (e.what == EV_New) CHECK(CellOf(n.things.back().p) >= 0);
        }
        CHECK(n.got >= got && n.light >= 0 && n.light <= 100 && n.weight <= std::max(n.capacity, 0) && (r.kind == K_Dawn || light == n.light));
        for (int i = 0; i < 2; ++i) if (in.foe[i].alive && !n.dead && !n.over && n.stunT <= 0 && !n.hidden && n.safeT <= 0 && std::hypot(foe[i].x - me.x, foe[i].z - me.z) < 2.0f && std::fabs(foe[i].y - me.y) < 3) { n.Died(); ++res.deaths; if (r.kind != K_Thief && --r.lives <= 0) { n.over = true; n.won = false; } }
        for (float v : {n.clock, n.light, n.Moves()}) CHECK(std::isfinite(v));
    }
    CHECK(n.over); if (r.kind == K_Curse && n.won) CHECK(openSeen);
    res.won = n.won; res.time = n.clock; res.loot = r.kind == K_Thief ? n.banked : 0; res.hurt = n.hurt;
    return res;
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(65001);
    if (argc > 1) g_baseDir = argv[1];
    Options o; Meta m; Run r;
    // ---- a careful player: every mode can be won for many nights, the houses are different
    for (int kind = 0; kind < K_Count; ++kind) {
        m = Meta(); Begin(r, kind, m, o, 4242); std::set<uint32_t> seeds; float sum = 0; int nights = 0; unsigned curses = 0;
        CHECK(r.state == ST_Play && r.night == 1 && r.lives == (kind == K_Thief ? 0 : 3));
        for (int k = 0; k < 24 && r.state == ST_Play; ++k) {
            const Rules q = RulesOf(r, o); seeds.insert(q.seed); curses |= q.curses; CHECK(q.level >= 0 && q.level <= 5 && q.size <= 4 && q.need >= 3 && q.need <= 12 && q.reward >= 1);
            const Result a = PlayNight(r, m, o, 0); CHECK(a.won); sum += a.time; ++nights;
            const int before = m.souls, night = r.night; const Outcome e = EndNight(r, m, o, a.won, a.loot, a.hurt);
            CHECK(m.souls >= before && !e.over); if (e.over) { printf("kind %d: over on night %d, bank %d of %d\n", kind, night, r.bank, Quota(r.contract)); break; }
            CHECK(r.state == (kind == K_Thief ? ST_Shop : ST_Pick)); int offers = 0; for (int b : r.offer) if (b >= 0) { ++offers; CHECK(kBoons[b].kinds >> kind & 1); } CHECK(offers >= 3);
            if (kind == K_Thief) { while (Pick(r, m, k % 5)) {} CHECK(Skip(r)); } else { int g = 0; while (r.state == ST_Pick && g++ < 6) for (int i = 0; i < 6 && r.state == ST_Pick; ++i) Pick(r, m, i); }
            CHECK(r.state == ST_Play && r.night == night + 1);
        }
        printf("mode %d: %d nights, %.0f s each, souls %d, contracts %d, money %d, deeds %x\n", kind, nights, sum / nights, m.souls, r.contract, r.money + r.bank, m.deeds);
        CHECK((int)seeds.size() == nights && nights == 24); if (kind != K_Thief) CHECK(curses > 15);
    }
    // ---- against enemies: runs end, but not at once; upgrades help
    for (int kind = 0; kind < K_Count; ++kind) {
        float plain = 0, strong = 0; const int tries = 14;
        for (int pass = 0; pass < 2; ++pass) for (int t = 0; t < tries; ++t) {
            Meta x; if (pass) for (int p = 0; p < P_Count; ++p) x.perk[p] = kPerks[p].most;
            Begin(r, kind, x, o, 100 + t); int n = 0;
            while (r.state == ST_Play && n < 30) { const Result a = PlayNight(r, x, o, 4.3f); ++n; EndNight(r, x, o, a.won, a.loot, a.hurt); if (r.state == ST_Shop) { for (int i = 0; i < 5; ++i) Pick(r, x, i); Skip(r); } else if (r.state == ST_Pick) { Reroll(r, x); int g = 0; while (r.state == ST_Pick && g++ < 9) Pick(r, x, r.offer[g % 4] >= 0 ? g % 4 : 0); if (r.state == ST_Pick) Skip(r); } }
            (pass ? strong : plain) += (float)n / tries;
        }
        printf("mode %d with enemies: %.1f nights, with every upgrade %.1f\n", kind, plain, strong); CHECK(plain >= 1 && strong >= plain);
    }
    // ---- souls: without end, anywhere, never the same way
    { Meta x; Run c; Begin(c, K_Curse, x, o, 21); CHECK(Prepare(c, o)); const Places p = PlacesOf(g_plan, g_build, g_at); CHECK(p.room.size() == p.spots.size() && p.dist.size() == p.spots.size());
      std::vector<P3> first[2]; std::set<int> cells; int made = 0, gone = 0, off = 0; size_t most = 0;
      for (int pass = 0; pass < 2; ++pass) { Night n; n.Begin(c, x, o, p, 1000 + pass); Input in; in.dt = 0.1f; in.me = p.start; for (auto& t : n.things) first[pass].push_back(t.p);
          for (int i = 0; i < 12000; ++i) {
              for (auto& e : n.Step(in)) { made += e.what == EV_New; gone += e.what == EV_Gone; }
              size_t lying = 0; for (auto& t : n.things) if (!t.taken) { ++lying; const int cell = CellOf(t.p); CHECK(cell >= 0 && g_plan.Walk(cell) && g_plan.c[cell].stair < 0); if (cell >= 0) cells.insert(cell); P3 mid = g_plan.Mid(cell); off += std::hypot(t.p.x - g_at.x - mid.x, t.p.z - g_at.z - mid.z) > 0.5f; }
              most = std::max(most, lying); CHECK(lying <= 4u + n.rules.size && n.things.size() < 80);
          }
          CHECK(!n.over && n.got == 0); }
      printf("souls: %d came and %d went in 40 minutes, %zu cells of %zu, up to %zu at once\n", made, gone, cells.size(), p.spots.size(), most);
      CHECK(made > 200 && gone > 190 && cells.size() > p.spots.size() * 9 / 10 && off > 0 && most >= 4); CHECK(std::hypot(first[0][0].x - first[1][0].x, first[0][0].z - first[1][0].z) > 0.01f);
      // the one next to the player stays; the ones above the need are paid for, ten at most
      Night n; n.Begin(c, x, o, p, 5); Input in; in.dt = 0.1f; const P3 s = n.things[0].p; in.me = {s.x + 5, s.y, s.z}; for (int i = 0; i < 440; ++i) n.Step(in); CHECK(!n.things[0].taken); for (int i = 0; i < 400; ++i) n.Step(in); CHECK(n.things[0].taken && n.got == 0);
      int paid[3]; for (int k = 0; k < 3; ++k) { Run q = c; Meta y; paid[k] = EndNight(q, y, o, true, k == 0 ? 0 : k == 1 ? 4 : 500, false).souls; } CHECK(paid[1] == paid[0] + 4 && paid[2] == paid[0] + kMostExtra); }
    // ---- the rules of single things
    m = Meta(); Begin(r, K_Curse, m, o, 9); CHECK(Prepare(r, o)); const Places w = PlacesOf(g_plan, g_build, g_at); CHECK(!w.hides.empty());
    { Night n; n.Begin(r, m, o, w); Input in; in.dt = 0.1f; in.me = w.hides[0]; for (int i = 0; i < 10; ++i) n.Step(in); CHECK(n.hidden && !n.Hunts());
      Night c; c.Begin(r, m, o, w); in.foe[0] = {true, true, {in.me.x + 6, in.me.y, in.me.z}, 2.5f}; for (int i = 0; i < 20; ++i) c.Step(in); CHECK(!c.hidden); in.foe[0].chasing = false; for (int i = 0; i < 30; ++i) c.Step(in); CHECK(c.hidden);
      in.foe[0].chasing = true; c.Step(in); CHECK(c.hidden); }              // found a hiding place in time: it holds
    { Run q = r; q.boon[B_Ward] = 1; q.boon[B_Stun] = 1; q.boon[B_Dash] = 2; Night n; n.Begin(q, m, o, w); Input in; in.dt = 0.1f; in.me = w.start; for (int i = 0; i < 200; ++i) n.Step(in); CHECK(n.out[0] && !n.out[1]);
      in.stun = in.dash = true; auto e = n.Step(in); CHECK(n.stunT > 3.8f && n.stuns == 0 && n.Moves() > 1.5f && e.size() == 1); in.stun = in.dash = false; bool off = false; for (int i = 0; i < 45; ++i) for (auto& x : n.Step(in)) off |= x.what == EV_StunOff; CHECK(off && n.Moves() < 1.1f && n.dashWait > 10);
      in.foe[0] = {true, true, w.start, 2.5f}; e = n.Step(in); CHECK(n.wards == 0 && e.size() == 1 && e[0].what == EV_Ward); e = n.Step(in); CHECK(e.empty()); }
    { Meta x; Run t; Begin(t, K_Thief, x, o, 5); CHECK(Prepare(t, o)); const Places p = PlacesOf(g_plan, g_build, g_at); Night n; n.Begin(t, x, o, p); Input in; in.dt = 0.05f; const float v = n.Moves();
      for (auto& th : n.things) { in.me = th.p; n.Step(in); } CHECK(n.weight > 0 && n.weight <= n.capacity && n.Moves() < v && n.carried > 0); const int c = n.carried; in.me = p.exit; n.Step(in); CHECK(n.banked == c && !n.carried && !n.over && n.Moves() == v);
      in.use = true; for (int i = 0; i < 40; ++i) n.Step(in); CHECK(n.over && n.won); n.Begin(t, x, o, p); in.use = false; in.me = n.things[0].p; n.Step(in); n.Died(); CHECK(n.over && !n.won && n.banked == 0);
      Outcome e = EndNight(t, x, o, false, 0, true); CHECK(!e.over && t.state == ST_Shop && t.day == 1 && t.night == 1); CHECK(!Pick(t, x, 0)); Skip(t); t.bank = 100; e = EndNight(t, x, o, true, 300, false); Skip(t); e = EndNight(t, x, o, true, 200, false); CHECK(e.over && !e.paid && t.state == ST_Over && e.quota == 700 && !t.Live());
      Begin(t, K_Thief, x, o, 5); t.day = 2; t.bank = 650; t.money = 100; e = EndNight(t, x, o, true, 0, false); CHECK(e.paid && t.money == 50 && t.contract == 1 && !e.over); }
    { Meta x; Run d; Begin(d, K_Dawn, x, o, 6); CHECK(Prepare(d, o)); const Places p = PlacesOf(g_plan, g_build, g_at); Night n; n.Begin(d, x, o, p); Input in; in.dt = 0.1f; in.me = p.start; bool dark = false; for (int i = 0; i < 1200; ++i) for (auto& e : n.Step(in)) dark |= e.what == EV_LightOff; CHECK(dark && n.light == 0 && n.Hunts() && n.things.size() == 3);
      for (auto t : std::vector<Thing>(n.things)) { in.me = t.p; n.Step(in); } CHECK(n.cans == 1); in.me = p.engine; bool lit = false; for (auto& e : n.Step(in)) lit |= e.what == EV_LightOn; CHECK(lit && n.light > 30 && !n.Hunts()); }
    // ---- helped by cheats: nothing is earned
    { Meta x; Run c; Begin(c, K_Curse, x, o, 1); c.cheated = true; c.night = 10; const Outcome e = EndNight(c, x, o, true, 0, false); CHECK(!x.souls && !e.souls && !x.deeds && !x.best[0] && c.state == ST_Pick); }
    { Meta x; CHECK(!x.Buy(P_Life)); x.souls = 1000; int n = 0; while (x.Buy(P_Life)) ++n; CHECK(n == 2 && x.souls == 780 && x.Price(P_Life) == 0); CHECK(!x.Buy(-1) && !x.Buy(P_Count)); Begin(r, K_Dawn, x, o, 1); CHECK(r.lives == 5); }
    // ---- the file
    Run runs[K_Count]; Meta x; x.souls = 77; x.total = 300; x.deeds = 5; x.perk[P_Souls] = 3; x.best[1] = 4; Begin(runs[0], K_Curse, x, o, 0xF0000001u); EndNight(runs[0], x, o, true, 0, true); Begin(runs[1], K_Thief, x, o, 3); runs[1].bank = 55;
    const std::string t = Text(x, runs); Meta y; Run q[K_Count]; CHECK(Parse(t, y, q)); CHECK(Text(y, q) == t && q[0].seed == 0xF0000001u && q[0].state == ST_Pick && q[0].offer[0] == runs[0].offer[0] && q[1].bank == 55 && !q[2].Live() && y.souls == x.souls);
    CHECK(RulesOf(q[0], o).seed == RulesOf(runs[0], o).seed); CHECK(!Parse("something else", y, q) && !y.souls);
    house::Rng g(3);
    for (int i = 0; i < 20000; ++i) { std::string b = t; const int n = 1 + g.Int(8); for (int k = 0; k < n; ++k) { const size_t at = 12 + g.Int((int)b.size() - 13); if (g.Chance(0.3f)) b.erase(at, g.Int(9)); else b[at] = (char)(g.Chance(0.6f) ? '0' + g.Int(10) : 10 + g.Int(110)); if (b.size() < 60) break; }
        ++g_checks; if (!Parse(b, y, q)) continue; for (auto& z : q) if (z.Live()) { const Rules u = RulesOf(z, o); if (u.level > 5 || u.need > 12 || z.lives > 99) { ++g_failed; printf("wild save\n"); } Run c = z; Meta v = y; EndNight(c, v, o, true, 100, false); for (int k = 0; k < 6; ++k) Pick(c, v, k); } }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
