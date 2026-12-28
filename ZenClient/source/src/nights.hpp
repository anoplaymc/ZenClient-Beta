// ZenClient - the long modes: nights one after another, upgrades, a shop, souls that stay between the runs.
// Pure logic, no engine and no UI. The game side is features_nights.inl, everything drawn is ui_nights.inl.
#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include "house.hpp"

namespace nights {
using world::P3;

enum Kind { K_Curse, K_Thief, K_Dawn, K_Count };

// ---- what makes the player stronger, for the length of a run
enum Boon { B_Speed, B_Reach, B_Sense, B_Ward, B_Stun, B_Dash, B_Calm, B_Heart, B_Greed, B_Slow, B_Compass, B_Bag, B_Lamp, B_Gun, B_Count };
struct BoonDef { const char* name; const char* desc; int most; int price; unsigned kinds; int icon; };      // kinds: bits of Kind; price: in the shop, 0: not sold
extern const BoonDef kBoons[B_Count];

// ---- what makes a night different
enum Curse { C_Dark, C_Fast, C_Pair, C_Blind, C_Big, C_Hunt, C_Rich, C_Calm, C_Count };
struct CurseDef { const char* name; const char* desc; bool good; };
extern const CurseDef kCurses[C_Count];

// ---- what is bought for souls and stays for good
enum Perk { P_Life, P_Choice, P_Reroll, P_Start, P_Purse, P_Ward, P_Souls, P_Map, P_Stun, P_Speed, P_Count };
struct PerkDef { const char* name; const char* desc; int most; int price[5]; };
extern const PerkDef kPerks[P_Count];

enum Deed { D_Night5, D_Night10, D_Night20, D_Boss, D_Clean, D_Rich, D_Quota3, D_Quota6, D_Dawn3, D_Dawn7, D_Souls, D_Boons, D_Count };
struct DeedDef { const char* name; const char* desc; int souls; };
extern const DeedDef kDeeds[D_Count];

struct Meta {
    int souls = 0, total = 0;       // now, ever
    int perk[P_Count] = {};
    unsigned deeds = 0;
    int best[K_Count] = {}, runs[K_Count] = {};      // Curse and Dawn: nights, Thief: contracts
    int money = 0;                  // the most brought out in one night
    int Price(int p) const { return p >= 0 && p < P_Count && perk[p] < kPerks[p].most ? kPerks[p].price[perk[p]] : 0; }
    bool Buy(int p);
};

enum State { ST_None, ST_Play, ST_Pick, ST_Shop, ST_Over };
struct Run {
    int kind = 0, state = ST_None, night = 1;
    uint32_t seed = 1;
    int lives = 0, money = 0, bank = 0, contract = 0, day = 0;      // bank: brought out in this contract; day: 0..2 of it
    int boon[B_Count] = {};
    int offer[6] = {-1, -1, -1, -1, -1, -1}, picks = 0, rerolls = 0;
    int souls = 0, deaths = 0, taken = 0;                           // earned in this run
    bool cheated = false;
    int map = 0;                                                    // house::MapId chosen for the run
    bool Live() const { return state != ST_None && state != ST_Over; }
};

struct Options { int lives = 3, level = 1, size = 1, map = house::MP_Any; float length = 1.f; bool curses = true; };

// Everything a night is made of: decided by the run alone, so a night that is started again is the same one.
struct Rules {
    int level = 1;                  // difficulty of the enemies, 0..5
    int need = 3;                   // souls to find
    float granny = 10, grandpa = -1;                                // seconds until they come, -1: does not
    unsigned curses = 0;
    int size = 1; uint32_t seed = 1; int map = 0;
    float reward = 1, length = 240, drain = 1, anger = 360;         // drain: per cent of light a second; anger: the thief has to be gone
    float slow = 1;                                                 // speed of the enemies
    bool boss = false;
    bool Has(int c) const { return curses >> c & 1; }
};
Rules RulesOf(const Run& r, const Options& o);
int Quota(int contract);
inline constexpr int kContractDays = 3, kMostExtra = 10;            // extra souls that are paid for

void Begin(Run& r, int kind, const Meta& m, const Options& o, uint32_t seed);
int Count(const Run& r, const Meta& m, int boon);                   // with what the perks add
float Speed(const Run& r, const Meta& m);
float Capacity(const Run& r);
int LivesOf(const Meta& m, const Options& o);

// The end of a night: rewards, the next state, deeds. Returns what to tell.
struct Outcome { bool won = false; int souls = 0, money = 0; std::vector<int> deeds; bool record = false; bool over = false; bool paid = false; int quota = 0; };
Outcome EndNight(Run& r, Meta& m, const Options& o, bool won, int loot, bool hurt);      // loot: Thief: money, Curse: souls above the need
bool Pick(Run& r, const Meta& m, int slot);                         // one of the offers, or for money in the shop
bool Reroll(Run& r, const Meta& m);
bool Skip(Run& r);                                                  // on to the next night
int PriceOf(const Run& r, int boon);

std::string Text(const Meta& m, const Run* runs);                   // K_Count of them
bool Parse(const std::string& t, Meta& m, Run* runs);               // damaged lines are left out
std::string Path();

// ------------------------------------------------------------------ one night, moment by moment
enum ThingKind { TH_Soul, TH_Loot, TH_Can };
struct LootDef { const char* name; int value, weight, shape; };
extern const LootDef kLoot[];
extern const int kLootCount;
struct Thing { P3 p; int kind = 0, loot = 0; bool taken = false; int id = 0; float left = 0; };      // left: seconds until a soul goes to another place

struct FoeIn { bool alive = false, chasing = false; P3 p; float reach = 2.5f; };
struct Input {
    float dt = 0;
    P3 me; bool dead = false, stun = false, dash = false, use = false, hiding = false;    // hiding: in a hiding place of the game itself; stun, dash: pressed now; use: held
    FoeIn foe[2];                                                   // Granny, Grandpa
};
enum Event { EV_Taken, EV_New, EV_Ward, EV_Stun, EV_StunOff, EV_Open, EV_LightOff, EV_LightOn, EV_Bank, EV_Won, EV_Lost, EV_Anger, EV_Foe, EV_Hour, EV_Moved, EV_Gone };
struct Happened { int what = 0, i = 0; };

struct Places { P3 start, exit, engine; std::vector<P3> spots, hides; std::vector<float> dist, room; };   // dist: from the start, 0..1; room: how far from the spot the floor is free
Places PlacesOf(const house::Plan& p, const house::Build& b, P3 at);

class Night {
public:
    void Begin(const Run& r, const Meta& m, const Options& o, const Places& where, uint32_t luck = 0);      // luck: the house is decided by the run, the places of the things by this
    std::vector<Happened> Step(const Input& in);
    void Died();                                                    // the player was caught
    void Back();                                                    // and stands at the start again
    // ---- state, for the HUD as well
    Rules rules; Places at; int kind = 0;
    std::vector<Thing> things;
    float clock = 0, light = 100, stunT = 0, dashT = 0, dashWait = 0, leaveT = 0, safeT = 0, blindT = 0;
    int got = 0, wards = 0, stuns = 0, cans = 0, carried = 0, weight = 0, banked = 0, capacity = 12;
    bool open = false, over = false, won = false, hidden = false, angry = false, hurt = false, dead = false, dark = false;
    bool out[2] = {};                                               // the enemy is in the house
    float speed = 1, reach = 1.6f, sense = 0, foeSpeed = 1;
    bool compass = false, roam = false;                             // roam: things that nobody takes for two minutes turn up elsewhere (a house with locked doors)
    bool Hunts() const;                                             // the enemies know where the player is
    float Moves() const;                                            // speed of the player right now
    bool Near(P3 a, P3 b, float r) const;
private:
    P3 Free();
    void Soul(P3 me);                                               // one more, anywhere in the house
    house::Rng rng{1};
    float canT = 0, soulT = 0, huntT = 0, stillT = 0, chaseT = 0, roamT = 0; int next = 1, hour = 0, dashes = 0;
};

// ------------------------------------------------------------------ what the interface sees
struct View {
    bool on = false, building = false;                              // on: one of these modes is being played
    Run run; Rules rules; Outcome last; Meta meta; Run saved[K_Count];
    bool fight = false;                                             // the night is going on
    std::vector<Thing> things; P3 exit, engine; bool open = false, hidden = false, angry = false, dead = false, dark = false;
    float clock = 0, light = 100, stunT = 0, dashT = 0, dashWait = 0, leaveT = 0, titleT = 0;
    int got = 0, wards = 0, stuns = 0, cans = 0, carried = 0, weight = 0, banked = 0, capacity = 0, lives = 0;
    float sense = 0, msgT = 0; bool compass = false, out[2] = {}; float wait[2] = {}; std::string msg;
    P3 me; float yaw = 0; P3 foe[2]; bool foeOn[2] = {};
};
struct Shared {
    std::mutex m;
    View v;
    house::Plan plan; P3 origin; int planRev = 0;                   // the house the player is in, any mode
    bool away = false;
    std::vector<uint8_t> seen;                                      // cells the player has been in
};
extern Shared g_nights;

enum Act { NT_Pick, NT_Reroll, NT_Next, NT_Perk, NT_Drop, NT_Refresh };       // Drop: gives up a saved run
} // namespace nights
