// ZenClient - houses of its own: the plan, the generator, the text of a map and the boxes it is built from.
// Pure logic, no engine and no UI. The game side is features_house.inl, the editor is ui_nights.inl.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "world.hpp"

namespace house {
using world::P3;

inline constexpr int kMostW = 16, kMostH = 12, kMostRooms = 26;
inline constexpr float kCell = 6.f, kTall = 7.f, kThick = 0.4f, kDoorW = 3.6f, kDoorH = 5.4f;      // units of the game

enum Edge : uint8_t { E_Wall, E_Open, E_Door };
enum Prop : uint8_t { PR_None, PR_Crate, PR_Shelf, PR_Table, PR_Pillar, PR_Hide, PR_Count };
extern const char* const kPropNames[PR_Count];
enum Look { LK_Home, LK_Ward, LK_Cellar, LK_Attic, LK_Count };
extern const char* const kLookNames[LK_Count];

inline constexpr int kDx[4] = {1, 0, -1, 0}, kDz[4] = {0, 1, 0, -1};                                // 0 +x, 1 +z, 2 -x, 3 -z

struct Cell {
    int8_t room = -1;               // -1: nothing here
    uint8_t e = E_Wall, n = E_Wall; // the borders to +x and to +z
    uint8_t prop = PR_None;
    int8_t stair = -1;              // direction upwards; floor 0: the steps, floor 1: the hole above them
};
struct Plan {
    std::string name;
    int w = 0, h = 0, f = 1, look = LK_Home;
    std::vector<Cell> c;
    int start = -1, exit = -1;      // cells
    int gate = -1, pit = -1;        // made by homes::Fit, not part of a map file. gate: this cell and the next one to +z have a wide opening to +x; pit: a hole in the floor
    void Size(int W, int H, int F) { w = W; h = H; f = F; c.assign(W * H * F, Cell()); start = exit = gate = pit = -1; }
    int At(int x, int z, int fl = 0) const { return x < 0 || z < 0 || fl < 0 || x >= w || z >= h || fl >= f ? -1 : (fl * h + z) * w + x; }
    int X(int i) const { return i % w; }
    int Z(int i) const { return i / w % h; }
    int F(int i) const { return i / (w * h); }
    int Next(int i, int dir) const { return At(X(i) + kDx[dir], Z(i) + kDz[dir], F(i)); }
    int Border(int i, int dir) const;             // Edge; the edge of the house and of an empty cell is a wall
    void SetBorder(int i, int dir, int v);
    bool Room(int i) const { return i >= 0 && i < (int)c.size() && c[i].room >= 0; }
    bool Walk(int i) const { return Room(i) && !(F(i) == 1 && c[i].stair >= 0); }
    std::vector<int> From(int i) const;           // where one can go from this cell, stairs included
    std::vector<int> Steps(int from) const;       // cells to walk to every cell, -1: no way
    P3 Mid(int i) const { return {X(i) * kCell + kCell * 0.5f, F(i) * kTall, Z(i) * kCell + kCell * 0.5f}; }
    P3 Spot(int i) const;                         // the middle or, with furniture there, the free part of the cell
    int CellAt(P3 p) const;                       // p: relative to the house, -1: outside
};

bool Check(const Plan& p, std::string& why);      // why: what is wrong, for the player
std::string Text(const Plan& p);
bool Parse(const std::string& text, Plan& p, std::string* why = nullptr);

// ---- for the editor
bool PutStair(Plan& p, int x, int z, int d);      // two cells of steps from (x, z) upwards in the direction d; false: they do not fit
bool StairWhole(const Plan& p, int i);            // a cell of the lower floor: its steps lead somewhere
void DropStair(Plan& p, int i);
bool StairEnd(const Plan& p, int i);              // where the steps begin or end: has to stay free
void SetRoom(Plan& p, int i, int room);           // -1: takes the cell away; walls to the other rooms
int Corner(const Plan& p, int i);                 // where the furniture of a cell stands: bit 0 +x, bit 1 +z

// ---- ready maps and the generator
enum MapId { MP_Granny, MP_Any, MP_Random, MP_Manor, MP_Ward, MP_Cellar, MP_Maze, MP_Own, MP_Count = MP_Own + 5 };   // Granny: the level itself
extern const char* const kMapNames[MP_Count];
extern const char* const kMapNotes[MP_Own + 1];
const char* ReadyText(int map);                   // MP_Manor..MP_Cellar
Plan Generate(uint32_t seed, int size, int look); // size 0..4
Plan Maze(uint32_t seed, int size);
bool Make(int map, uint32_t seed, int size, Plan& out, std::string& why);      // any of them, own maps are read from the disk
std::string OwnPath(int slot);                    // 0..4

// ---- what it is built from
enum Mat { MT_Floor, MT_Wall, MT_Ceil, MT_Trim, MT_Wood, MT_Count };
struct Box { P3 c, half; int8_t top, side, bottom; int chunk = 0; bool floor = false, solid = true; int slope = -1; };      // slope: steps, the way up
struct Mesh { std::vector<P3> v; std::vector<float> uv; std::vector<int> t; };
struct Part { int chunk = 0, mat = 0; Mesh m; };
struct Build {
    std::vector<Box> boxes;
    std::vector<P3> lights, hides;                // hides: the middles of the wardrobes
};
inline constexpr float kHideR = 1.25f;
inline constexpr float kPitX = 0.70f, kPitZ = 0.80f, kPitDeep = 5.f;                      // half of the hole; the shaft under it
inline constexpr float kGateLo = 2.f, kGateHi = 8.f, kGateTall = 4.85f;                   // of the two cells of the gate, 12 long
Build Boxes(const Plan& p);
std::vector<Part> Meshes(const Build& b);         // one per room and material
void SlopeRot(int dir, float q[4]);               // the rotation of the steps
P3 Turn(const float q[4], P3 v);

// ---- things that lie in a house
enum Shape { SH_Soul, SH_Coins, SH_Candle, SH_Cup, SH_Vase, SH_Picture, SH_Figure, SH_Gem, SH_Chest, SH_Can, SH_Gate, SH_Engine,
             SH_DoorLeaf, SH_DoorMotor, SH_PanelBox, SH_FuseBox, SH_Ladder, SH_Tunnel, SH_Count };      // the last ones: parts of the exits (features_homes.inl)
Mesh ShapeMesh(int shape);

// Random numbers that are the same everywhere.
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed * 2654435761u ^ 0x9E3779B9u) { if (!s) s = 1; Next(); Next(); }
    uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int Int(int n) { return n > 0 ? (int)(Next() % (uint32_t)n) : 0; }
    float F() { return (Next() >> 8) / 16777216.f; }
    bool Chance(float k) { return F() < k; }
};
} // namespace house
