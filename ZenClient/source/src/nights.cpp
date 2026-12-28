// ZenClient - the long modes (see nights.hpp).
#include "nights.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace nights {
Shared g_nights;
static constexpr unsigned KC = 1 << K_Curse, KT = 1 << K_Thief, KD = 1 << K_Dawn, KA = KC | KT | KD;

// The pictures are the names of the menu icons, see kBoonIcons in ui_nights.inl.
const BoonDef kBoons[B_Count] = {
    {"Лёгкие ноги", "Вы двигаетесь на 6 % быстрее.", 6, 260, KA, 0},
    {"Длинные руки", "Вещи подбираются на 0,6 м дальше.", 3, 140, KA, 1},
    {"Чутьё", "Нужные вещи видны сквозь стены ещё на 10 м дальше.", 4, 200, KA, 2},
    {"Оберег", "Раз за ночь враг, который догнал вас, отлетает в другой конец дома.", 3, 320, KA, 3},
    {"Оглушение", "Ещё одно за ночь: враги замирают на 4 секунды.", 4, 180, KA, 4},
    {"Рывок", "Раз в 20 секунд на 2,5 секунды бежите в 1,6 раза быстрее. Каждый следующий уровень сокращает ожидание на 4 секунды.", 4, 240, KA, 5},
    {"Глубокий сон", "Враги появляются на 12 секунд позже.", 4, 160, KA, 6},
    {"Второе сердце", "Ещё одна жизнь, прямо сейчас.", 99, 0, KC | KD, 7},
    {"Жадность", "Душ за ночь на 20 % больше.", 5, 0, KC | KD, 8},
    {"Тяжёлые кости", "Враги на 5 % медленнее.", 5, 340, KA, 9},
    {"Компас", "Стрелка к выходу видна всегда, с любого места.", 1, 150, KA, 10},
    {"Большая сумка", "Ещё 6 кг в сумке, а в режиме «До рассвета» — ещё одна канистра.", 4, 280, KT | KD, 11},
    {"Полный бак", "Генератор тратит топливо на 12 % медленнее.", 4, 0, KD, 12},
    {"Обрез", "Дробовик и два патрона на следующую ночь. Перезарядки нет.", 1, 420, KT, 13},
};
const CurseDef kCurses[C_Count] = {
    {"Тьма", "Почти все лампы погасли.", false},
    {"Бешенство", "Враги быстрее и внимательнее на одну ступень.", false},
    {"Семейный ужин", "Гренни и Дед приходят вместе, с самого начала.", false},
    {"Слепота", "Ни меток, ни компаса, ни карты.", false},
    {"Большой дом", "Дом больше, и искать в нём надо больше.", false},
    {"Ищейки", "Каждые 25 секунд враги узнают, где вы.", false},
    {"Щедрость", "Награда за ночь в полтора раза больше.", true},
    {"Тихая ночь", "Гренни придёт одна и не скоро.", true},
};
const PerkDef kPerks[P_Count] = {
    {"Крепкое сердце", "Ещё одна жизнь в начале забега", 2, {60, 160}},
    {"Широкий выбор", "Четыре усиления на выбор вместо трёх", 1, {90}},
    {"Вторая попытка", "Ещё одна замена предложенных усилений за забег", 3, {25, 60, 110}},
    {"Наследство", "Случайное усиление в начале забега", 3, {40, 90, 150}},
    {"Тайник", "Ещё 150 монет в начале забега вора", 3, {30, 60, 100}},
    {"Семейный оберег", "Один оберег каждую ночь", 1, {140}},
    {"Собиратель", "Ещё 10 % душ за каждую ночь", 5, {30, 50, 80, 120, 170}},
    {"План дома", "Карта сразу показывает весь дом, а не только пройденное", 1, {70}},
    {"Хлопушка", "Одно оглушение каждую ночь", 2, {60, 130}},
    {"Закалка", "Вы на 3 % быстрее", 3, {50, 100, 160}},
};
const DeedDef kDeeds[D_Count] = {
    {"Первая неделя", "Переживите 5 ночей «Проклятого дома» за один забег", 15},
    {"Старожил", "Переживите 10 ночей «Проклятого дома» за один забег", 40},
    {"Дом принял вас", "Переживите 20 ночей «Проклятого дома» за один забег", 120},
    {"Кровавая ночь", "Переживите кровавую ночь", 20},
    {"Ни царапины", "Пройдите 5 ночей «Проклятого дома» и ни разу не попадитесь", 40},
    {"Тяжёлые карманы", "Вынесите за одну ночь вещей на 1500 монет", 25},
    {"Человек слова", "Закройте 3 контракта вора за один забег", 40},
    {"Легенда", "Закройте 6 контрактов вора за один забег", 120},
    {"Хранитель света", "Встретьте 3 рассвета за один забег", 20},
    {"Негасимый", "Встретьте 7 рассветов за один забег", 80},
    {"Коллекционер", "Соберите 500 душ за всё время", 50},
    {"Коробка с чудесами", "Имейте 12 усилений одновременно", 30},
};
const LootDef kLoot[] = {
    {"Монеты", 45, 1, house::SH_Coins}, {"Подсвечник", 80, 2, house::SH_Candle}, {"Кубок", 120, 3, house::SH_Cup}, {"Ваза", 150, 5, house::SH_Vase},
    {"Картина", 210, 6, house::SH_Picture}, {"Статуэтка", 280, 8, house::SH_Figure}, {"Самоцвет", 260, 1, house::SH_Gem}, {"Сундучок", 420, 12, house::SH_Chest}};
const int kLootCount = (int)std::size(kLoot);

static uint32_t Mix(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; h ^= h >> 15; h *= 0xC2B2AE35u; return h ^ h >> 13; }

bool Meta::Buy(int p) {
    const int c = Price(p);
    if (!c || souls < c) return false;
    souls -= c; ++perk[p];
    return true;
}
int Count(const Run& r, const Meta& m, int b) {
    if (b < 0 || b >= B_Count) return 0;
    return r.boon[b] + (b == B_Ward ? m.perk[P_Ward] : b == B_Stun ? m.perk[P_Stun] : 0);
}
float Speed(const Run& r, const Meta& m) { return 1.f + 0.06f * r.boon[B_Speed] + 0.03f * m.perk[P_Speed]; }
float Capacity(const Run& r) { return 14.f + 6.f * r.boon[B_Bag]; }
int LivesOf(const Meta& m, const Options& o) { return std::clamp(o.lives, 1, 9) + m.perk[P_Life]; }
int Quota(int contract) { return (int)std::lround(700 * std::pow(1.35, std::min(contract, 20)) / 10) * 10; }
int PriceOf(const Run& r, int b) { return b < 0 || b >= B_Count ? 0 : (int)std::lround(kBoons[b].price * (1 + 0.5 * r.boon[b]) * (1 + 0.12 * r.contract) / 5) * 5; }

Rules RulesOf(const Run& r, const Options& o) {
    Rules q; const int n = std::max(1, r.night);
    house::Rng g(Mix(r.seed, n));
    q.seed = g.Next() | 1; q.map = r.map;
    q.boss = r.kind == K_Curse && n % 5 == 0;
    q.level = o.level + (n - 1) / (r.kind == K_Curse ? 3 : 4);
    q.size = std::clamp(o.size + (n - 1) / 4, 0, 4);
    q.reward = 1.f; q.slow = 1.f - 0.05f * r.boon[B_Slow];
    if (n > 12) q.slow += 0.02f * std::min(n - 12, 15);
    const float calm = 12.f * r.boon[B_Calm];
    if (o.curses && r.kind != K_Thief && n > 1) {
        const int many = q.boss ? 2 : g.Chance(std::min(0.85f, 0.4f + 0.06f * n)) ? 1 : 0;
        for (int i = 0; i < many; ++i) {
            const int c = q.boss ? g.Int(C_Rich) : g.Int(C_Count);
            if (q.curses >> c & 1) { --i; continue; }
            q.curses |= 1u << c;
        }
    }
    if (q.Has(C_Fast)) ++q.level;
    if (q.Has(C_Big)) q.size = std::min(4, q.size + 1);
    q.level = std::clamp(q.level, 0, 5);
    q.granny = 14 + calm; q.grandpa = -1;
    if (r.kind == K_Curse) {
        q.need = std::min(3 + n / 2, 10) + (q.Has(C_Big) ? 2 : 0);
        if (n >= 3) q.grandpa = std::max(20.f, 75.f - 6.f * n) + calm;
        if (q.Has(C_Calm)) { q.granny = 45 + calm; q.grandpa = -1; }
    } else if (r.kind == K_Thief) {
        q.granny = 25 + calm; q.grandpa = std::max(60.f, 180.f - 10.f * n) + calm;
        q.anger = 330.f + 30.f * q.size;
    } else {
        q.length = std::min(210.f + 15.f * n, 420.f) * std::clamp(o.length, 0.5f, 2.f);
        q.drain = std::min(0.95f + 0.05f * n, 1.7f) * (1.f - 0.12f * r.boon[B_Lamp]);
        q.grandpa = n >= 2 ? std::max(25.f, q.length * 0.5f - 12.f * n) + calm : q.length * 0.6f + calm;
        if (q.Has(C_Calm)) q.grandpa = -1;
    }
    if (q.Has(C_Pair)) q.granny = q.grandpa = 14 + calm;
    if (q.Has(C_Rich)) q.reward *= 1.5f;
    for (int c : {C_Dark, C_Fast, C_Pair, C_Blind, C_Big, C_Hunt}) if (q.Has(c)) q.reward += 0.25f;
    if (q.boss) q.reward += 0.5f;
    return q;
}

// ------------------------------------------------------------------ the run
static bool Sold(const Run& r, const Meta& m, int b) { return (kBoons[b].kinds >> r.kind & 1) && Count(r, m, b) < kBoons[b].most + (b == B_Ward ? m.perk[P_Ward] : b == B_Stun ? m.perk[P_Stun] : 0); }
static void Offer(Run& r, const Meta& m, int salt) {
    std::fill(std::begin(r.offer), std::end(r.offer), -1);
    house::Rng g(Mix(r.seed ^ 0xABCDu, r.night * 16 + salt));
    const bool shop = r.kind == K_Thief; const int n = shop ? 5 : 3 + m.perk[P_Choice];
    std::vector<int> can;
    for (int b = 0; b < B_Count; ++b) if (Sold(r, m, b) && (shop ? kBoons[b].price > 0 : b != B_Gun)) can.push_back(b);
    for (int i = 0; i < n && !can.empty(); ++i) { const int k = g.Int((int)can.size()); r.offer[i] = can[k]; can.erase(can.begin() + k); }
}
void Begin(Run& r, int kind, const Meta& m, const Options& o, uint32_t seed) {
    r = Run(); r.kind = std::clamp(kind, 0, K_Count - 1); r.seed = seed ? seed : 1; r.state = ST_Play; r.map = o.map;
    r.lives = r.kind == K_Thief ? 0 : LivesOf(m, o); r.rerolls = m.perk[P_Reroll];
    r.money = r.kind == K_Thief ? 150 * m.perk[P_Purse] : 0;
    house::Rng g(Mix(r.seed, 777));
    for (int i = 0; i < m.perk[P_Start]; ++i) { int b; do b = g.Int(B_Count); while (!(kBoons[b].kinds >> r.kind & 1) || b == B_Gun || r.boon[b] >= kBoons[b].most); ++r.boon[b]; if (b == B_Heart) ++r.lives; }
}
static void Did(Meta& m, Outcome& o, int d) { if (m.deeds >> d & 1) return; m.deeds |= 1u << d; m.souls += kDeeds[d].souls; m.total += kDeeds[d].souls; o.deeds.push_back(d); }

Outcome EndNight(Run& r, Meta& m, const Options& opt, bool won, int loot, bool hurt) {
    Outcome o; o.won = won;
    const Rules q = RulesOf(r, opt);
    const bool counts = !r.cheated;
    r.deaths += hurt;
    r.boon[B_Gun] = 0;
    int give = 0;
    if (r.kind == K_Thief) {
        o.money = loot; r.bank += loot; r.taken += loot; ++r.day;
        give = loot / 150 + (won ? 1 : 0);
        o.quota = Quota(r.contract);
        if (r.day >= kContractDays) {
            if (r.bank + r.money >= o.quota) {       // the debt is paid first from what was stolen
                r.money += r.bank - o.quota; r.bank = 0; r.day = 0; ++r.contract; o.paid = true; give += 6 + 3 * r.contract;
            } else o.over = true;
        }
        if (counts) {
            m.money = std::max(m.money, loot);
            if (loot >= 1500) Did(m, o, D_Rich);
            if (r.contract >= 3) Did(m, o, D_Quota3);
            if (r.contract >= 6) Did(m, o, D_Quota6);
        }
    } else if (won) {
        give = r.kind == K_Curse ? 3 + r.night + q.need / 2 : 5 + 2 * r.night;
        if (q.boss) give += 10;
        if (r.kind == K_Curse) give += std::clamp(loot, 0, kMostExtra);
        give = (int)std::lround(give * q.reward * (1 + 0.2 * r.boon[B_Greed]));
        ++r.taken;
        if (counts && r.kind == K_Curse) {
            if (r.night >= 5) Did(m, o, D_Night5);
            if (r.night >= 10) Did(m, o, D_Night10);
            if (r.night >= 20) Did(m, o, D_Night20);
            if (q.boss) Did(m, o, D_Boss);
            if (r.night >= 5 && !r.deaths) Did(m, o, D_Clean);
        }
        if (counts && r.kind == K_Dawn) { if (r.night >= 3) Did(m, o, D_Dawn3); if (r.night >= 7) Did(m, o, D_Dawn7); }
    } else o.over = true;
    const int score = r.kind == K_Thief ? r.contract : won ? r.night : r.night - 1;
    if (counts) {
        give = (int)std::lround(give * (1 + 0.1 * m.perk[P_Souls]));
        o.souls = give; r.souls += give; m.souls += give; m.total += give;
        if (m.total >= 500) Did(m, o, D_Souls);
        if (score > m.best[r.kind]) { m.best[r.kind] = score; o.record = true; }
    }
    if (o.over) { r.state = ST_Over; ++m.runs[r.kind]; return o; }
    r.state = r.kind == K_Thief ? ST_Shop : ST_Pick; r.picks = r.kind == K_Thief ? 99 : q.boss ? 2 : 1;
    Offer(r, m, 0);
    if (counts) { int all = 0; for (int b : r.boon) all += b; if (all >= 12) Did(m, o, D_Boons); }
    return o;
}
bool Pick(Run& r, const Meta& m, int slot) {
    if ((r.state != ST_Pick && r.state != ST_Shop) || slot < 0 || slot >= 6 || r.offer[slot] < 0 || r.picks <= 0) return false;
    const int b = r.offer[slot];
    if (!Sold(r, m, b)) return false;
    if (r.state == ST_Shop) { const int p = PriceOf(r, b); if (r.money + r.bank < p) return false; const int own = std::min(r.money, p); r.money -= own; r.bank -= p - own; }
    ++r.boon[b]; if (b == B_Heart) ++r.lives;
    r.offer[slot] = -1; --r.picks;
    if (r.state == ST_Pick && (r.picks <= 0 || std::all_of(std::begin(r.offer), std::end(r.offer), [](int x) { return x < 0; }))) Skip(r);
    return true;
}
bool Reroll(Run& r, const Meta& m) {
    if (r.state != ST_Pick && r.state != ST_Shop) return false;
    if (r.rerolls <= 0) return false;
    --r.rerolls; Offer(r, m, 1 + r.rerolls);
    return true;
}
bool Skip(Run& r) {
    if (r.state != ST_Pick && r.state != ST_Shop) return false;
    ++r.night; r.state = ST_Play; r.picks = 0;
    std::fill(std::begin(r.offer), std::end(r.offer), -1);
    return true;
}

// ------------------------------------------------------------------ the file
std::string Path() { return world::Dir() + "nights.txt"; }
std::string Text(const Meta& m, const Run* runs) {
    std::string t = "ZenNights 1\n"; char b[96];
    auto list = [&](const char* k, const int* v, int n) { t += k; t += '='; for (int i = 0; i < n; ++i) { snprintf(b, sizeof b, i ? ",%d" : "%d", v[i]); t += b; } t += '\n'; };
    const int head[4] = {m.souls, m.total, (int)m.deeds, m.money};
    list("meta", head, 4); list("perks", m.perk, P_Count); list("best", m.best, K_Count); list("runs", m.runs, K_Count);
    for (int k = 0; k < K_Count; ++k) {
        const Run& r = runs[k]; if (!r.Live()) continue;
        const int v[16] = {k, r.state, r.night, (int)r.seed, r.lives, r.money, r.bank, r.contract, r.day, r.picks, r.rerolls, r.souls, r.deaths, r.taken, r.cheated, r.map};
        list("run", v, 16); list("boons", r.boon, B_Count); list("offer", r.offer, 6);
    }
    return t;
}
bool Parse(const std::string& t, Meta& m, Run* runs) {
    m = Meta(); for (int k = 0; k < K_Count; ++k) runs[k] = Run();
    if (t.rfind("ZenNights 1", 0) != 0) return false;
    int cur = -1; size_t at = 0;
    while (at < t.size()) {
        size_t e = t.find('\n', at); if (e == std::string::npos) e = t.size();
        const std::string l = t.substr(at, e - at); at = e + 1;
        const size_t q = l.find('='); if (q == std::string::npos) continue;
        const std::string k = l.substr(0, q); std::vector<long long> v;
        for (const char* p = l.c_str() + q + 1; *p && v.size() < 40;) { char* z; const long long x = strtoll(p, &z, 10); if (z == p) break; v.push_back(std::clamp(x, -2147483647ll, 4294967295ll)); p = *z == ',' ? z + 1 : z; if (*z != ',') break; }
        auto get = [&](size_t i, int lo, int hi) { return i < v.size() ? (int)std::clamp<long long>(v[i], lo, hi) : lo; };
        if (k == "meta" && v.size() >= 4) { m.souls = get(0, 0, 9999999); m.total = get(1, 0, 9999999); m.deeds = (unsigned)get(2, 0, (1 << D_Count) - 1); m.money = get(3, 0, 9999999); }
        else if (k == "perks") for (int i = 0; i < P_Count; ++i) m.perk[i] = get(i, 0, kPerks[i].most);
        else if (k == "best") for (int i = 0; i < K_Count; ++i) m.best[i] = get(i, 0, 99999);
        else if (k == "runs") for (int i = 0; i < K_Count; ++i) m.runs[i] = get(i, 0, 999999);
        else if (k == "run") {
            cur = -1;
            if (v.size() < 16 || v[0] < 0 || v[0] >= K_Count || v[1] < ST_Play || v[1] > ST_Shop) continue;
            cur = (int)v[0]; Run& r = runs[cur];
            r.kind = cur; r.state = (int)v[1]; r.night = get(2, 1, 9999); r.seed = (uint32_t)v[3]; if (!r.seed) r.seed = 1; r.lives = get(4, cur == K_Thief ? 0 : 1, 99); r.money = get(5, 0, 9999999); r.bank = get(6, 0, 9999999);
            r.contract = get(7, 0, 999); r.day = get(8, 0, kContractDays - 1); r.picks = get(9, 0, 99); r.rerolls = get(10, 0, 9); r.souls = get(11, 0, 9999999); r.deaths = get(12, 0, 9999); r.taken = get(13, 0, 99999999); r.cheated = get(14, 0, 1); r.map = get(15, 0, house::MP_Count - 1);
        } else if (k == "boons" && cur >= 0) for (int i = 0; i < B_Count; ++i) runs[cur].boon[i] = get(i, 0, kBoons[i].most);
        else if (k == "offer" && cur >= 0) for (int i = 0; i < 6; ++i) { const int b = i < (int)v.size() ? (int)v[i] : -1; runs[cur].offer[i] = b >= 0 && b < B_Count && (kBoons[b].kinds >> cur & 1) ? b : -1; }
    }
    return true;
}

// ------------------------------------------------------------------ one night
Places PlacesOf(const house::Plan& p, const house::Build& b, P3 at) {
    Places w; auto put = [&](P3 q) { return P3{q.x + at.x, q.y + at.y, q.z + at.z}; };
    w.start = put(p.Spot(p.start)); w.exit = put(p.Spot(p.exit));
    const auto d = p.Steps(p.start); int most = 1; for (int x : d) most = std::max(most, x);
    int mid = -1; float best = 1e9f;                              // the generator stands half way
    for (int i = 0; i < (int)d.size(); ++i) {
        if (d[i] <= 0 || p.c[i].stair >= 0 || i == p.exit) continue;
        bool step = false; for (int j : p.From(i)) step |= p.c[j].stair >= 0;
        if (step) continue;
        w.spots.push_back(put(p.Spot(i))); w.dist.push_back((float)d[i] / most); w.room.push_back(p.c[i].prop ? 0.3f : house::kCell * 0.5f - 1.f);
        if (const float s = std::fabs((float)d[i] / most - 0.4f) + (p.c[i].prop ? 0.3f : 0.f); s < best) { best = s; mid = (int)w.spots.size() - 1; }
    }
    if (mid >= 0) { w.engine = w.spots[mid]; w.spots.erase(w.spots.begin() + mid); w.dist.erase(w.dist.begin() + mid); w.room.erase(w.room.begin() + mid); } else w.engine = w.exit;
    for (auto& h : b.hides) w.hides.push_back(put(h));
    return w;
}

bool Night::Near(P3 a, P3 b, float r) const { return std::hypot(a.x - b.x, a.z - b.z) < r && std::fabs(a.y - b.y) < 2.5f; }
void Night::Begin(const Run& r, const Meta& m, const Options& o, const Places& where, uint32_t luck) {
    *this = Night(); kind = r.kind; rules = RulesOf(r, o); at = where; rng = house::Rng(Mix(rules.seed ^ luck, 99));
    speed = Speed(r, m); reach = 1.7f + 0.6f * r.boon[B_Reach]; sense = r.boon[B_Sense] ? 4.f + 10.f * r.boon[B_Sense] : 0.f; compass = r.boon[B_Compass] > 0;
    wards = Count(r, m, B_Ward); stuns = Count(r, m, B_Stun); dashes = r.boon[B_Dash]; foeSpeed = rules.slow;
    capacity = r.kind == K_Dawn ? 1 + r.boon[B_Bag] : (int)Capacity(r);
    if (rules.Has(C_Blind)) { sense = 0; compass = false; }
    dark = rules.Has(C_Dark); next = 1; hour = 0;
    // loot: far from the start and from each other
    std::vector<int> left; for (int i = 0; i < (int)at.spots.size(); ++i) left.push_back(i);
    auto take = [&](float min) {
        int best = -1; float most = -1;
        for (int k = 0; k < 6 && !left.empty(); ++k) {
            const int j = rng.Int((int)left.size()); const P3 p = at.spots[left[j]]; float s = 40;
            for (auto& t : things) s = std::min(s, std::hypot(p.x - t.p.x, p.z - t.p.z) + std::fabs(p.y - t.p.y) * 2);
            if (left[j] < (int)at.dist.size() && at.dist[left[j]] < min) s *= 0.4f;
            if (s > most) { most = s; best = j; }
        }
        P3 p = at.exit; if (best >= 0) { p = at.spots[left[best]]; left.erase(left.begin() + best); }
        return p;
    };
    if (kind == K_Curse) {
        for (int i = 0; i < 3; ++i) Soul(at.start);
        soulT = 2.f + 4.f * rng.F();
    } else if (kind == K_Thief) {
        const int n = std::min((int)at.spots.size(), 9 + rules.size * 3); const float want = Quota(r.contract) * 0.75f; float sum = 0;
        for (int i = 0; i < n; ++i) {
            int k = rng.Int(100); k = k < 26 ? 0 : k < 46 ? 1 : k < 64 ? 2 : k < 76 ? 3 : k < 86 ? 4 : k < 93 ? 5 : k < 97 ? 6 : 7;
            if (sum < want * i / n * 0.8f) k = std::min(kLootCount - 1, k + 2);
            sum += kLoot[k].value; things.push_back({take(k > 4 ? 0.6f : 0.2f), TH_Loot, k, false, next++});
        }
        open = true;
    } else canT = 1;
}
static P3 Any(house::Rng& rng, const Places& at) {              // any point of the free floor
    if (at.spots.empty()) return at.exit;
    const int i = rng.Int((int)at.spots.size()); P3 p = at.spots[i];
    if (i < (int)at.room.size()) { p.x += (rng.F() * 2 - 1) * at.room[i]; p.z += (rng.F() * 2 - 1) * at.room[i]; }
    return p;
}
void Night::Soul(P3 me) {
    P3 p = at.exit;
    for (int k = 0; k < 12; ++k) {                              // only not on top of the player or of another one
        p = Any(rng, at); bool good = !Near(me, p, 7);
        for (auto& t : things) good = good && (t.taken || !Near(t.p, p, 4));
        if (good) break;
    }
    things.push_back({p, TH_Soul, 0, false, next++, 25.f + 35.f * rng.F()});
}
P3 Night::Free() {
    P3 best = at.exit; float most = -1;
    for (int k = 0; k < 8 && !at.spots.empty(); ++k) {
        const P3 p = at.spots[rng.Int((int)at.spots.size())]; float s = std::min(30.f, std::hypot(p.x - at.engine.x, p.z - at.engine.z) + std::fabs(p.y - at.engine.y));
        for (auto& t : things) if (!t.taken && Near(p, t.p, 3)) s = 0;
        if (s > most) { most = s; best = p; }
    }
    return best;
}
bool Night::Hunts() const { return !over && !dead && !hidden && (angry || huntT > 0 || (kind == K_Dawn && light <= 0)); }
float Night::Moves() const {
    float k = speed * (dashT > 0 ? 1.6f : 1.f);
    if (kind == K_Thief && capacity > 0) k *= 1.f - 0.45f * std::min(1.f, (float)weight / capacity);
    return k;
}
void Night::Died() {
    dead = true; hurt = true; dashT = leaveT = 0; stunT = 0;
    if (kind == K_Thief) { over = true; won = false; }
}
void Night::Back() { dead = false; safeT = 6; carried = weight = 0; cans = 0; }

std::vector<Happened> Night::Step(const Input& in) {
    std::vector<Happened> ev; const float dt = in.dt;
    if (over || dt <= 0) return ev;
    if (stunT > 0 && (stunT -= dt) <= 0) { stunT = 0; ev.push_back({EV_StunOff, 0}); }
    if (dead || in.dead) return ev;                               // the clock stands while the player lies in bed
    const float was = clock; clock += dt; safeT = std::max(0.f, safeT - dt); dashT = std::max(0.f, dashT - dt); dashWait = std::max(0.f, dashWait - dt);

    // ---- the enemies come
    const float when[2] = {rules.granny, rules.grandpa};
    for (int i = 0; i < 2; ++i) if (!out[i] && when[i] >= 0 && clock >= when[i]) { out[i] = true; ev.push_back({EV_Foe, i}); }

    // ---- hiding: in a wardrobe, without being chased up to it
    bool chased = false; for (auto& f : in.foe) chased |= f.alive && f.chasing && stunT <= 0;
    chaseT = chased ? 1.5f : std::max(0.f, chaseT - dt);
    bool in_ = in.hiding; for (auto& h : at.hides) in_ |= Near(in.me, h, house::kHideR);
    stillT = in_ ? stillT + dt : 0;
    hidden = in_ && (hidden || (chaseT <= 0 && stillT > 0.6f));

    // ---- powers
    if (in.stun && stuns > 0 && stunT <= 0 && (out[0] || out[1])) { --stuns; stunT = 4; ev.push_back({EV_Stun, 0}); }
    if (in.dash && dashes > 0 && dashWait <= 0) { dashT = 2.5f; dashWait = 20.f - 4.f * (dashes - 1); }
    if (wards > 0 && stunT <= 0) for (int i = 0; i < 2; ++i) if (const FoeIn& f = in.foe[i]; f.alive && (f.chasing || kind == K_Dawn || huntT > 0 || angry) && std::hypot(f.p.x - in.me.x, f.p.z - in.me.z) < f.reach && std::fabs(f.p.y - in.me.y) < 3 && !hidden) {
        --wards; safeT = 2; ev.push_back({EV_Ward, i}); break;
    }

    // ---- the hounds
    huntT = std::max(0.f, huntT - dt);
    if (rules.Has(C_Hunt) && (int)(clock / 25) > (int)(was / 25)) huntT = 4;

    // ---- things
    if (roam && kind == K_Thief && (roamT += dt) > 120) {
        roamT = 0;
        for (auto& t : things) if (!t.taken && !Near(in.me, t.p, 15)) { t.p = Free(); ev.push_back({EV_Moved, t.id}); }
    }
    if (kind == K_Curse) {                                      // souls come all the time and do not wait for ever
        int lying = 0; const int most = 4 + rules.size;
        for (size_t i = 0; i < things.size(); ++i) {
            if (things[i].taken) continue;
            if ((things[i].left -= dt) > 0 || (things[i].left > -20 && Near(in.me, things[i].p, 8))) { ++lying; continue; }      // not from under the nose
            things[i].taken = true; ev.push_back({EV_Gone, things[i].id});
        }
        if (lying < most && (soulT -= dt) <= 0) { soulT = 2.f + 5.f * rng.F(); Soul(in.me); ev.push_back({EV_New, next - 1}); }
        if (things.size() > 64) things.erase(std::remove_if(things.begin(), things.end(), [](const Thing& t) { return t.taken; }), things.end());
    }
    for (auto& t : things) {
        if (t.taken || !Near(in.me, t.p, reach)) continue;
        roamT = 0;
        if (t.kind == TH_Soul) { t.taken = true; ++got; ev.push_back({EV_Taken, t.id}); if (got >= rules.need && !open) { open = true; ev.push_back({EV_Open, 0}); } }
        else if (t.kind == TH_Can) { if (cans < capacity) { t.taken = true; ++cans; ev.push_back({EV_Taken, t.id}); } }
        else if (weight + kLoot[t.loot].weight <= capacity) { t.taken = true; weight += kLoot[t.loot].weight; carried += kLoot[t.loot].value; ev.push_back({EV_Taken, t.id}); }
    }
    const bool gate = Near(in.me, at.exit, 2.6f);
    if (kind == K_Thief) {
        if (gate && carried > 0) { banked += carried; ev.push_back({EV_Bank, carried}); carried = weight = 0; }
        if (!angry && clock >= rules.anger) { angry = true; ev.push_back({EV_Anger, 0}); }
        leaveT = gate && in.use ? leaveT + dt : 0;
        if (leaveT >= 1.2f) { over = won = true; ev.push_back({EV_Won, 0}); }
    } else if (kind == K_Curse) {
        if (open && gate) { over = won = true; ev.push_back({EV_Won, 0}); }
    } else {
        const bool lit = light > 0;
        light = std::max(0.f, light - rules.drain * dt);
        if (cans > 0 && Near(in.me, at.engine, 2.6f)) { light = std::min(100.f, light + 36.f * cans); cans = 0; if (!lit) ev.push_back({EV_LightOn, 0}); }
        else if (lit && light <= 0) ev.push_back({EV_LightOff, 0});
        int lying = 0; for (auto& t : things) lying += !t.taken;
        if ((canT -= dt) <= 0) { canT = 9; if (lying < 3) { things.push_back({Free(), TH_Can, 0, false, next++}); ev.push_back({EV_New, next - 1}); } }
        if (const int h = std::min(6, (int)(clock / rules.length * 6)); h > hour) { hour = h; if (h < 6) ev.push_back({EV_Hour, h}); }
        if (clock >= rules.length) { over = won = true; ev.push_back({EV_Won, 0}); }
    }
    return ev;
}
} // namespace nights
