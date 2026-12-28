// ZenClient - the ordinary game of Granny in a house of its own: where the exits of the game stand in a house of house.hpp and
// where the things lie. Pure logic, no engine and no UI. The game side is features_homes.inl, the tab is ui_homes.inl.
#pragma once
#include <mutex>
#include <string>
#include <vector>
#include "house.hpp"

namespace homes {
using world::P3;

// ---- the exits
struct Want { bool door = true, car = true, hatch = true, panel = true; };       // panel: the difficulty has the switch of the extreme lock
struct Site { int cell = -1; P3 d; };                       // d: what has to be added to a place of the level to get a place relative to the house
struct Home { house::Plan plan; Site door, panel, fuse, garage, hatch; };      // garage.cell: the cell of the house its door is in
// Puts the exits into the house; the garage is added to it. False: why says what there is no room for.
bool Fit(const house::Plan& p, const Want& w, uint32_t seed, Home& out, std::string& why);
// The house of these settings: the menu shows it, the game builds it. look: house::Look + 1, 0: as the map has it.
struct Options { int map = 1, size = 1, look = 0; Want want; };
bool Compose(const Options& o, uint32_t seed, Home& out, std::string& why);
inline constexpr int kGarageW = 3, kGarageH = 2, kGarageRoom = 40;

// ---- the things
struct Spot { P3 p; int cell = 0; float room = 1.f, dist = 0.f; };        // p: the surface; room: half of the longest thing that fits; dist: from the start, 0..1
std::vector<Spot> Spots(const Home& h);
enum Spread { SP_Any, SP_Apart, SP_Far, SP_Count };
// One spot for each thing (its half length), never the same twice; -1: there are no more.
std::vector<int> Choose(const std::vector<Spot>& s, const std::vector<float>& size, int spread, uint32_t seed);

struct ItemDef { const char* key; const char* object; const char* parent; };     // key: kGameItems; object: how its name in the level begins
extern const ItemDef kItems[];
extern const int kItemCount;
extern const int kNeededCount;                              // the first ones are needed for an exit, the others only take time
// What has to be found. el, version, diff: the settings of the game that decide which locks the front door has.
std::vector<int> Needs(bool door, bool car, bool lair, bool hatch, int el, int version, int diff);
bool DoorPanel(int el, int version, int diff);              // the front door has the extreme lock
int SpiderKey();                                            // its index in kItems

// ---- what the interface sees
enum MarkKind { MK_Door, MK_Panel, MK_Fuse, MK_Car, MK_Hatch, MK_Count };
extern const char* const kMarkNames[MK_Count];
struct Mark { int kind = 0, cell = -1; P3 p; };             // p: in the world
struct Shared {
    std::mutex m;
    bool on = false, building = false, lair = false, hidden = false;
    std::vector<Mark> marks;
    P3 foe[2]; bool foeOn[2] = {};
    int found = 0, total = 0;                               // needed things
    std::string hint; float hold = 0;                       // what the key does here, how long it has been held, 0..1
};
extern Shared g_home;
} // namespace homes
