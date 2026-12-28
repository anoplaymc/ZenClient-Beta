// Houses without the game: every map can be walked through, by the plan and between the real boxes.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/house_test.cpp src/house.cpp src/homes.cpp src/nav.cpp src/guide.cpp src/world.cpp src/state.cpp src/log.cpp -luser32 -lole32 -lshell32 -lcomdlg32 -o house_test.exe
#include "homes.hpp"
#include "items.hpp"
#include "state.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <set>
using namespace house;
static int g_checks = 0, g_failed = 0;
static std::string g_what;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; if (g_failed < 40) printf("FAIL %d (%s): %s\n", __LINE__, g_what.c_str(), #x); } } while (0)

static void Draw(const Plan& p) {
    for (int f = 0; f < p.f; ++f) for (int z = p.h - 1; z >= -1; --z) {
        std::string a, b;
        for (int x = 0; x < p.w; ++x) {
            const int i = p.At(x, z, f), up = p.At(x, z + 1, f);
            const int n = z < 0 || up < 0 ? E_Wall : p.Border(i, 1);
            const bool any = p.Room(i) || p.Room(up);
            a += "+"; a += !any ? "   " : n == E_Wall ? "---" : n == E_Door ? "- -" : "   ";
            if (z >= 0) { const int e = x == 0 ? E_Wall : p.Border(i, 2); b += e == E_Wall ? "|" : e == E_Door ? ":" : " "; b += " "; b += i == p.start ? 'S' : i == p.exit ? 'E' : p.c[i].stair >= 0 ? ">^<v"[p.c[i].stair] : " cstph"[p.c[i].prop]; b += " "; }
        }
        printf("%s+\n", a.c_str()); if (z >= 0) printf("%s|\n", b.c_str());
    }
}
// A body floods the free space between the boxes.
static void Body(const Plan& p, const Build& b, float R, float tall, bool hides) {
    const float q = 0.25f; const int W = (int)(p.w * kCell / q), H = (int)(p.h * kCell / q);
    std::vector<std::vector<char>> free(p.f, std::vector<char>(W * H, 1)), seen(p.f, std::vector<char>(W * H, 0));
    for (int f = 0; f < p.f; ++f) for (auto& x : b.boxes) {
        if (x.slope >= 0 || x.c.y + x.half.y < f * kTall + 0.35f || x.c.y - x.half.y > f * kTall + tall) continue;
        const int x0 = std::max(0, (int)((x.c.x - x.half.x - R) / q) - 1), x1 = std::min(W - 1, (int)((x.c.x + x.half.x + R) / q) + 1);
        const int z0 = std::max(0, (int)((x.c.z - x.half.z - R) / q) - 1), z1 = std::min(H - 1, (int)((x.c.z + x.half.z + R) / q) + 1);
        for (int z = z0; z <= z1; ++z) for (int X = x0; X <= x1; ++X) {
            const float dx = std::max(0.f, std::fabs(X * q - x.c.x) - x.half.x), dz = std::max(0.f, std::fabs(z * q - x.c.z) - x.half.z);
            if (dx * dx + dz * dz < R * R) free[f][z * W + X] = 0;
        }
    }
    std::deque<std::array<int, 3>> open;
    auto go = [&](int f, int x, int z) { if (x >= 0 && z >= 0 && x < W && z < H && free[f][z * W + x] && !seen[f][z * W + x]) { seen[f][z * W + x] = 1; open.push_back({f, x, z}); } };
    auto at = [&](P3 s, int f) { return std::array<int, 3>{f, (int)std::lround(s.x / q), (int)std::lround(s.z / q)}; };
    const auto s = at(p.Spot(p.start), p.F(p.start)); CHECK(free[s[0]][s[2] * W + s[1]]); go(s[0], s[1], s[2]);
    while (!open.empty()) {
        const auto o = open.front(); open.pop_front();
        const int f = o[0], x = o[1], z = o[2];
        go(f, x + 1, z); go(f, x - 1, z); go(f, x, z + 1); go(f, x, z - 1);
        const int c = p.CellAt({x * q, 0.1f, z * q});
        if (p.f == 2 && c >= 0 && p.c[c].stair >= 0) go(1 - f, x, z);           // on the slope both storeys meet
    }
    const auto d = p.Steps(p.start);
    for (int i = 0; i < (int)p.c.size(); ++i) if (d[i] >= 0 && p.c[i].stair < 0) {
        const auto t = at(p.Spot(i), p.F(i)); const bool ok = seen[t[0]][t[2] * W + t[1]]; CHECK(ok);
        if (!ok && g_failed < 6) { printf("cell %d,%d,%d prop %d R %.2f\n", p.X(i), p.Z(i), p.F(i), p.c[i].prop, R); Draw(p); }
    }
    if (hides) for (auto& h : b.hides) { const int c = p.CellAt(h); if (c >= 0 && d[c] >= 0) { const auto t = at(h, p.F(c)); CHECK(seen[t[0]][t[2] * W + t[1]]); } }
}
static float Volume(const Mesh& m) {
    float v = 0;
    for (size_t t = 0; t < m.t.size(); t += 3) { const P3 a = m.v[m.t[t]], q = m.v[m.t[t + 1]], c = m.v[m.t[t + 2]]; v += (a.x * (q.y * c.z - q.z * c.y) + a.y * (q.z * c.x - q.x * c.z) + a.z * (q.x * c.y - q.y * c.x)) / 6; }
    return v;
}
static bool Whole(float v) { return std::fabs(v / kCell - std::round(v / kCell)) < 0.02f; }
static void House(const Plan& p) {
    std::string why; CHECK(Check(p, why)); if (!why.empty()) printf("%s: %s\n", g_what.c_str(), why.c_str());
    const auto d = p.Steps(p.start); int lost = 0; for (int i = 0; i < (int)p.c.size(); ++i) lost += p.Walk(i) && d[i] < 0;
    CHECK(!lost); if (lost && g_failed < 8) Draw(p);
    for (int i = 0; i < (int)p.c.size(); ++i) for (int j : p.From(i)) { const auto b = p.From(j); CHECK(std::find(b.begin(), b.end(), i) != b.end()); }
    const Build b = Boxes(p); CHECK(b.boxes.size() > 20 && b.boxes.size() < 1500 && !b.lights.empty() && b.lights.size() <= 60);
    Body(p, b, 0.98f, 3.85f, true); Body(p, b, 0.45f, 4.35f, false);           // the player, the enemies
    float vol = 0, want = 0; size_t most = 0; const auto parts = Meshes(b); CHECK(parts.size() < 140);
    for (auto& m : parts) { most = std::max(most, m.m.v.size()); CHECK(m.m.uv.size() == m.m.v.size() * 2 && m.m.t.size() == m.m.v.size() / 4 * 6); vol += Volume(m.m); }
    for (auto& x : b.boxes) want += 8 * x.half.x * x.half.y * x.half.z;
    CHECK(std::fabs(vol - want) < want * 0.02f); CHECK(most < 65000);         // every face looks outwards
    for (auto& x : b.boxes) if (x.slope >= 0) {                                // the steps start on one floor and end on the other
        float q[4]; SlopeRot(x.slope, q); const float dx = (float)kDx[x.slope], dz = (float)kDz[x.slope];
        const P3 lo = Turn(q, {0, x.half.y, -x.half.z + 0.05f}), hi = Turn(q, {0, x.half.y, x.half.z - 0.05f});
        CHECK(std::fabs(x.c.y + lo.y) < 0.03f && std::fabs(x.c.y + hi.y - kTall) < 0.03f);
        CHECK((hi.x - lo.x) * dx + (hi.z - lo.z) * dz > 2 * kCell - 0.05f);
        CHECK(dx != 0 ? Whole(x.c.x + lo.x) : Whole(x.c.z + lo.z));
    }
    Plan r; CHECK(Parse(Text(p), r, &why)); CHECK(Text(r) == Text(p) && r.Steps(r.start) == d && r.start == p.start && r.exit == p.exit);
}
// What a hand does in the editor: whatever it is, the plan stays whole, and the text gives the same one back.
static void Hands() {
    int good = 0, stairs = 0;
    for (uint32_t s = 1; s <= 300; ++s) {
        house::Rng q(s); auto rnd = [&](int n) { return (int)(q.Next() % (uint32_t)n); };
        house::Plan p = house::Generate(s, s % 5, -1); std::string why;
        for (int n = 0; n < 40; ++n) {
            const int i = rnd((int)p.c.size()), x = p.X(i), z = p.Z(i);
            switch (rnd(5)) {
            case 0: house::SetRoom(p, i, rnd(house::kMostRooms)); break;
            case 1: house::SetRoom(p, i, -1); break;
            case 2: stairs += house::PutStair(p, x, z, rnd(4)); break;
            case 3: if (rnd(4) == 0) house::DropStair(p, i); break;
            default: if (p.Walk(i) && p.c[i].stair < 0) { (rnd(2) ? p.start : p.exit) = i; p.c[i].prop = house::PR_None; }
            }
            bool whole = true; for (int k = 0; k < p.w * p.h; ++k) { whole = whole && house::StairWhole(p, k); if (p.f > 1) whole = whole && p.c[k].stair == p.c[k + p.w * p.h].stair; }
            CHECK(whole); CHECK(p.start < 0 || p.Room(p.start)); CHECK(p.exit < 0 || p.Room(p.exit));
        }
        house::Plan b; CHECK(house::Parse(house::Text(p), b)); CHECK(house::Text(b) == house::Text(p));
        if (house::Check(p, why)) { ++good; CHECK(house::Check(b, why)); } else CHECK(!why.empty());
    }
    printf("edited by hand: %d of 300 can be played, %d flights added\n", good, stairs);
}
// The ordinary game in this house: the parts of the exits hang on their walls and stand in nothing, every thing can be reached.
static bool Hits(const Build& b, P3 lo, P3 hi, P3 d) {
    lo = {lo.x + d.x, lo.y + d.y, lo.z + d.z}; hi = {hi.x + d.x, hi.y + d.y, hi.z + d.z};
    for (auto& x : b.boxes) if (x.slope < 0 && lo.x < x.c.x + x.half.x - 0.02f && hi.x > x.c.x - x.half.x + 0.02f && lo.y < x.c.y + x.half.y - 0.02f && hi.y > x.c.y - x.half.y + 0.02f && lo.z < x.c.z + x.half.z - 0.02f && hi.z > x.c.z - x.half.z + 0.02f) return true;
    return false;
}
static bool Behind(const Build& b, P3 p, P3 d) { return Hits(b, {p.x - 0.05f, p.y - 0.05f, p.z - 0.05f}, {p.x + 0.05f, p.y + 0.05f, p.z + 0.05f}, d); }      // there is something solid
static int g_spots = 0, g_homes = 0;
static bool Homes(const Plan& p, uint32_t seed) {
    static const homes::Want wants[] = {{true, true, true, true}, {true, false, false, false}, {false, true, false, false}, {false, false, true, false}, {true, true, true, false}};
    const homes::Want w = wants[seed % 5]; homes::Home h, again; std::string why;
    if (!homes::Fit(p, w, seed, h, why)) { CHECK(!why.empty()); return false; }
    CHECK(homes::Fit(p, w, seed, again, why) && again.plan.exit == h.plan.exit && again.hatch.cell == h.hatch.cell); ++g_homes;
    const Plan& n = h.plan; const Build b = Boxes(n); const auto d = n.Steps(n.start);
    CHECK((h.door.cell >= 0) == w.door && (h.fuse.cell >= 0) == w.door && (h.panel.cell >= 0) == (w.door && w.panel) && (h.garage.cell >= 0) == w.car && (h.hatch.cell >= 0) == w.hatch);
    for (int c : {h.door.cell, h.panel.cell, h.fuse.cell, h.garage.cell, h.hatch.cell}) if (c >= 0) CHECK(d[c] > 0 && n.F(c) == 0 && n.c[c].stair < 0 && n.c[c].prop == PR_None);
    CHECK(d[n.exit] > 0); int lost = 0; const auto was = p.Steps(p.start); for (int i = 0; i < (int)p.c.size(); ++i) lost += was[i] >= 0 && d[n.At(p.X(i), p.Z(i), p.F(i))] < 0; CHECK(!lost);
    if (w.door) {
        CHECK(!Hits(b, {-3.1f, 13.32f, 11.5f}, {1.7f, 19.6f, 14.0f}, h.door.d)); for (float x : {-2.1f, -0.5f, 1.1f}) for (float y : {13.5f, 16.f, 19.f}) CHECK(Behind(b, {x, y, 14.15f}, h.door.d));
        CHECK(!Hits(b, {-0.8f, 8.7f, -8.4f}, {-0.2f, 11.9f, -6.5f}, h.fuse.d)); CHECK(Behind(b, {-0.5f, 11.5f, -8.55f}, h.fuse.d));
        if (w.panel) { CHECK(h.panel.cell != h.door.cell && !Hits(b, {25.f, 12.8f, -4.5f}, {26.f, 16.2f, -2.32f}, h.panel.d) && Behind(b, {25.5f, 15.7f, -2.2f}, h.panel.d)); }
    }
    if (w.car) {
        CHECK(!Hits(b, {-6.3f, 1.62f, -4.7f}, {11.1f, 6.4f, 6.7f}, h.garage.d));            // the whole garage is free
        CHECK(!Hits(b, {11.1f, 1.62f, -2.9f}, {48.f, 6.2f, 2.9f}, h.garage.d));             // and the way out of it
        for (float z : {-4.f, 4.f}) CHECK(Behind(b, {11.35f, 4.f, z}, h.garage.d)); CHECK(Behind(b, {11.35f, 6.9f, 0}, h.garage.d));
        CHECK(!n.Room(n.Next(n.gate, 0)) && !n.Room(n.Next(n.gate + n.w, 0)));
    }
    if (w.hatch) {
        CHECK(!Hits(b, {-17.29f, 9.f, -7.99f}, {-15.91f, 18.f, -6.41f}, h.hatch.d) && n.pit == h.hatch.cell && h.hatch.cell != n.start);
        for (float x : {-17.4f, -15.8f}) CHECK(Behind(b, {x, 13.2f, -7.2f}, h.hatch.d)); for (float z : {-8.1f, -6.3f}) CHECK(Behind(b, {-16.6f, 13.2f, z}, h.hatch.d));
        if (w.car) CHECK(!(n.X(n.pit) >= n.X(h.garage.cell) && std::abs(n.Z(n.pit) - n.Z(h.garage.cell)) < 2));
    }
    Body(n, b, 0.98f, 3.85f, true); Body(n, b, 0.45f, 4.35f, false);
    const auto s = homes::Spots(h); CHECK(s.size() >= 24);
    for (auto& q : s) {
        ++g_spots; CHECK(n.CellAt(q.p) == q.cell && d[q.cell] > 0 && q.cell != n.pit && q.dist > 0 && q.dist <= 1);
        CHECK(Behind(b, {q.p.x, q.p.y - 0.1f, q.p.z}, {0, 0, 0})); const float e = std::min(q.room, 0.5f) * 0.7f;
        CHECK(!Hits(b, {q.p.x - e, q.p.y + 0.02f, q.p.z - e}, {q.p.x + e, q.p.y + 0.7f, q.p.z + e}, {0, 0, 0}));       // it lies on something and in nothing
    }
    for (int spread = 0; spread < homes::SP_Count; ++spread) {
        std::vector<float> size; for (int i = 0; i < 22; ++i) size.push_back(i % 5 == 0 ? 1.f : 0.3f);
        const auto c = homes::Choose(s, size, spread, seed); std::set<int> one; int cells = 0; std::set<int> where;
        for (size_t i = 0; i < c.size(); ++i) { CHECK(c[i] >= 0 && c[i] < (int)s.size()); if (c[i] >= 0) { one.insert(c[i]); where.insert(s[c[i]].cell); } }
        cells = (int)where.size(); CHECK(one.size() == c.size()); CHECK(cells >= std::min<int>(22, 5));
    }
    return true;
}
static void Items() {
    auto has = [](const std::vector<int>& v, const char* k) { for (int i : v) if (!strcmp(homes::kItems[i].key, k)) return true; return false; };
    for (int i = 0; i < homes::kItemCount; ++i) { bool known = false; for (auto& g : kGameItems) known |= !strcmp(g.key, homes::kItems[i].key); CHECK(known); for (int k = 0; k < i; ++k) CHECK(strcmp(homes::kItems[i].key, homes::kItems[k].key) && strncmp(homes::kItems[i].object, homes::kItems[k].object, strlen(homes::kItems[k].object))); }
    const auto all = homes::Needs(true, true, true, true, 1, 8, 5); CHECK((int)all.size() == homes::kNeededCount); for (int i : all) CHECK(i >= 0 && i < homes::kNeededCount);
    const auto door = homes::Needs(true, false, false, false, 1, 0, 5); CHECK(door.size() == 5 && has(door, "Code") && !has(door, "Battery") && has(door, "MasterKey") && !homes::DoorPanel(1, 0, 5));
    CHECK(homes::Needs(true, false, false, false, 0, 8, 0).size() == 4 && has(homes::Needs(true, false, false, false, 0, 8, 3), "Screwdriver") && homes::DoorPanel(0, 8, 3) && !homes::DoorPanel(0, 8, 2));
    const auto car = homes::Needs(false, true, false, false, 0, 0, 1); CHECK(car.size() == 7 && has(car, "PDKey") && has(car, "Gas") && !has(car, "Hammer"));
    const auto lair = homes::Needs(false, false, true, true, 0, 0, 1); CHECK(lair.size() == 5 && has(lair, "SpiderKey") && has(lair, "ChainCutter")); CHECK(homes::Needs(false, false, false, true, 0, 0, 0).size() == 1);
}
int main(int argc, char** argv) {
    SetConsoleOutputCP(65001);
    if (argc > 1) g_baseDir = argv[1];
    const bool show = argc > 2;
    for (int m = MP_Manor; m <= MP_Cellar; ++m) { g_what = kMapNames[m]; Plan p; std::string why; CHECK(Make(m, 1, 0, p, why)); if (show) Draw(p); House(p); }
    int two = 0, hides = 0; float dist = 0;
    for (int size = 0; size < 5; ++size) for (uint32_t s = 1; s <= 120; ++s) {
        g_what = "random " + std::to_string(size) + "/" + std::to_string(s); Plan p = Generate(s, size, -1); two += p.f == 2; House(p); dist += p.Steps(p.start)[p.exit];
        for (auto& c : p.c) hides += c.prop == PR_Hide;
        CHECK(Text(Generate(s, size, -1)) == Text(p)); if (show && s == 3) Draw(p);
        g_what = "maze " + std::to_string(size) + "/" + std::to_string(s); p = Maze(s, size); House(p); if (show && s == 3 && size == 2) Draw(p);
    }
    printf("two storeys %d of 600, wardrobes %.1f, start to exit %.1f cells\n", two, hides / 600.f, dist / 600.f); CHECK(two > 150);
    std::set<std::string> kinds; for (uint32_t s = 1; s < 80; ++s) { Plan p; std::string why; CHECK(Make(MP_Any, s, 1, p, why)); kinds.insert(p.name); } CHECK(kinds.size() == 5);
    // ---- damaged texts never break anything
    g_what = "damage"; Rng r(5); const std::string good = ReadyText(MP_Manor);
    for (int i = 0; i < 20000; ++i) {
        std::string t = good; const int n = 1 + r.Int(12);
        for (int k = 0; k < n && t.size() > 60; ++k) { const size_t at = 9 + r.Int((int)t.size() - 10); if (r.Chance(0.3f)) t.erase(at, r.Int(30)); else t[at] = (char)(r.Chance(0.5f) ? '0' + r.Int(10) : 32 + r.Int(95)); }
        Plan p; std::string why; if (Parse(t, p, &why) && Check(p, why)) { Boxes(p); p.Steps(p.start); } ++g_checks;
    }
    // ---- own maps
    g_what = "own";
    { Plan p; std::string why; CHECK(!Make(MP_Own, 1, 1, p, why) && !why.empty()); CreateDirectoryA((g_baseDir + "configs").c_str(), nullptr); CreateDirectoryA(world::Dir().c_str(), nullptr); CHECK(WriteFileUtf8(OwnPath(0), good)); CHECK(Make(MP_Own, 1, 1, p, why) && p.f == 2); }
    { Plan p; std::string why; p.Size(6, 5, 1); for (auto& c : p.c) c.room = 0; CHECK(!Check(p, why)); p.start = 0; p.exit = 0; CHECK(!Check(p, why)); p.exit = 29; CHECK(!Check(p, why)); }
    for (int s = 0; s < SH_Count; ++s) { const Mesh m = ShapeMesh(s); g_what = "shape " + std::to_string(s); CHECK(Volume(m) > 0 && m.v.size() < 3000); }
    g_what = "items"; Items(); int no = 0;
    for (int m = MP_Manor; m <= MP_Cellar; ++m) for (uint32_t s = 1; s <= 40; ++s) { g_what = std::string("home ") + kMapNames[m] + "/" + std::to_string(s); Plan p; std::string why; Make(m, 1, 0, p, why); const bool ok = Homes(p, s); CHECK(ok); no += !ok; }
    for (int size = 0; size < 5; ++size) for (uint32_t s = 1; s <= 60; ++s) { g_what = "home " + std::to_string(size) + "/" + std::to_string(s); no += !Homes(Generate(s, size, -1), s); no += !Homes(Maze(s, size), s + 1); }
    printf("homes: %d built, %d refused, %d places for things\n", g_homes, no, g_spots); CHECK(no == 0);
    Hands();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
