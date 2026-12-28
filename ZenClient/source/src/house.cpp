// ZenClient - houses of its own (see house.hpp).
#include "house.hpp"
#include "state.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <set>

namespace house {
const char* const kPropNames[PR_Count] = {"Пусто", "Ящик", "Стеллаж", "Стол", "Столб", "Шкаф-укрытие"};
const char* const kLookNames[LK_Count] = {"Жилой дом", "Лечебница", "Подвал", "Чердак"};
const char* const kMapNames[MP_Count] = {"Дом Гренни", "Каждый раз другая", "Случайный дом", "Особняк", "Лечебница", "Бункер", "Лабиринт",
                                         "Моя карта 1", "Моя карта 2", "Моя карта 3", "Моя карта 4", "Моя карта 5"};
const char* const kMapNotes[MP_Own + 1] = {
    "Обычный дом игры, без перестройки.",
    "Каждую ночь новое место: случайные дома, готовые карты и лабиринты вперемешку.",
    "Комнаты, двери и лестницы расставляются заново при каждом запуске.",
    "Два этажа, большой зал, библиотека и спальни вокруг галереи.",
    "Длинный коридор и палаты по бокам: видно далеко, прятаться надо в палатах.",
    "Тесные кольцевые проходы: из любого места есть второй выход.",
    "Стены без комнат, каждый раз новые. Мало дверей, много тупиков.",
    "Карта, которую вы нарисовали в редакторе."};

// ------------------------------------------------------------------ the plan
int Plan::Border(int i, int dir) const {
    const int j = Next(i, dir);
    if (!Room(i) || !Room(j)) return E_Wall;
    return dir == 0 ? c[i].e : dir == 1 ? c[i].n : dir == 2 ? c[j].e : c[j].n;
}
void Plan::SetBorder(int i, int dir, int v) {
    const int j = Next(i, dir);
    if (i < 0 || j < 0) return;
    (dir == 0 ? c[i].e : dir == 1 ? c[i].n : dir == 2 ? c[j].e : c[j].n) = (uint8_t)v;
}
std::vector<int> Plan::From(int i) const {
    std::vector<int> r;
    if (!Walk(i)) return r;
    for (int d = 0; d < 4; ++d) if (const int j = Next(i, d); Border(i, d) != E_Wall && Walk(j)) r.push_back(j);
    // the upper end of the steps opens to the floor above
    const int up = w * h;
    if (f > 1 && F(i) == 0 && c[i].stair >= 0) {
        const int d = c[i].stair, j = Next(i, d);
        if (j < 0 || c[j].stair != d) if (const int k = At(X(i) + kDx[d], Z(i) + kDz[d], 1); Walk(k)) r.push_back(k);
    }
    if (f > 1 && F(i) == 1) for (int d = 0; d < 4; ++d) {
        const int j = Next(i, d);                                       // a hole next to it whose steps end here
        if (j >= 0 && c[j].stair == (d + 2) % 4) r.push_back(j - up);
    }
    return r;
}
std::vector<int> Plan::Steps(int from) const {
    std::vector<int> d(c.size(), -1);
    if (!Walk(from)) return d;
    std::deque<int> q{from}; d[from] = 0;
    while (!q.empty()) { const int i = q.front(); q.pop_front(); for (int j : From(i)) if (d[j] < 0) { d[j] = d[i] + 1; q.push_back(j); } }
    return d;
}
// The corner where furniture stands: the one with the most walls.
int Corner(const Plan& p, int i) {
    int best = -1, most = -1;
    for (int k = 0; k < 4; ++k) {
        const int a = p.Border(i, k & 1 ? 0 : 2), b = p.Border(i, k & 2 ? 1 : 3);
        const int s = (a == E_Wall ? 2 : a == E_Open ? 1 : 0) + (b == E_Wall ? 2 : b == E_Open ? 1 : 0);
        if (s > most) { most = s; best = k; }
    }
    return best;
}
P3 Plan::Spot(int i) const {
    P3 m = Mid(i);
    if (c[i].prop == PR_Pillar) { m.x -= 1.45f; m.z -= 1.45f; return m; }
    if (c[i].prop == PR_None) return m;
    const int k = Corner(*this, i);
    m.x += k & 1 ? -1.2f : 1.2f; m.z += k & 2 ? -1.2f : 1.2f;
    return m;
}
int Plan::CellAt(P3 p) const {
    if (p.x < 0 || p.z < 0 || p.y < -2) return -1;
    const int i = At((int)(p.x / kCell), (int)(p.z / kCell), p.y > kTall - 1.5f && f > 1 ? 1 : 0);
    return i >= w * h && c[i].stair >= 0 ? i - w * h : i;      // the upper part of the steps
}

// Every flight of steps has a way in below and a way out above.
static bool StairsGood(const Plan& p) {
    const int up = p.w * p.h;
    for (int i = 0; i < up; ++i) {
        const int d = p.c[i].stair; if (d < 0) continue;
        const int back = p.Next(i, (d + 2) % 4); if (back >= 0 && p.c[back].stair == d) continue;
        const int b = p.Next(i, d), out = b < 0 || p.f < 2 ? -1 : p.Next(b + up, d);
        if (b < 0 || out < 0 || p.c[b].stair != d || p.c[i + up].stair != d || p.c[b + up].stair != d || p.c[out - up].stair == d) return false;
        if (!p.Walk(back) || p.c[back].stair >= 0 || p.Border(i, (d + 2) % 4) != E_Open || p.Border(i, d) != E_Open || !p.Walk(out) || p.Border(b + up, d) != E_Open) return false;
    }
    return true;
}
bool Check(const Plan& p, std::string& why) {
    auto no = [&](const char* t) { why = t; return false; };
    if (p.w < 3 || p.h < 3 || p.w > kMostW || p.h > kMostH || p.f < 1 || p.f > 2 || (int)p.c.size() != p.w * p.h * p.f) return no("Неверный размер карты");
    if (!p.Walk(p.start)) return no("Поставьте место, где вы появляетесь");
    if (!p.Walk(p.exit)) return no("Поставьте выход");
    if (p.start == p.exit) return no("Вход и выход стоят в одной клетке");
    if (p.c[p.start].stair >= 0 || p.c[p.exit].stair >= 0) return no("Вход и выход нельзя ставить на лестницу");
    const std::vector<int> d = p.Steps(p.start);
    if (d[p.exit] < 0) return no("До выхода нельзя дойти: добавьте дверь или проём");
    int free = 0; for (int i = 0; i < (int)d.size(); ++i) free += d[i] > 0;
    if (free < 11) return no("Слишком тесно: нужно хотя бы 12 клеток, до которых можно дойти");
    if (!StairsGood(p)) return no("Лестница ведёт в никуда");
    why.clear();
    return true;
}

// ------------------------------------------------------------------ the text of a map
std::string Text(const Plan& p) {
    std::string t = "ZenMap 1\nname=" + p.name + "\n"; char b[64];
    snprintf(b, sizeof b, "size=%d,%d,%d\nlook=%d\n", p.w, p.h, p.f, p.look); t += b;
    for (int z = 0; z < p.h * p.f; ++z) { t += "row="; for (int x = 0; x < p.w; ++x) { const int r = p.c[z * p.w + x].room; t += r < 0 ? '.' : (char)('A' + r); } t += '\n'; }
    for (int i = 0; i < (int)p.c.size(); ++i) for (int d = 0; d < 2; ++d) {
        const int j = p.Next(i, d);
        if (!p.Room(i) || !p.Room(j)) continue;
        const int v = p.Border(i, d), usual = p.c[i].room == p.c[j].room ? E_Open : E_Wall;
        if (v != usual) { snprintf(b, sizeof b, "%s=%d,%d,%d,%c\n", v == E_Door ? "door" : v == E_Open ? "open" : "wall", p.X(i), p.Z(i), p.F(i), d ? 'n' : 'e'); t += b; }
    }
    for (int i = 0; i < (int)p.c.size(); ++i) if (p.c[i].prop) { snprintf(b, sizeof b, "prop=%d,%d,%d,%d\n", p.X(i), p.Z(i), p.F(i), p.c[i].prop); t += b; }
    for (int i = 0; i < p.w * p.h; ++i) if (const int d = p.c[i].stair; d >= 0) {      // once, at the lower end
        const int back = p.Next(i, (d + 2) % 4);
        if (back < 0 || p.c[back].stair != d) { snprintf(b, sizeof b, "stair=%d,%d,%d\n", p.X(i), p.Z(i), d); t += b; }
    }
    if (p.start >= 0) { snprintf(b, sizeof b, "start=%d,%d,%d\n", p.X(p.start), p.Z(p.start), p.F(p.start)); t += b; }
    if (p.exit >= 0) { snprintf(b, sizeof b, "exit=%d,%d,%d\n", p.X(p.exit), p.Z(p.exit), p.F(p.exit)); t += b; }
    return t;
}

// Two cells of steps from (x, z) in the direction d; false: they do not fit.
bool PutStair(Plan& was, int x, int z, int d) {
    Plan p = was;
    if (p.f < 2 || d < 0 || d > 3) return false;
    const int a = p.At(x, z, 0), b = p.At(x + kDx[d], z + kDz[d], 0), in = p.At(x - kDx[d], z - kDz[d], 0), up = p.w * p.h;
    const int out = p.At(x + 2 * kDx[d], z + 2 * kDz[d], 1);
    if (!p.Room(a) || !p.Room(b) || !p.Room(in) || !p.Room(a + up) || !p.Room(b + up) || !p.Room(out)) return false;
    if (p.c[a].stair >= 0 || p.c[b].stair >= 0 || p.c[in].stair >= 0 || p.c[out].stair >= 0 || p.c[out - up].stair == d) return false;
    for (int i : {a, b}) for (int k = 0; k < 4; ++k) { p.SetBorder(i, k, E_Wall); p.SetBorder(i + up, k, E_Wall); }
    p.SetBorder(in, d, E_Open); p.SetBorder(a, d, E_Open); p.SetBorder(a + up, d, E_Open); p.SetBorder(b + up, d, E_Open);
    for (int i : {a, b}) { p.c[i].stair = p.c[i + up].stair = (int8_t)d; p.c[i].prop = p.c[i + up].prop = PR_None; }
    p.c[in].prop = p.c[out].prop = PR_None;
    if (!StairsGood(p)) return false;          // it would cut another flight off
    was = std::move(p);
    return true;
}
static void UsualBorder(Plan& p, int i, int d) { const int j = p.Next(i, d); if (p.Room(i) && p.Room(j)) p.SetBorder(i, d, p.c[i].room == p.c[j].room ? E_Open : E_Wall); }
static int StairLow(const Plan& p, int i) {       // the lower one of the two cells
    const int d = p.c[i].stair, back = p.Next(i, (d + 2) % 4);
    return back >= 0 && p.c[back].stair == d ? back : i;
}
bool StairWhole(const Plan& p, int i) {
    if (i < 0 || i >= p.w * p.h || p.c[i].stair < 0) return true;
    const int a = StairLow(p, i), d = p.c[a].stair, up = p.w * p.h, in = p.Next(a, (d + 2) % 4), b = p.Next(a, d), out = b < 0 || p.f < 2 ? -1 : p.Next(b + up, d);
    return b >= 0 && out >= 0 && p.c[b].stair == d && p.Walk(in) && p.Walk(out) && p.c[a + up].stair == d && p.c[b + up].stair == d;
}
// Closed at the sides, open at both ends: put right again after the cells around have changed.
static void StairSides(Plan& p) {
    const int up = p.w * p.h; if (p.f < 2) return;
    for (int i = 0; i < up; ++i) if (p.c[i].stair >= 0) for (int k = 0; k < 4; ++k) { p.SetBorder(i, k, E_Wall); p.SetBorder(i + up, k, E_Wall); }
    for (int a = 0; a < up; ++a) if (const int d = p.c[a].stair; d >= 0 && StairLow(p, a) == a) {
        const int b = p.Next(a, d); p.SetBorder(a, (d + 2) % 4, E_Open); p.SetBorder(a, d, E_Open); p.SetBorder(a + up, d, E_Open);
        if (b >= 0) p.SetBorder(b + up, d, E_Open);
    }
}
bool StairEnd(const Plan& p, int i) {
    const int up = p.w * p.h; if (p.f < 2) return false;
    for (int a = 0; a < up; ++a) if (const int d = p.c[a].stair; d >= 0 && StairLow(p, a) == a) { const int b = p.Next(a, d); if (i == p.Next(a, (d + 2) % 4) || (b >= 0 && i == p.Next(b + up, d))) return true; }
    return false;
}
void DropStair(Plan& p, int i) {
    const int up = p.w * p.h; if (up) i %= up;
    if (i < 0 || i >= up || p.c[i].stair < 0) return;
    const int a = StairLow(p, i), d = p.c[a].stair, b = p.Next(a, d);
    for (int k : {a, b}) if (k >= 0 && p.c[k].stair == d) for (int f = 0; f < p.f; ++f) { p.c[k + f * up].stair = -1; for (int q = 0; q < 4; ++q) UsualBorder(p, k + f * up, q); }
    StairSides(p);
}
void SetRoom(Plan& p, int i, int room) {
    if (i < 0 || i >= (int)p.c.size() || room >= kMostRooms) return;
    const int up = p.w * p.h;
    if (p.c[i].stair >= 0) DropStair(p, i);
    p.c[i].room = (int8_t)std::max(room, -1);
    for (int d = 0; d < 4; ++d) UsualBorder(p, i, d);
    if (room < 0) { p.c[i] = Cell(); if (p.start == i) p.start = -1; if (p.exit == i) p.exit = -1; }
    for (int k = 0; k < up; ++k) if (p.c[k].stair >= 0 && !StairWhole(p, k)) DropStair(p, k);
    StairSides(p);
}
bool Parse(const std::string& text, Plan& p, std::string* why) {
    p = Plan();
    auto no = [&](const char* t) { if (why) *why = t; p = Plan(); return false; };
    if (text.rfind("ZenMap 1", 0) != 0) return no("Это не карта ZenClient");
    std::vector<std::string> rows; std::vector<std::array<int, 5>> marks;       // kind, x, z, f, value
    int W = 0, H = 0, F = 1;
    size_t at = 0;
    while (at < text.size()) {
        size_t e = text.find('\n', at); if (e == std::string::npos) e = text.size();
        std::string l = text.substr(at, e - at); at = e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        const size_t q = l.find('='); if (q == std::string::npos) continue;
        const std::string k = l.substr(0, q), v = l.substr(q + 1);
        int a = -1, b = -1, c = -1, d = -1; char ch = 0;
        if (k == "name") p.name = v.substr(0, 60);
        else if (k == "look") p.look = std::clamp(atoi(v.c_str()), 0, LK_Count - 1);
        else if (k == "size") { if (sscanf(v.c_str(), "%d,%d,%d", &W, &H, &F) < 2) return no("Неверный размер карты"); }
        else if (k == "row") { if (rows.size() < 64) rows.push_back(v); }
        else if (k == "door" || k == "open" || k == "wall") { if (sscanf(v.c_str(), "%d,%d,%d,%c", &a, &b, &c, &ch) == 4) marks.push_back({ch == 'n' ? 1 : 0, a, b, c, k == "door" ? E_Door : k == "open" ? E_Open : E_Wall}); }
        else if (k == "prop") { if (sscanf(v.c_str(), "%d,%d,%d,%d", &a, &b, &c, &d) == 4 && d > 0 && d < PR_Count) marks.push_back({2, a, b, c, d}); }
        else if (k == "stair") { if (sscanf(v.c_str(), "%d,%d,%d", &a, &b, &d) == 3) marks.push_back({3, a, b, 0, d}); }
        else if (k == "start" || k == "exit") { if (sscanf(v.c_str(), "%d,%d,%d", &a, &b, &c) == 3) marks.push_back({k == "start" ? 4 : 5, a, b, c, 0}); }
        if (marks.size() > 4000) return no("Карта повреждена");
    }
    if (W < 3 || H < 3 || W > kMostW || H > kMostH || F < 1 || F > 2 || (int)rows.size() < H * F) return no("Неверный размер карты");
    const std::string name = p.name; const int look = p.look;
    p.Size(W, H, F); p.name = name; p.look = look;
    for (int z = 0; z < H * F; ++z) for (int x = 0; x < W && x < (int)rows[z].size(); ++x) if (const char r = rows[z][x]; r >= 'A' && r < 'A' + kMostRooms) p.c[z * W + x].room = (int8_t)(r - 'A');
    for (int i = 0; i < (int)p.c.size(); ++i) for (int d = 0; d < 2; ++d) if (const int j = p.Next(i, d); p.Room(i) && p.Room(j)) p.SetBorder(i, d, p.c[i].room == p.c[j].room ? E_Open : E_Wall);
    for (auto& m : marks) if (const int i = p.At(m[1], m[2], m[3]); m[0] < 2 && i >= 0) p.SetBorder(i, m[0], m[4]);
    for (auto& m : marks) if (const int i = p.At(m[1], m[2], m[3]); m[0] == 2 && p.Room(i)) p.c[i].prop = (uint8_t)m[4];
    for (auto& m : marks) if (m[0] == 3) PutStair(p, m[1], m[2], m[4]);
    for (auto& m : marks) if (m[0] >= 4) (m[0] == 4 ? p.start : p.exit) = p.At(m[1], m[2], m[3]);
    return true;
}

// ------------------------------------------------------------------ ready maps
static const char* const kManor =
"ZenMap 1\nname=Особняк\nsize=11,8,2\nlook=0\n"
"row=AAABBBBBCCC\nrow=AAABBBBBCCC\nrow=AAABBBBBCCC\nrow=DDDBBBBBEEE\nrow=DDDBBBBBEEE\nrow=FFGGGGGGGHH\nrow=FFGGGGGGGHH\nrow=FFGGGGGGGHH\n"
"row=JJJKKKKKLLL\nrow=JJJKKKKKLLL\nrow=JJJKKKKKLLL\nrow=MMMKKKKKNNN\nrow=MMMKKKKKNNN\nrow=OOPPPPPPPQQ\nrow=OOPPPPPPPQQ\nrow=OOPPPPPPPQQ\n"
"door=2,1,0,e\ndoor=7,1,0,e\ndoor=2,3,0,e\ndoor=7,4,0,e\ndoor=1,2,0,n\ndoor=9,2,0,n\ndoor=0,4,0,n\ndoor=9,4,0,n\ndoor=1,6,0,e\ndoor=8,6,0,e\nopen=5,4,0,n\ndoor=3,4,0,n\n"
"door=2,1,1,e\ndoor=7,1,1,e\ndoor=2,4,1,e\ndoor=7,3,1,e\ndoor=1,2,1,n\ndoor=9,2,1,n\ndoor=1,4,1,n\ndoor=9,4,1,n\ndoor=1,7,1,e\ndoor=8,7,1,e\ndoor=6,4,1,n\ndoor=4,4,1,n\n"
"stair=4,2,3\nstair=7,6,2\n"
"prop=0,0,0,2\nprop=2,2,0,5\nprop=10,0,0,2\nprop=8,2,0,1\nprop=0,3,0,1\nprop=10,3,0,5\nprop=0,7,0,5\nprop=10,7,0,2\nprop=3,0,0,4\nprop=7,0,0,4\nprop=3,7,0,3\nprop=8,5,0,1\n"
"prop=0,0,1,5\nprop=2,0,1,1\nprop=10,0,1,3\nprop=10,2,1,5\nprop=0,4,1,2\nprop=10,4,1,1\nprop=0,7,1,3\nprop=10,7,1,5\nprop=7,0,1,2\nprop=3,4,1,1\nprop=2,5,1,1\nprop=8,5,1,2\n"
"start=5,7,0\nexit=5,0,1\n";
static const char* const kWard =
"ZenMap 1\nname=Лечебница\nsize=14,7,1\nlook=1\n"
"row=AABBCCDDEEFFGG\nrow=AABBCCDDEEFFGG\nrow=HHHHHHHHHHHHHH\nrow=IIJJJKHHKLLLMM\nrow=NNNNNNNNNNNNNN\nrow=OOPPQQRRSSTTUU\nrow=OOPPQQRRSSTTUU\n"
"door=0,1,0,n\ndoor=3,1,0,n\ndoor=4,1,0,n\ndoor=7,1,0,n\ndoor=8,1,0,n\ndoor=11,1,0,n\ndoor=13,1,0,n\n"
"door=1,0,0,e\ndoor=5,0,0,e\ndoor=9,0,0,e\n"
"door=0,2,0,n\ndoor=0,3,0,n\ndoor=3,2,0,n\ndoor=2,3,0,n\ndoor=5,3,0,n\ndoor=8,2,0,n\ndoor=10,3,0,n\ndoor=11,2,0,n\ndoor=13,2,0,n\ndoor=13,3,0,n\nopen=6,3,0,n\nopen=7,3,0,n\n"
"door=1,4,0,n\ndoor=2,4,0,n\ndoor=5,4,0,n\ndoor=6,4,0,n\ndoor=9,4,0,n\ndoor=10,4,0,n\ndoor=12,4,0,n\ndoor=3,6,0,e\ndoor=7,6,0,e\ndoor=11,6,0,e\n"
"prop=1,1,0,5\nprop=2,0,0,3\nprop=5,1,0,1\nprop=6,0,0,5\nprop=9,1,0,2\nprop=10,0,0,3\nprop=12,0,0,5\nprop=4,3,0,2\nprop=9,3,0,1\n"
"prop=0,6,0,2\nprop=3,5,0,5\nprop=4,6,0,3\nprop=7,5,0,1\nprop=8,6,0,5\nprop=11,5,0,2\nprop=13,6,0,5\nprop=6,2,0,1\nprop=10,4,0,1\nprop=3,4,0,1\n"
"start=0,2,0\nexit=13,4,0\n";
static const char* const kCellar =
"ZenMap 1\nname=Бункер\nsize=11,9,1\nlook=2\n"
"row=AAAABBBCCCC\nrow=ADDDDBEEEEC\nrow=ADFFDBEGGEC\nrow=ADFFDBEGGEC\nrow=HHHHHHHHHHH\nrow=IJKKJLMNNMO\nrow=IJKKJLMNNMO\nrow=IJJJJLMMMMO\nrow=IIIILLLOOOO\n"
"door=0,1,0,e\ndoor=3,0,0,n\ndoor=4,2,0,e\ndoor=5,1,0,e\ndoor=7,0,0,n\ndoor=9,2,0,e\ndoor=3,0,0,e\ndoor=6,0,0,e\n"
"door=2,1,0,n\ndoor=3,3,0,e\ndoor=7,1,0,n\ndoor=6,3,0,e\n"
"door=0,3,0,n\ndoor=1,3,0,n\ndoor=3,3,0,n\nopen=5,3,0,n\ndoor=8,3,0,n\ndoor=9,3,0,n\ndoor=10,3,0,n\n"
"door=0,4,0,n\ndoor=2,4,0,n\ndoor=4,4,0,n\nopen=5,4,0,n\ndoor=6,4,0,n\ndoor=7,4,0,n\ndoor=10,4,0,n\n"
"door=0,6,0,e\ndoor=4,6,0,e\ndoor=5,7,0,e\ndoor=9,5,0,e\ndoor=2,6,0,n\ndoor=8,6,0,n\ndoor=2,7,0,n\ndoor=8,7,0,n\ndoor=3,8,0,e\ndoor=6,8,0,e\n"
"prop=0,0,0,1\nprop=10,0,0,2\nprop=2,3,0,5\nprop=8,2,0,5\nprop=1,1,0,1\nprop=9,1,0,1\nprop=0,8,0,2\nprop=10,8,0,1\nprop=3,5,0,5\nprop=7,6,0,5\nprop=1,7,0,1\nprop=9,7,0,2\nprop=2,4,0,4\nprop=8,4,0,4\nprop=5,8,0,3\n"
"start=5,0,0\nexit=5,7,0\n";
const char* ReadyText(int map) { return map == MP_Manor ? kManor : map == MP_Ward ? kWard : map == MP_Cellar ? kCellar : nullptr; }

// ------------------------------------------------------------------ the generator
struct Rect { int x, z, w, h; };
static void Split(Rng& r, Rect a, int most, std::vector<Rect>& out) {
    const bool wide = a.w > a.h || (a.w == a.h && r.Chance(0.5f));
    const int len = wide ? a.w : a.h;
    if (len < 4 || (a.w * a.h <= most && r.Chance(0.8f)) || (a.w * a.h <= most / 2)) { out.push_back(a); return; }
    const int k = 2 + r.Int(len - 3);
    if (wide) { Split(r, {a.x, a.z, k, a.h}, most, out); Split(r, {a.x + k, a.z, a.w - k, a.h}, most, out); }
    else { Split(r, {a.x, a.z, a.w, k}, most, out); Split(r, {a.x, a.z + k, a.w, a.h - k}, most, out); }
}
// Doors between the rooms of a floor: all of them connected, and some more for ways round.
static void Doors(Plan& p, Rng& r, int fl, float more) {
    std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> sides;      // two rooms -> borders
    std::set<int> rooms;
    for (int z = 0; z < p.h; ++z) for (int x = 0; x < p.w; ++x) {
        const int i = p.At(x, z, fl); if (!p.Room(i)) continue;
        rooms.insert(p.c[i].room);
        for (int d = 0; d < 2; ++d) if (const int j = p.Next(i, d); p.Room(j) && p.c[j].room != p.c[i].room) sides[{std::min(p.c[i].room, p.c[j].room), std::max(p.c[i].room, p.c[j].room)}].push_back({i, d});
    }
    std::vector<std::pair<int, int>> all; for (auto& [k, v] : sides) all.push_back(k);
    for (size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[r.Int((int)i)]);
    std::map<int, int> up; for (int k : rooms) up[k] = k;
    std::function<int(int)> top = [&](int k) { return up[k] == k ? k : up[k] = top(up[k]); };
    for (auto& k : all) {
        const int a = top(k.first), b = top(k.second);
        if (a == b && !r.Chance(more)) continue;
        up[a] = b;
        const auto& s = sides[k]; const auto [i, d] = s[r.Int((int)s.size())];
        p.SetBorder(i, d, s.size() > 3 && r.Chance(0.25f) ? E_Open : E_Door);
    }
}
static void Furnish(Plan& p, Rng& r, float much) {
    int hides = 0;
    for (int i = 0; i < (int)p.c.size(); ++i) {
        if (!p.Walk(i) || p.c[i].stair >= 0 || i == p.start || i == p.exit || p.c[i].prop) continue;
        bool step = false; for (int j : p.From(i)) step |= p.c[j].stair >= 0;
        if (step) continue;
        int walls = 0, doors = 0; for (int d = 0; d < 4; ++d) { walls += p.Border(i, d) == E_Wall; doors += p.Border(i, d) == E_Door; }
        const bool corner = (p.Border(i, 0) == E_Wall || p.Border(i, 2) == E_Wall) && (p.Border(i, 1) == E_Wall || p.Border(i, 3) == E_Wall);
        if (walls == 0) { if (r.Chance(much * 0.5f)) p.c[i].prop = PR_Pillar; continue; }
        if (!corner || doors > 1 || walls > 2) continue;
        if (!r.Chance(much)) continue;
        const int k = r.Int(10);
        p.c[i].prop = k < 3 ? PR_Crate : k < 5 ? PR_Shelf : k < 6 ? PR_Table : PR_Hide;
        hides += p.c[i].prop == PR_Hide;
    }
    for (int i = 0; i < (int)p.c.size() && hides < 3; ++i) if (p.c[i].prop == PR_Crate || p.c[i].prop == PR_Table) { p.c[i].prop = PR_Hide; ++hides; }
}
// The start and the exit are far from each other.
static void Ends(Plan& p, Rng& r) {
    std::vector<int> walk;
    for (int i = 0; i < p.w * p.h; ++i) if (p.Walk(i) && p.c[i].stair < 0) walk.push_back(i);
    if (walk.empty()) return;
    p.start = walk[r.Int((int)walk.size())];
    auto far = [&](int from) { const auto d = p.Steps(from); int b = from; for (int i = 0; i < (int)d.size(); ++i) if (p.c[i].stair < 0 && d[i] > d[b]) b = i; return b; };
    p.exit = far(p.start);
    if (const int s = far(p.exit); p.F(s) == 0) p.start = s;
}
Plan Generate(uint32_t seed, int size, int look) {
    size = std::clamp(size, 0, 4);
    static const int W[5] = {7, 9, 10, 12, 14}, H[5] = {5, 6, 7, 8, 9};
    for (uint32_t t = 0; t < 40; ++t) {
        Rng r(seed + t * 7919u);
        Plan p; p.Size(W[size] - r.Int(2), H[size] - r.Int(2), size >= 1 && t < 30 && r.Chance(0.7f) ? 2 : 1);
        p.look = look >= 0 && look < LK_Count ? look : r.Int(LK_Count); p.name = kMapNames[MP_Random];
        int room = 0;
        for (int fl = 0; fl < p.f; ++fl) {
            std::vector<Rect> v; Split(r, {0, 0, p.w, p.h}, 9, v);
            for (auto& a : v) { if (room >= kMostRooms) room = kMostRooms - 1; for (int z = 0; z < a.h; ++z) for (int x = 0; x < a.w; ++x) p.c[p.At(a.x + x, a.z + z, fl)].room = (int8_t)room; ++room; }
        }
        if (room > kMostRooms) continue;
        for (int i = 0; i < (int)p.c.size(); ++i) for (int d = 0; d < 2; ++d) if (const int j = p.Next(i, d); j >= 0) p.SetBorder(i, d, p.c[i].room == p.c[j].room ? E_Open : E_Wall);
        for (int fl = 0; fl < p.f; ++fl) Doors(p, r, fl, 0.45f);
        if (p.f == 2) {
            int put = 0;
            for (int k = 0; k < 200 && put < (size >= 3 ? 3 : 2); ++k) {
                Plan q = p;
                if (!PutStair(q, r.Int(p.w), r.Int(p.h), r.Int(4))) continue;
                int from = -1; for (int i = 0; i < q.w * q.h && from < 0; ++i) if (q.Walk(i) && q.c[i].stair < 0) from = i;
                const auto d = q.Steps(from); bool whole = true;
                for (int i = 0; i < (int)q.c.size(); ++i) whole &= !q.Walk(i) || d[i] >= 0;
                if (whole) { p = q; ++put; }
            }
            if (!put) continue;
        }
        Ends(p, r); Furnish(p, r, 0.42f);
        std::string why;
        if (!Check(p, why)) continue;
        const auto d = p.Steps(p.start); bool whole = true;
        for (int i = 0; i < (int)p.c.size(); ++i) whole &= !p.Walk(i) || d[i] >= 0;
        if (whole && d[p.exit] >= 5) return p;
    }
    Plan p; Parse(kWard, p); return p;
}
Plan Maze(uint32_t seed, int size) {
    size = std::clamp(size, 0, 4);
    static const int W[5] = {7, 8, 10, 12, 14}, H[5] = {6, 7, 8, 9, 10};
    Rng r(seed ^ 0x5A5A1234u);
    Plan p; p.Size(W[size], H[size], 1); p.look = r.Chance(0.5f) ? LK_Cellar : LK_Attic; p.name = kMapNames[MP_Maze];
    for (int i = 0; i < (int)p.c.size(); ++i) p.c[i].room = (int8_t)(p.Z(i) / 4 * 4 + p.X(i) / 4);
    std::vector<char> seen(p.c.size()); std::vector<int> st{r.Int((int)p.c.size())}; seen[st[0]] = 1;
    while (!st.empty()) {
        const int i = st.back(); int o[4], n = 0;
        for (int d = 0; d < 4; ++d) if (const int j = p.Next(i, d); j >= 0 && !seen[j]) o[n++] = d;
        if (!n) { st.pop_back(); continue; }
        const int d = o[r.Int(n)], j = p.Next(i, d);
        p.SetBorder(i, d, E_Open); seen[j] = 1; st.push_back(j);
    }
    // dead ends without a second way are deadly: open about half of them
    for (int i = 0; i < (int)p.c.size(); ++i) {
        std::vector<int> shut; int open = 0;
        for (int d = 0; d < 4; ++d) if (p.Next(i, d) >= 0) { if (p.Border(i, d) == E_Wall) shut.push_back(d); else ++open; }
        if (!shut.empty() && r.Chance(open == 1 ? 0.55f : 0.08f)) p.SetBorder(i, shut[r.Int((int)shut.size())], E_Open);
    }
    Ends(p, r);
    int hides = 0;
    for (int i = 0; i < (int)p.c.size(); ++i) {       // a wardrobe in some of the dead ends
        if (i == p.start || i == p.exit) continue;
        int walls = 0; for (int d = 0; d < 4; ++d) walls += p.Border(i, d) == E_Wall;
        if (walls == 3 && r.Chance(0.6f)) { p.c[i].prop = PR_Hide; ++hides; } else if (walls == 2 && p.Border(i, 0) != p.Border(i, 2) && r.Chance(hides < 3 ? 0.18f : 0.08f)) { p.c[i].prop = hides < 3 ? PR_Hide : PR_Crate; hides += hides < 3; }
    }
    return p;
}

std::string OwnPath(int slot) { return world::Dir() + "house_" + std::to_string(std::clamp(slot, 0, 4) + 1) + ".txt"; }
bool Make(int map, uint32_t seed, int size, Plan& out, std::string& why) {
    if (map == MP_Any) {
        Rng r(seed); const int k = r.Int(10);
        map = k < 6 ? MP_Random : k == 6 ? MP_Maze : k == 7 ? MP_Manor : k == 8 ? MP_Ward : MP_Cellar;
    }
    if (map == MP_Random) { out = Generate(seed, size, -1); return Check(out, why); }
    if (map == MP_Maze) { out = Maze(seed, size); return Check(out, why); }
    if (const char* t = ReadyText(map)) { return Parse(t, out, &why) && Check(out, why); }
    if (map >= MP_Own && map < MP_Count) {
        std::string t;
        if (!ReadFileU8(OwnPath(map - MP_Own), t)) { why = "Эта карта ещё не нарисована"; return false; }
        return Parse(t, out, &why) && Check(out, why);
    }
    why = "Нет такой карты";
    return false;
}

// ------------------------------------------------------------------ the boxes
Build Boxes(const Plan& p) {
    Build b;
    const float T = kThick, C = kCell;
    auto add = [&](P3 lo, P3 hi, int top, int side, int bottom, int chunk, bool floor = false) {
        if (hi.x - lo.x < 0.01f || hi.y - lo.y < 0.01f || hi.z - lo.z < 0.01f) return;
        b.boxes.push_back({{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2}, {(hi.x - lo.x) / 2, (hi.y - lo.y) / 2, (hi.z - lo.z) / 2}, (int8_t)top, (int8_t)side, (int8_t)bottom, chunk, floor});
    };
    // ---- floors and the roof: runs of cells of one room
    for (int fl = 0; fl <= p.f; ++fl) for (int z = 0; z < p.h; ++z) for (int x = 0; x < p.w;) {
        const int below = p.At(x, z, fl - 1), here = p.At(x, z, fl);
        auto need = [&](int X) {
            const int h = p.At(X, z, fl), u = p.At(X, z, fl - 1);
            if (fl == 1 && p.f == 2 && p.Room(h) && p.c[h].stair >= 0) return -1;         // the hole above the steps
            return p.Room(h) ? p.c[h].room : p.Room(u) ? p.c[u].room : -1;
        };
        const int room = need(x); int e = x + 1;
        (void)below;
        if (fl == 0 && here == p.pit && room >= 0) {        // the hatch: the floor around the hole, a shaft under it
            const P3 m = p.Mid(here); const float x0 = m.x - kPitX, x1 = m.x + kPitX, z0 = m.z - kPitZ, z1 = m.z + kPitZ, lo = -kPitDeep, w = 0.2f;
            add({x * C, -T, z * C}, {x0, 0, (z + 1) * C}, MT_Floor, MT_Trim, MT_Ceil, room, true); add({x1, -T, z * C}, {e * C, 0, (z + 1) * C}, MT_Floor, MT_Trim, MT_Ceil, room, true);
            add({x0, -T, z * C}, {x1, 0, z0}, MT_Floor, MT_Trim, MT_Ceil, room, true); add({x0, -T, z1}, {x1, 0, (z + 1) * C}, MT_Floor, MT_Trim, MT_Ceil, room, true);
            add({x0 - w, lo, z0 - w}, {x0, -T, z1 + w}, MT_Wall, MT_Wall, MT_Wall, room); add({x1, lo, z0 - w}, {x1 + w, -T, z1 + w}, MT_Wall, MT_Wall, MT_Wall, room);
            add({x0, lo, z0 - w}, {x1, -T, z0}, MT_Wall, MT_Wall, MT_Wall, room); add({x0, lo, z1}, {x1, -T, z1 + w}, MT_Wall, MT_Wall, MT_Wall, room);
            add({x0 - w, lo - w, z0 - w}, {x1 + w, lo, z1 + w}, MT_Trim, MT_Trim, MT_Trim, room);
            x = e; continue;
        }
        while (e < p.w && need(e) == room && !(fl == 0 && p.pit >= 0 && p.At(e, z, 0) == p.pit)) ++e;
        if (room >= 0) add({x * C, fl * kTall - T, z * C}, {e * C, fl * kTall, (z + 1) * C}, MT_Floor, MT_Trim, MT_Ceil, room, true);
        x = e;
    }
    // ---- walls
    const float top = kTall - T, half = T / 2;
    for (int fl = 0; fl < p.f; ++fl) for (int dir = 0; dir < 2; ++dir) for (int z = -1; z < p.h; ++z) for (int x = -1; x < p.w; ++x) {
        const int i = p.At(x, z, fl), j = p.At(x + (dir == 0), z + (dir == 1), fl);
        if (!p.Room(i) && !p.Room(j)) continue;
        const int v = p.Room(i) && p.Room(j) ? p.Border(i, dir) : E_Wall;
        if (v == E_Open) continue;
        const int room = p.Room(i) ? p.c[i].room : p.c[j].room;
        const float y0 = fl * kTall, line = (dir == 0 ? x + 1 : z + 1) * C, a = (dir == 0 ? z : x) * C, e = a + C;
        auto piece = [&](float s, float t, float lo, float hi, int mat, float thick) {
            if (dir == 0) add({line - thick, y0 + lo, s}, {line + thick, y0 + hi, t}, mat, mat, mat, room); else add({s, y0 + lo, line - thick}, {t, y0 + hi, line + thick}, mat, mat, mat, room);
        };
        if (dir == 0 && fl == 0 && p.gate >= 0 && i >= 0 && (i == p.gate || i == p.gate + p.w)) {      // one opening over two cells
            if (i != p.gate) continue;
            const float g0 = a + kGateLo, g1 = a + kGateHi;
            piece(a - half, g0, 0, top, MT_Wall, half); piece(g1, a + 2 * C + half, 0, top, MT_Wall, half); piece(g0, g1, kGateTall, top, MT_Wall, half);
            continue;
        }
        if (v == E_Wall) { piece(a - half, e + half, 0, top, MT_Wall, half); continue; }
        const float g = (C - kDoorW) / 2;
        piece(a - half, a + g, 0, top, MT_Wall, half); piece(e - g, e + half, 0, top, MT_Wall, half); piece(a + g, e - g, kDoorH, top, MT_Wall, half);
        piece(a + g - 0.02f, a + g + 0.16f, 0, kDoorH, MT_Trim, half + 0.08f); piece(e - g - 0.16f, e - g + 0.02f, 0, kDoorH, MT_Trim, half + 0.08f); piece(a + g, e - g, kDoorH - 0.16f, kDoorH + 0.02f, MT_Trim, half + 0.08f);
    }
    // ---- steps: one slope over two cells
    for (int i = 0; p.f == 2 && i < p.w * p.h; ++i) {
        const int d = p.c[i].stair; if (d < 0) continue;
        const int back = p.Next(i, (d + 2) % 4); if (back >= 0 && p.c[back].stair == d) continue;
        const float len = std::sqrt(4 * C * C + kTall * kTall), up = kTall / len, on = 2 * C / len;
        const P3 m = p.Mid(i);
        const P3 mid{m.x + kDx[d] * C / 2 + kDx[d] * up * T / 2, kTall / 2 - on * T / 2, m.z + kDz[d] * C / 2 + kDz[d] * up * T / 2};
        Box s; s.c = mid; s.half = {C / 2 - half, T / 2, len / 2 + 0.05f}; s.top = MT_Wood; s.side = MT_Trim; s.bottom = MT_Ceil; s.chunk = p.c[i].room; s.floor = true; s.slope = d;
        b.boxes.push_back(s);
    }
    // ---- furniture
    for (int i = 0; i < (int)p.c.size(); ++i) {
        const int k = p.c[i].prop; if (!k || !p.Walk(i) || p.c[i].stair >= 0) continue;
        const P3 m = p.Mid(i); const int room = p.c[i].room, q = Corner(p, i);
        const float sx = q & 1 ? 1.f : -1.f, sz = q & 2 ? 1.f : -1.f, far = C / 2 - half - 0.03f;
        auto put = [&](float x0, float x1, float y0, float y1, float z0, float z1, int mat) {   // measured from the corner
            const float ax = m.x + sx * (far - x0), bx = m.x + sx * (far - x1), az = m.z + sz * (far - z0), bz = m.z + sz * (far - z1);
            add({std::min(ax, bx), m.y + y0, std::min(az, bz)}, {std::max(ax, bx), m.y + y1, std::max(az, bz)}, mat, mat, mat, room);
        };
        switch (k) {
        case PR_Crate: put(0, 1.8f, 0, 1.8f, 0, 1.8f, MT_Wood); put(0.2f, 1.3f, 1.8f, 2.9f, 0.2f, 1.3f, MT_Wood); break;
        case PR_Shelf:
            put(0, 0.12f, 0, 4.6f, 0, 1.f, MT_Trim); put(2.1f, 2.22f, 0, 4.6f, 0, 1.f, MT_Trim); put(0.12f, 2.1f, 0, 4.6f, 0, 0.08f, MT_Wood);
            for (int s = 0; s < 5; ++s) put(0.12f, 2.1f, 0.3f + s * 1.02f, 0.42f + s * 1.02f, 0.08f, 1.f, MT_Wood);
            break;
        case PR_Table:
            put(0, 2.2f, 1.45f, 1.6f, 0, 1.5f, MT_Wood);
            for (int s = 0; s < 4; ++s) { const float x = s & 1 ? 2.f : 0.05f, z = s & 2 ? 1.3f : 0.05f; put(x, x + 0.15f, 0, 1.45f, z, z + 0.15f, MT_Trim); }
            break;
        case PR_Pillar: add({m.x - 0.45f, m.y, m.z - 0.45f}, {m.x + 0.45f, m.y + top, m.z + 0.45f}, MT_Trim, MT_Trim, MT_Trim, room); break;
        case PR_Hide:                       // open towards the room along x
            put(0, 2.6f, 0, 4.8f, 0, 0.12f, MT_Wood); put(0, 0.12f, 0, 4.8f, 0.12f, 2.6f, MT_Wood); put(0, 2.6f, 0, 4.8f, 2.6f, 2.72f, MT_Wood); put(0, 2.7f, 4.8f, 5.f, 0, 2.74f, MT_Trim);
            b.hides.push_back({m.x + sx * (far - 1.3f), m.y, m.z + sz * (far - 1.36f)});
            break;
        }
    }
    // ---- lamps: one for about six cells of a room
    std::map<std::pair<int, int>, std::vector<int>> rooms;
    for (int i = 0; i < (int)p.c.size(); ++i) if (p.Walk(i)) rooms[{p.F(i), p.c[i].room}].push_back(i);
    for (auto& [k, v] : rooms) {
        const int n = ((int)v.size() + 5) / 6; std::vector<P3> own;
        P3 mid{0, 0, 0}; for (int i : v) { const P3 q = p.Mid(i); mid.x += q.x / v.size(); mid.z += q.z / v.size(); }
        for (int j = 0; j < n; ++j) {
            int best = -1; float most = -1e9f;
            for (int i : v) {
                const P3 q = p.Mid(i); float s = n == 1 ? -std::hypot(q.x - mid.x, q.z - mid.z) : 1e6f;
                if (n > 1) { for (auto& o : own) s = std::min(s, std::hypot(q.x - o.x, q.z - o.z)); if (own.empty()) s = std::hypot(q.x - mid.x, q.z - mid.z); }
                if (s > most) { most = s; best = i; }
            }
            P3 q = p.Mid(best); q.y += kTall - 1.5f; own.push_back(q); b.lights.push_back(q);
        }
    }
    return b;
}

// ------------------------------------------------------------------ meshes
P3 Turn(const float q[4], P3 v) {
    const float tx = 2 * (q[1] * v.z - q[2] * v.y), ty = 2 * (q[2] * v.x - q[0] * v.z), tz = 2 * (q[0] * v.y - q[1] * v.x);
    return {v.x + q[3] * tx + q[1] * tz - q[2] * ty, v.y + q[3] * ty + q[2] * tx - q[0] * tz, v.z + q[3] * tz + q[0] * ty - q[1] * tx};
}
void SlopeRot(int dir, float q[4]) {
    static const float yaw[4] = {1.5707963f, 0.f, -1.5707963f, 3.1415927f};      // from +z to the direction
    const float y = yaw[dir & 3] / 2, x = -std::atan2(kTall, 2 * kCell) / 2;     // up is a negative turn round x
    const float cy = std::cos(y), sy = std::sin(y), cx = std::cos(x), sx = std::sin(x);
    q[0] = cy * sx; q[1] = sy * cx; q[2] = -sy * sx; q[3] = cy * cx;
}
static void Quad(Mesh& m, P3 a, P3 b, P3 c, P3 d, const float uv[8]) {            // clockwise from the outside
    const int n = (int)m.v.size();
    m.v.insert(m.v.end(), {a, b, c, d}); m.uv.insert(m.uv.end(), uv, uv + 8);
    m.t.insert(m.t.end(), {n, n + 1, n + 2, n, n + 2, n + 3});
}
std::vector<Part> Meshes(const Build& b) {
    std::map<std::pair<int, int>, Mesh> all;
    const float tile = 1.f / 4.f;
    for (auto& x : b.boxes) {
        float q[4] = {0, 0, 0, 1}; if (x.slope >= 0) SlopeRot(x.slope, q);
        for (int f = 0; f < 6; ++f) {
            const int axis = f / 2; const float s = f & 1 ? 1.f : -1.f;           // -x +x -y +y -z +z
            const int mat = axis == 1 ? (s > 0 ? x.top : x.bottom) : x.side;
            Mesh& m = all[{x.chunk, mat}];
            // two directions in the face so that u × v (left-handed) looks outwards
            const float h[3] = {x.half.x, x.half.y, x.half.z}; const int ua = axis == 0 ? 2 : 0, va = axis == 1 ? 2 : 1;
            float k[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
            const bool flip = (axis == 0) == (s > 0) ? false : true;              // keeps the winding clockwise from the outside
            P3 p[4]; float uv[8];
            for (int i = 0; i < 4; ++i) {
                const float* c = k[flip != (axis == 1) ? 3 - i : i];
                float l[3]; l[axis] = s * h[axis]; l[ua] = c[0] * h[ua]; l[va] = c[1] * h[va];
                const P3 r = Turn(q, {l[0], l[1], l[2]}); p[i] = {x.c.x + r.x, x.c.y + r.y, x.c.z + r.z};
                const float w[3] = {x.slope >= 0 ? l[0] : p[i].x, x.slope >= 0 ? l[1] : p[i].y, x.slope >= 0 ? l[2] : p[i].z};
                uv[i * 2] = w[ua] * tile; uv[i * 2 + 1] = w[va] * tile;
            }
            const P3 e1{p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z}, e2{p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z};
            const P3 nrm{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x}, out{p[0].x + p[2].x - 2 * x.c.x, p[0].y + p[2].y - 2 * x.c.y, p[0].z + p[2].z - 2 * x.c.z};
            if (nrm.x * out.x + nrm.y * out.y + nrm.z * out.z < 0) { std::swap(p[1], p[3]); std::swap(uv[2], uv[6]); std::swap(uv[3], uv[7]); }
            Quad(m, p[0], p[1], p[2], p[3], uv);
        }
    }
    std::vector<Part> r;
    for (auto& [k, m] : all) r.push_back({k.first, k.second, std::move(m)});
    return r;
}

// ------------------------------------------------------------------ things
// A body of revolution: radius and height, flat sides (every face has its own corners).
static void Lathe(Mesh& m, std::initializer_list<std::pair<float, float>> prof, int n, P3 at = {0, 0, 0}) {
    const auto* q = prof.begin();
    for (size_t k = 0; k + 1 < prof.size(); ++k) for (int i = 0; i < n; ++i) {
        const float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n;
        auto pt = [&](size_t j, float g) { return P3{at.x + q[j].first * std::cos(g), at.y + q[j].second, at.z + q[j].first * std::sin(g)}; };
        const float uv[8] = {(float)i / n, q[k].second, (float)i / n, q[k + 1].second, (float)(i + 1) / n, q[k + 1].second, (float)(i + 1) / n, q[k].second};
        Quad(m, pt(k, a), pt(k + 1, a), pt(k + 1, b), pt(k, b), uv);
    }
}
static void Cube(Mesh& m, P3 lo, P3 hi) {
    Build b; b.boxes.push_back({{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2}, {(hi.x - lo.x) / 2, (hi.y - lo.y) / 2, (hi.z - lo.z) / 2}, 0, 0, 0});
    for (auto& p : Meshes(b)) { const int n = (int)m.v.size(); m.v.insert(m.v.end(), p.m.v.begin(), p.m.v.end()); m.uv.insert(m.uv.end(), p.m.uv.begin(), p.m.uv.end()); for (int t : p.m.t) m.t.push_back(t + n); }
}
Mesh ShapeMesh(int s) {
    Mesh m;
    switch (s) {
    case SH_Soul: Lathe(m, {{0, 0.9f}, {0.28f, 1.35f}, {0, 2.f}}, 6); break;
    case SH_Coins: for (int i = 0; i < 5; ++i) { const float a = i * 1.3f, r = i ? 0.34f : 0.f; Lathe(m, {{0.2f, 0}, {0.2f, 0.1f + 0.09f * (5 - i)}, {0, 0.1f + 0.09f * (5 - i)}}, 10, {r * std::cos(a), 0, r * std::sin(a)}); } break;
    case SH_Candle: Lathe(m, {{0.34f, 0}, {0.3f, 0.1f}, {0.08f, 0.2f}, {0.07f, 1.f}, {0.2f, 1.1f}, {0.2f, 1.2f}, {0.1f, 1.2f}, {0.1f, 1.6f}, {0, 1.62f}}, 10); break;
    case SH_Cup: Lathe(m, {{0.3f, 0}, {0.26f, 0.08f}, {0.07f, 0.2f}, {0.07f, 0.5f}, {0.3f, 0.75f}, {0.36f, 1.2f}, {0.31f, 1.2f}, {0.22f, 0.78f}, {0, 0.7f}}, 12); break;
    case SH_Vase: Lathe(m, {{0.26f, 0}, {0.5f, 0.45f}, {0.5f, 0.8f}, {0.2f, 1.25f}, {0.32f, 1.5f}, {0.25f, 1.5f}, {0.14f, 1.25f}, {0, 1.2f}}, 12); break;
    case SH_Picture: Cube(m, {-0.9f, 0, -0.08f}, {0.9f, 0.14f, 0.08f}); Cube(m, {-0.9f, 1.3f, -0.08f}, {0.9f, 1.44f, 0.08f}); Cube(m, {-0.9f, 0.14f, -0.08f}, {-0.76f, 1.3f, 0.08f}); Cube(m, {0.76f, 0.14f, -0.08f}, {0.9f, 1.3f, 0.08f}); Cube(m, {-0.76f, 0.14f, -0.03f}, {0.76f, 1.3f, 0.03f}); break;
    case SH_Figure: Cube(m, {-0.4f, 0, -0.4f}, {0.4f, 0.25f, 0.4f}); Lathe(m, {{0.32f, 0.25f}, {0.16f, 0.9f}, {0.3f, 1.3f}, {0.08f, 1.5f}, {0.2f, 1.68f}, {0.16f, 1.9f}, {0, 1.98f}}, 10); break;
    case SH_Gem: Lathe(m, {{0, 0.5f}, {0.34f, 0.95f}, {0.2f, 1.15f}, {0, 1.15f}}, 8); break;
    case SH_Chest: Cube(m, {-0.8f, 0, -0.5f}, {0.8f, 0.75f, 0.5f}); Cube(m, {-0.84f, 0.75f, -0.54f}, {0.84f, 1.05f, 0.54f}); Cube(m, {-0.12f, 0.55f, -0.6f}, {0.12f, 0.85f, -0.5f}); break;
    case SH_Can: Cube(m, {-0.4f, 0, -0.22f}, {0.4f, 1.f, 0.22f}); Cube(m, {-0.25f, 1.f, -0.06f}, {-0.15f, 1.2f, 0.06f}); Cube(m, {0.05f, 1.f, -0.06f}, {0.15f, 1.2f, 0.06f}); Cube(m, {-0.25f, 1.2f, -0.06f}, {0.15f, 1.3f, 0.06f}); break;
    case SH_Gate: Cube(m, {-1.7f, 0, -0.25f}, {-1.35f, 4.6f, 0.25f}); Cube(m, {1.35f, 0, -0.25f}, {1.7f, 4.6f, 0.25f}); Cube(m, {-1.7f, 4.6f, -0.25f}, {1.7f, 5.f, 0.25f}); break;
    case SH_Engine: Cube(m, {-1.1f, 0, -0.7f}, {1.1f, 0.2f, 0.7f}); Cube(m, {-0.9f, 0.2f, -0.55f}, {0.4f, 1.5f, 0.55f}); Cube(m, {0.5f, 0.2f, -0.4f}, {1.f, 1.1f, 0.4f}); Lathe(m, {{0.12f, 1.5f}, {0.12f, 2.2f}, {0, 2.2f}}, 8, {-0.5f, 0, 0}); break;
    // ---- the parts of the exits: x along the wall, +z into it
    case SH_DoorLeaf: Cube(m, {-1.7f, 0, -0.1f}, {1.7f, 5.3f, 0}); for (int i = 0; i < 2; ++i) for (int k = 0; k < 2; ++k) Cube(m, {-1.4f + i * 1.5f, 0.4f + k * 2.4f, -0.16f}, {-0.1f + i * 1.5f, 2.4f + k * 2.4f, -0.1f}); break;
    case SH_DoorMotor: Cube(m, {-0.5f, 0, -0.27f}, {-0.2f, 1.5f, 0}); Cube(m, {0.2f, 0, -0.27f}, {0.5f, 1.5f, 0}); Cube(m, {-0.2f, 1.2f, -0.27f}, {0.2f, 1.5f, 0}); break;
    case SH_PanelBox: {                         // open in front, a pipe down to the floor
        const float x = 0.5f, h = 1.f, d = 0.5f, w = 0.05f;
        Cube(m, {-x, 0, -d}, {-x + w, h, 0}); Cube(m, {x - w, 0, -d}, {x, h, 0}); Cube(m, {-x + w, 0, -d}, {x - w, w, 0}); Cube(m, {-x + w, h - w, -d}, {x - w, h, 0}); Cube(m, {-x + w, w, -w}, {x - w, h - w, 0});
        Cube(m, {-0.12f, -2.5f, -0.24f}, {0.12f, 0, 0}); break;
    }
    case SH_FuseBox: Cube(m, {-0.35f, -0.45f, 0}, {0.35f, 0.75f, 0.12f}); break;       // on a wall at -z
    case SH_Ladder: Cube(m, {-0.6f, 0, -0.07f}, {-0.46f, 6.f, 0.07f}); Cube(m, {0.46f, 0, -0.07f}, {0.6f, 6.f, 0.07f}); for (int i = 0; i < 9; ++i) Cube(m, {-0.46f, 0.45f + i * 0.62f, -0.05f}, {0.46f, 0.55f + i * 0.62f, 0.05f}); break;
    case SH_Tunnel: Cube(m, {0, -0.3f, -3.4f}, {36.f, 0, 3.4f}); Cube(m, {0, 5.4f, -3.4f}, {36.f, 5.7f, 3.4f}); Cube(m, {0, 0, -3.4f}, {36.f, 5.4f, -3.1f}); Cube(m, {0, 0, 3.1f}, {36.f, 5.4f, 3.4f}); break;
    default: Cube(m, {-0.3f, 0, -0.3f}, {0.3f, 0.6f, 0.3f});
    }
    return m;
}
} // namespace house
