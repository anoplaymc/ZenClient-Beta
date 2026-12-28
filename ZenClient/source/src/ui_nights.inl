// ZenClient - the long modes: what is drawn over the game, the pages of the mode tab, the editor of houses.
// Included from ui.cpp inside its anonymous namespace. The rules are nights.hpp, the houses house.hpp.

struct NightView { nights::View v; house::Plan plan; P3 origin; bool away = false; int rev = -1; std::vector<uint8_t> seen; } g_nt;
int g_ntPage = 0;

void NightsRead() {
    std::lock_guard<std::mutex> lk(nights::g_nights.m);
    auto& s = nights::g_nights;
    g_nt.v = s.v; g_nt.away = s.away; g_nt.origin = s.origin; g_nt.seen = s.seen;
    if (g_nt.rev != s.planRev) { g_nt.rev = s.planRev; g_nt.plan = s.plan; }
}
ImU32 NtCol() { return g_cfg.ntHudAccent ? Accent() : Col3(g_cfg.ntCol); }
const Icon kBoonIcons[nights::B_Count] = {IC_BOLT, IC_TARGET, IC_EYE, IC_BADGE, IC_BELL, IC_ARROW, IC_CLOCK, IC_HEART, IC_STAR, IC_HIDE, IC_NAVI, IC_BOX, IC_POWER, IC_AIM};
std::string Souls(int n) {
    const int a = n % 100, b = n % 10; char t[40];
    snprintf(t, sizeof t, "%d %s", n, a > 10 && a < 20 ? "душ" : b == 1 ? "душа" : b > 1 && b < 5 ? "души" : "душ"); return t;
}
std::string Coins(int n) {
    const int a = n % 100, b = n % 10; char t[40];
    snprintf(t, sizeof t, "%d %s", n, a > 10 && a < 20 ? "монет" : b == 1 ? "монета" : b > 1 && b < 5 ? "монеты" : "монет"); return t;
}
std::string NightKey(int bind, int own) {
    if (g_cfg.binds[bind]) return KeyName(g_cfg.binds[bind]);
    return BindOwner(own) >= 0 ? "—" : KeyName(own);
}
void NtBack(ImDrawList* dl, ImVec2 a, ImVec2 b, float alpha, float r) {
    r = std::min(r, std::min(b.x - a.x, b.y - a.y) * 0.5f);
    Shadow(dl, a, b, r, 9 * S, 0.4f * alpha); Panel(dl, a, b, Col3(g_cfg.wmBgCol, alpha), r, OverGlass(dl, g_cfg.blurHud));
    dl->AddRect(a, b, A(WithAlpha(NtCol(), 0.28f * alpha)), r, 0, 1.2f * S);
}
void Mid(ImDrawList* dl, ImFont* f, float cx, float y, ImU32 c, const std::string& t) { Text(dl, f, ImVec2(cx - TextSize(f, t.c_str()).x * 0.5f, y), c, t.c_str()); }

// the ordinary game in another house: ui_homes.inl
struct HomeView { bool on = false, building = false, lair = false, hidden = false; std::vector<homes::Mark> marks; P3 foe[2]; bool foeOn[2] = {}; int found = 0, total = 0; std::string hint; float hold = 0; } g_hm;
const Icon kMarkIcons[homes::MK_Count] = {IC_EXIT, IC_POWER, IC_BOLT, IC_CART, IC_GHOST};
bool MarkFound(const homes::Mark& m) { return m.cell >= 0 && m.cell < (int)g_nt.seen.size() && g_nt.seen[m.cell]; }
void HomesRead(); void DrawHomes(ImDrawList* dl, ImVec2 disp, bool show);

// ================================================================== the card of the night
void NightCard(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; const auto& v = g_nt.v; const float k = c.ntHudScale;
    const ImU32 col = NtCol(), red = RGBA(255, 84, 92);
    char b[128]; std::string title = "Ночь " + std::to_string(v.run.night), task, right; float part = 0; ImU32 bar = col;
    if (v.rules.boss) title += " · кровавая";
    if (v.run.kind == nights::K_Curse) {
        task = v.open ? (v.got - v.rules.need < nights::kMostExtra ? "Выход открыт. Лишние души — в награду" : "Идите к выходу") : "Соберите души"; snprintf(b, sizeof b, "%d / %d", v.got, v.rules.need); right = b; part = v.rules.need ? std::min(1.f, (float)v.got / v.rules.need) : 1.f;
    } else if (v.run.kind == nights::K_Thief) {
        snprintf(b, sizeof b, "Ночь %d из %d", v.run.day + 1, nights::kContractDays); title = b;
        const float left = v.rules.anger - v.clock;
        task = v.angry ? "Вас ищут: уходите" : "Тихо ещё " + ClockText(std::max(0.f, left)); const int quota = nights::Quota(v.run.contract), have = v.run.bank + v.run.money + v.banked;
        snprintf(b, sizeof b, "%d / %d", have, quota); right = b; part = std::min(1.f, (float)have / quota); if (v.angry) bar = red;
    } else {
        const float t = v.rules.length > 0 ? std::min(1.f, v.clock / v.rules.length) : 0.f; const int m = (int)(t * 360);
        snprintf(b, sizeof b, "%d:%02d", m / 60, m % 60); right = b; task = v.light <= 0 ? "Света нет: заправьте генератор" : v.light < 25 ? "Топливо на исходе" : "Продержитесь до 6:00";
        part = v.light / 100.f; if (v.light < 25) bar = red;
    }
    std::vector<std::pair<std::string, ImU32>> chips;
    if (v.run.kind != nights::K_Thief) chips.push_back({"Жизни " + std::to_string(v.lives), v.lives > 1 ? C_TEXT : red});
    if (v.run.kind == nights::K_Thief) { snprintf(b, sizeof b, "Сумка %d / %d кг · %d", v.weight, v.capacity, v.carried); chips.push_back({b, v.weight > v.capacity * 0.7f ? RGBA(255, 190, 90) : C_TEXT}); }
    if (v.run.kind == nights::K_Dawn) { snprintf(b, sizeof b, "Канистры %d / %d", v.cans, v.capacity); chips.push_back({b, v.cans ? col : C_TEXT}); }
    if (v.wards) chips.push_back({"Обереги " + std::to_string(v.wards), C_TEXT});
    if (v.stuns || v.stunT > 0) { if (v.stunT > 0) snprintf(b, sizeof b, "Оглушены %.0f с", std::ceil(v.stunT)); else snprintf(b, sizeof b, "%s: оглушение %d", NightKey(BA_NightStun, 'Q').c_str(), v.stuns); chips.push_back({b, v.stunT > 0 ? col : C_TEXT}); }
    if (v.run.boon[nights::B_Dash]) { if (v.dashWait > 0) snprintf(b, sizeof b, "Рывок через %.0f с", std::ceil(v.dashWait)); else snprintf(b, sizeof b, "%s: рывок", NightKey(BA_NightDash, 'F').c_str()); chips.push_back({b, v.dashWait > 0 ? C_DIM : col}); }
    static const char* who[2] = {"Гренни", "Дед"};
    for (int i = 0; i < 2; ++i) if (v.wait[i] > 0 && v.wait[i] < 60) { snprintf(b, sizeof b, "%s через %.0f с", who[i], std::ceil(v.wait[i])); chips.push_back({b, C_DIM}); }
    if (v.hidden) chips.push_back({"Вас не видно", RGBA(126, 214, 150)});
    // ---- layout
    ImFont* fs = F_Small; const float s1 = F_Semi->FontSize * k, s2 = fs->FontSize * k, pad = 14 * S * k, w = 270 * S * k, ch = s2 + 10 * S * k;
    float x = 0; int rows = chips.empty() ? 0 : 1; std::vector<ImVec2> at;
    for (auto& q : chips) { const float cw = WSize(fs, s2, q.first).x + 16 * S * k; if (x > 0 && x + cw > w - pad * 2) { x = 0; ++rows; } at.push_back(ImVec2(x, (rows - 1) * (ch + 5 * S * k))); x += cw + 5 * S * k; }
    const float h = pad * 2 + s1 + 5 * S * k + s2 + 9 * S * k + 6 * S * k + (rows ? 10 * S * k + rows * ch + (rows - 1) * 5 * S * k : 0);
    const int e = CornerEdge(c.ntHudPos); const float y = TakeEdge(e, h, disp.y); const ImVec2 a(c.ntHudPos & 1 ? disp.x - 12 * S - w : 12 * S, y), z(a.x + w, a.y + h);
    NtBack(dl, a, z, c.ntHudAlpha, c.ntHudRound * S * k);
    const bool shade = c.ntHudAlpha < 0.4f; float yy = a.y + pad;
    WText(dl, F_Semi, s1, ImVec2(a.x + pad, yy), v.rules.boss ? red : C_TEXT, title, shade);
    const float rw = WSize(F_Semi, s1, right).x; WText(dl, F_Semi, s1, ImVec2(z.x - pad - rw, yy), col, right, shade); yy += s1 + 5 * S * k;
    WText(dl, fs, s2, ImVec2(a.x + pad, yy), v.angry || (v.run.kind == nights::K_Dawn && v.light < 25) ? red : v.open && v.run.kind == nights::K_Curse ? col : C_DIM, task, shade); yy += s2 + 9 * S * k;
    dl->AddRectFilled(ImVec2(a.x + pad, yy), ImVec2(z.x - pad, yy + 6 * S * k), A(RGBA(255, 255, 255, 0.10f)), 3 * S * k);
    const float full = Anim("##ntbar", part, 8.f) * (w - pad * 2); if (full > 2) dl->AddRectFilled(ImVec2(a.x + pad, yy), ImVec2(a.x + pad + full, yy + 6 * S * k), A(bar), 3 * S * k);
    yy += 16 * S * k;
    for (size_t i = 0; i < chips.size(); ++i) {
        const ImVec2 p(a.x + pad + at[i].x, yy + at[i].y); const float cw = WSize(fs, s2, chips[i].first).x + 16 * S * k;
        dl->AddRectFilled(p, ImVec2(p.x + cw, p.y + ch), A(RGBA(255, 255, 255, 0.07f)), ch * 0.5f); WText(dl, fs, s2, ImVec2(p.x + 8 * S * k, p.y + (ch - s2) * 0.5f), chips[i].second, chips[i].first, shade);
    }
}

// ================================================================== the plan of the house
void PlanDraw(ImDrawList* dl, const house::Plan& p, int fl, const std::function<ImVec2(float, float)>& at, const std::vector<uint8_t>* seen, float th, float alpha, bool tint) {
    const float C = house::kCell;
    for (int z = 0; z < p.h; ++z) for (int x = 0; x < p.w; ++x) {
        const int i = p.At(x, z, fl); if (!p.Room(i) || (seen && (i >= (int)seen->size() || !(*seen)[i]))) continue;
        const ImU32 fill = tint ? WithAlpha(Hsv(p.c[i].room * 0.137f, 0.35f, 0.55f), 0.55f * alpha) : RGBA(150, 160, 178, 0.30f * alpha);
        dl->AddQuadFilled(at(x * C, z * C), at((x + 1) * C, z * C), at((x + 1) * C, (z + 1) * C), at(x * C, (z + 1) * C), A(fill));
        if (p.c[i].stair >= 0) for (int s = 1; s < 5; ++s) {      // steps
            const bool along = p.c[i].stair % 2 == 0; const float t = s / 5.f * C;
            dl->AddLine(along ? at(x * C + t, z * C + 0.8f) : at(x * C + 0.8f, z * C + t), along ? at(x * C + t, (z + 1) * C - 0.8f) : at((x + 1) * C - 0.8f, z * C + t), A(RGBA(255, 255, 255, 0.45f * alpha)), th * 0.8f);
        }
    }
    for (int z = 0; z < p.h; ++z) for (int x = 0; x < p.w; ++x) {
        const int i = p.At(x, z, fl); if (!p.Room(i) || (seen && !(*seen)[i])) continue;
        for (int d = 0; d < 4; ++d) {
            const int v = p.Border(i, d); if (v == house::E_Open || (d > 1 && p.Room(p.Next(i, d)) && !(seen && !(*seen)[p.Next(i, d)]))) continue;
            const float x0 = (x + (d == 0)) * C, z0 = (z + (d == 1)) * C, x1 = d % 2 == 0 ? x0 : x0 + C, z1 = d % 2 == 0 ? z0 + C : z0;
            const ImU32 c = A(RGBA(235, 238, 245, 0.85f * alpha));
            if (v == house::E_Wall) dl->AddLine(at(x0, z0), at(x1, z1), c, th);
            else { const float g = 0.22f; dl->AddLine(at(x0, z0), at(x0 + (x1 - x0) * g, z0 + (z1 - z0) * g), c, th); dl->AddLine(at(x1 - (x1 - x0) * g, z1 - (z1 - z0) * g), at(x1, z1), c, th); }
        }
    }
}
void NightMap(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; const auto& v = g_nt.v; const house::Plan& p = g_nt.plan;
    if (!g_nt.away || p.c.empty() || g_nt.seen.size() != p.c.size() || (v.on && v.rules.Has(nights::C_Blind))) return;
    const float R = c.ntMiniSize * S * 0.5f, y = TakeEdge(CornerEdge(c.ntMiniPos), R * 2, disp.y); const ImVec2 a(c.ntMiniPos & 1 ? disp.x - 12 * S - R * 2 : 12 * S, y), b(a.x + R * 2, a.y + R * 2), o(a.x + R, a.y + R);
    NtBack(dl, a, b, c.ntMiniAlpha, c.ntHudRound * S);
    const P3 me{v.me.x - g_nt.origin.x, v.me.y - g_nt.origin.y, v.me.z - g_nt.origin.z}; const int fl = p.f > 1 && me.y > house::kTall - 1.5f ? 1 : 0;
    const float px = R / 22.f, cs = c.ntMiniTurn ? std::cos(v.yaw) : 1.f, sn = c.ntMiniTurn ? std::sin(v.yaw) : 0.f;
    auto at = [&](float x, float z) { x -= me.x; z -= me.z; return ImVec2(o.x + (x * cs - z * sn) * px, o.y - (x * sn + z * cs) * px); };
    dl->PushClipRect(ImVec2(a.x + 3 * S, a.y + 3 * S), ImVec2(b.x - 3 * S, b.y - 3 * S), true);
    const bool all = v.on && v.meta.perk[nights::P_Map] > 0;
    PlanDraw(dl, p, fl, at, all ? nullptr : &g_nt.seen, 1.8f * S, 1.f, false);
    auto dot = [&](P3 w, ImU32 col, float r, bool rim) {
        w = {w.x - g_nt.origin.x, w.y - g_nt.origin.y, w.z - g_nt.origin.z}; const bool level = std::fabs(w.y - me.y) < 3; ImVec2 q = at(w.x, w.z);
        const float m = R - 8 * S; if (std::max(std::fabs(q.x - o.x), std::fabs(q.y - o.y)) > m) { if (!rim) return; const float t = m / std::max(std::fabs(q.x - o.x), std::fabs(q.y - o.y)); q = ImVec2(o.x + (q.x - o.x) * t, o.y + (q.y - o.y) * t); }
        dl->AddCircleFilled(q, r * S, A(WithAlpha(col, level ? 1.f : 0.4f)), 14);
    };
    if (v.on && v.fight) {
        for (auto& t : v.things) if (!t.taken && world::Dist(t.p, v.me) < std::max(v.sense, 9.f)) dot(t.p, t.kind == nights::TH_Can ? RGBA(255, 120, 90) : NtCol(), 3.2f, false);
        const int gate = p.exit; if (gate >= 0 && (all || v.compass || g_nt.seen[gate])) dot(v.exit, v.open ? RGBA(110, 235, 150) : RGBA(170, 180, 190), 4.5f, v.compass || v.open);
        if (v.run.kind == nights::K_Dawn) dot(v.engine, RGBA(255, 214, 110), 4.5f, true);
        if (c.ntMiniFoes) for (int i = 0; i < 2; ++i) if (v.foeOn[i]) dot(v.foe[i], RGBA(255, 78, 92), 5.f, true);
    }
    if (g_hm.on) {
        for (auto& m : g_hm.marks) if (c.hmMarks == 2 || (c.hmMarks == 1 && MarkFound(m))) dot(m.p, m.kind == homes::MK_Hatch ? RGBA(190, 130, 255) : m.kind == homes::MK_Car ? RGBA(255, 200, 100) : RGBA(110, 235, 150), m.kind == homes::MK_Panel || m.kind == homes::MK_Fuse ? 3.2f : 4.8f, true);
        if (c.ntMiniFoes) for (int i = 0; i < 2; ++i) if (g_hm.foeOn[i]) dot(g_hm.foe[i], RGBA(255, 78, 92), 5.f, true);
        if (c.hmCount && g_hm.total) { const std::string n = "Вещи " + std::to_string(g_hm.found) + " / " + std::to_string(g_hm.total); Text(dl, F_Small, ImVec2(b.x - 10 * S - TextSize(F_Small, n.c_str()).x, b.y - 22 * S), C_TEXT, n.c_str()); }
    }
    dl->PopClipRect();
    const float t = c.ntMiniTurn ? 0.f : v.yaw, l = 8 * S; const ImVec2 d(std::sin(t), -std::cos(t));
    dl->AddTriangleFilled(ImVec2(o.x + d.x * l, o.y + d.y * l), ImVec2(o.x - d.x * l * 0.7f - d.y * l * 0.65f, o.y - d.y * l * 0.7f + d.x * l * 0.65f), ImVec2(o.x - d.x * l * 0.7f + d.y * l * 0.65f, o.y - d.y * l * 0.7f - d.x * l * 0.65f), A(IM_COL32_WHITE));
    if (p.f > 1) Text(dl, F_Small, ImVec2(a.x + 10 * S, b.y - 22 * S), C_DIM, fl ? "2 этаж" : "1 этаж");
}

// ================================================================== marks in the world
void NightMarks(ImDrawList* dl) {
    const auto& v = g_nt.v; if (!g_nv.cam.ok || !g_nv.run) return;
    ImVec2 q; char b[64]; const ImU32 col = NtCol();
    auto tag = [&](P3 p, const std::string& t, ImU32 c, float up) { if (WPoint(Up(p, up), q)) { snprintf(b, sizeof b, " · %.0f м", world::Dist(p, v.me)); WTag(dl, q, t + b, c, 1.f, true); } };
    for (auto& t : v.things) {
        if (t.taken) continue; const float d = world::Dist(t.p, v.me); if (d > v.sense && !(d < 5 && t.kind == nights::TH_Loot)) continue;
        if (t.kind == nights::TH_Loot) { const auto& l = nights::kLoot[t.loot]; snprintf(b, sizeof b, "%s: %d, %d кг", l.name, l.value, l.weight); const bool fits = v.weight + l.weight <= v.capacity; if (WPoint(Up(t.p, 2.2f), q)) WTag(dl, q, b, fits ? col : RGBA(255, 120, 110), 1.f, true); }
        else tag(t.p, t.kind == nights::TH_Can ? "Канистра" : "Душа", t.kind == nights::TH_Can ? RGBA(255, 130, 100) : col, 2.3f);
    }
    const float e = world::Dist(v.exit, v.me);
    if (v.run.kind != nights::K_Dawn && (v.compass || e < 16 || (v.open && v.run.kind == nights::K_Curse && !v.rules.Has(nights::C_Blind)))) tag(v.exit, v.open ? "Выход" : "Выход закрыт", v.open ? RGBA(110, 235, 150) : RGBA(170, 180, 190), 5.2f);
    if (v.run.kind == nights::K_Dawn && !v.rules.Has(nights::C_Blind) && (v.cans > 0 || v.light < 40 || world::Dist(v.engine, v.me) < 14)) { snprintf(b, sizeof b, "Генератор %.0f %%", v.light); tag(v.engine, b, v.light < 25 ? RGBA(255, 84, 92) : RGBA(255, 214, 110), 2.8f); }
}

// ================================================================== between the nights
void KeyLine(ImDrawList* dl, float cx, float y, std::initializer_list<std::pair<std::string, std::string>> v) {
    float w = 0; for (auto& q : v) w += TextSize(F_Semi, q.first.c_str()).x + 32 * S + TextSize(F_Body, q.second.c_str()).x + 26 * S;
    float x = cx - (w - 26 * S) * 0.5f;
    for (auto& q : v) {
        const float kw = TextSize(F_Semi, q.first.c_str()).x + 22 * S; dl->AddRectFilled(ImVec2(x, y), ImVec2(x + kw, y + 30 * S), A(RGBA(255, 255, 255, 0.10f)), 8 * S);
        Text(dl, F_Semi, ImVec2(x + 11 * S, y + (30 * S - F_Semi->FontSize) * 0.5f), C_TEXT, q.first.c_str()); Text(dl, F_Body, ImVec2(x + kw + 10 * S, y + (30 * S - F_Body->FontSize) * 0.5f), C_DIM, q.second.c_str());
        x += kw + 10 * S + TextSize(F_Body, q.second.c_str()).x + 26 * S;
    }
}
void NightRest(ImDrawList* dl, ImVec2 disp, float k) {
    const auto& v = g_nt.v; const nights::Run& r = v.run; const float cx = disp.x * 0.5f, sb = g_alpha; const ImU32 col = NtCol(), red = RGBA(255, 84, 92); char b[160];
    g_alpha *= k; dl->AddRectFilled(ImVec2(0, 0), disp, A(RGBA(6, 7, 10, 0.66f)));
    const float lift = (1 - k) * 18 * S;
    if (r.state == nights::ST_Over) {
        const int lines = (int)std::min<size_t>(v.last.deeds.size(), 4); const ImVec2 size(std::min(520 * S, disp.x - 24 * S), (270 + lines * 24) * S), q(cx - size.x * 0.5f, disp.y * 0.5f - size.y * 0.5f + lift), e(q.x + size.x, q.y + size.y);
        Shadow(dl, q, e, 22 * S, 22 * S, 0.8f); dl->AddRectFilled(q, e, A(Col3(g_cfg.menuBg, 0.97f)), 22 * S); dl->AddRect(q, e, A(WithAlpha(red, 0.5f)), 22 * S, 0, 1.5f * S);
        Mid(dl, F_Huge, cx, q.y + 22 * S, red, r.kind == nights::K_Thief ? "Контракт сорван" : "Забег окончен");
        if (r.kind == nights::K_Thief) snprintf(b, sizeof b, "Закрыто контрактов: %d, всего вынесено: %d", r.contract, r.taken); else snprintf(b, sizeof b, "Пройдено ночей: %d", r.night - 1);
        Mid(dl, F_Title, cx, q.y + 84 * S, C_TEXT, b);
        Mid(dl, F_Body, cx, q.y + 116 * S, r.cheated ? C_DIM : col, r.cheated ? std::string("Души и рекорды не засчитаны: были включены функции клиента") : "За забег: " + Souls(r.souls) + (v.last.record ? " · новый рекорд" : ""));
        for (int i = 0; i < lines; ++i) Mid(dl, F_Small, cx, q.y + (146 + i * 24) * S, C_DIM, std::string("Достижение «") + nights::kDeeds[v.last.deeds[i]].name + "»: +" + Souls(nights::kDeeds[v.last.deeds[i]].souls));
        KeyLine(dl, cx, e.y - 84 * S, {{"Enter", "новый забег"}}); KeyLine(dl, cx, e.y - 44 * S, {{"Backspace", "в главное меню"}});
        g_alpha = sb; return;
    }
    const bool shop = r.state == nights::ST_Shop; std::vector<int> have; for (int i = 0; i < 6; ++i) if (r.offer[i] >= 0) have.push_back(i);
    const float top = disp.y * 0.5f - 236 * S + lift; std::string head, sub;
    if (shop) {
        head = "Лавка"; const int days = nights::kContractDays - r.day, quota = nights::Quota(r.contract);
        snprintf(b, sizeof b, v.last.paid ? "Контракт закрыт! Следующий: %s за %d ночи" : "Набрано %s, осталось ночей: %d", v.last.paid ? Coins(quota).c_str() : (std::to_string(r.bank + r.money) + " из " + std::to_string(quota)).c_str(), days); sub = b;
    } else { head = "Ночь " + std::to_string(r.night) + " пройдена"; sub = r.picks > 1 ? "Выберите два усиления" : "Выберите усиление"; }
    Mid(dl, F_Huge, cx, top, C_TEXT, head); Mid(dl, F_Title, cx, top + 56 * S, C_DIM, sub);
    std::string got = r.cheated ? std::string("Души не засчитываются: были включены функции клиента") : "+" + Souls(v.last.souls) + " · всего " + std::to_string(v.meta.souls); if (shop) got = "За ночь: " + Coins(v.last.money) + " · " + got; for (int d : v.last.deeds) got += std::string(" · «") + nights::kDeeds[d].name + "»";
    if (v.last.won || v.last.souls || v.last.money || shop) Mid(dl, F_Body, cx, top + 86 * S, col, got);
    const int n = (int)have.size(); const float gap = 14 * S, cw = n ? std::min(206 * S, (disp.x - 40 * S - gap * (n - 1)) / n) : 0, chh = 226 * S; float x = cx - (n * cw + (n - 1) * gap) * 0.5f; const float y = top + 122 * S;
    for (int j = 0; j < n; ++j, x += cw + gap) {
        const int i = have[j], id = r.offer[i]; const auto& d = nights::kBoons[id]; const int price = nights::PriceOf(r, id); const bool can = !shop || r.money + r.bank >= price; const ImVec2 a(x, y), e(x + cw, y + chh);
        Shadow(dl, a, e, 16 * S, 12 * S, 0.6f); dl->AddRectFilled(a, e, A(Col3(g_cfg.menuBg, 0.96f)), 16 * S); dl->AddRect(a, e, A(WithAlpha(can ? col : C_FAINT, 0.55f)), 16 * S, 0, 1.4f * S);
        dl->AddCircleFilled(ImVec2(x + cw * 0.5f, y + 42 * S), 24 * S, A(WithAlpha(col, can ? 0.16f : 0.06f)), 40); DrawIcon(dl, kBoonIcons[d.icon], ImVec2(x + cw * 0.5f, y + 42 * S), 12 * S, A(can ? col : C_FAINT));
        ImFont* f = TextSize(F_Semi, d.name).x < cw - 16 * S ? F_Semi : F_Small; Mid(dl, f, x + cw * 0.5f, y + 76 * S, can ? C_TEXT : C_DIM, d.name);
        dl->PushClipRect(ImVec2(a.x, y + 98 * S), ImVec2(e.x, e.y - 42 * S), true); TextWrapped(dl, F_Small, ImVec2(x + 12 * S, y + 102 * S), C_DIM, d.desc, cw - 24 * S); dl->PopClipRect();
        const int lv = r.boon[id]; std::string foot = shop ? Coins(price) : lv ? "сейчас " + std::to_string(lv) : "новое"; Text(dl, F_Small, ImVec2(e.x - 12 * S - TextSize(F_Small, foot.c_str()).x, e.y - 30 * S), can ? C_DIM : red, foot.c_str());
        const std::string key = std::to_string(i + 1); dl->AddRectFilled(ImVec2(a.x + 10 * S, e.y - 38 * S), ImVec2(a.x + 38 * S, e.y - 10 * S), A(RGBA(255, 255, 255, 0.10f)), 8 * S); Mid(dl, F_Semi, a.x + 24 * S, e.y - 24 * S - F_Semi->FontSize * 0.5f, C_TEXT, key);
    }
    const float ky = y + chh + 20 * S; const std::string re = "заменить, осталось " + std::to_string(r.rerolls);
    if (shop && r.rerolls) KeyLine(dl, cx, ky, {{"Enter", "следующая ночь"}, {"R", re}}); else if (shop || !n) KeyLine(dl, cx, ky, {{"Enter", "следующая ночь"}}); else if (r.rerolls) KeyLine(dl, cx, ky, {{"R", re}});
    g_alpha = sb;
}

void DrawNights(ImDrawList* dl, ImVec2 disp) {
    NightsRead(); HomesRead();
    const Config& c = g_cfg; const auto& v = g_nt.v; bool pause, arena;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); pause = g_snap.inPause; arena = g_snap.pvp.on && !LongMode(g_snap.pvp.mode); }
    static float vis = 0, rest = 0, build = 0, note = 0;
    const bool show = !pause && !c.cleanScreen && !MenuCovers();
    vis = Approach(vis, v.on && v.fight && show ? 1.f : 0.f, 10.f); rest = Approach(rest, v.on && !v.fight && !v.building && show && !g_open ? 1.f : 0.f, 9.f); build = Approach(build, v.on && v.building && show ? 1.f : 0.f, 12.f);
    const float sa = g_alpha;
    if (arena && g_nt.away && show && c.ntMini) { g_alpha = 1; NightMap(dl, disp); }
    DrawHomes(dl, disp, show);
    if (vis > 0.01f) {
        g_alpha = EaseOut(vis);
        if (c.ntMarks && !g_open) NightMarks(dl);
        if (c.ntHud) NightCard(dl, disp);
        if (c.ntMini) NightMap(dl, disp);
        const float cx = disp.x * 0.5f;
        if (v.leaveT > 0 || (v.run.kind == nights::K_Thief && world::Dist(v.exit, v.me) < 3)) {       // at the exit
            const std::string t = "Держите " + NightKey(BA_NightLeave, 'E') + ", чтобы уйти"; const float w = TextSize(F_Semi, t.c_str()).x + 36 * S, y = disp.y * 0.66f; const ImVec2 a(cx - w * 0.5f, y), b(cx + w * 0.5f, y + 40 * S);
            dl->AddRectFilled(a, b, A(RGBA(10, 11, 15, 0.8f)), 12 * S); dl->AddRectFilled(a, ImVec2(a.x + w * std::min(1.f, v.leaveT / 1.2f), b.y), A(WithAlpha(NtCol(), 0.45f)), 12 * S); Mid(dl, F_Semi, cx, y + (40 * S - F_Semi->FontSize) * 0.5f, C_TEXT, t);
        }
        if (v.titleT > 0) {                       // what this night is
            const float k = std::min(1.f, v.titleT) * std::min(1.f, (5 - v.titleT) / 0.4f + 0.05f), y = disp.y * 0.20f; g_alpha *= k;
            Mid(dl, F_Huge, cx + 2 * S, y + 3 * S, RGBA(0, 0, 0, 0.6f), "Ночь " + std::to_string(v.run.night)); Mid(dl, F_Huge, cx, y, v.rules.boss ? RGBA(255, 84, 92) : C_TEXT, "Ночь " + std::to_string(v.run.night));
            float yy = y + 58 * S; if (v.rules.boss) { Mid(dl, F_Title, cx, yy, RGBA(255, 84, 92), "Кровавая ночь: два усиления за победу"); yy += 30 * S; }
            for (int i = 0; i < nights::C_Count; ++i) if (v.rules.Has(i)) { const std::string t = std::string(nights::kCurses[i].name) + ". " + nights::kCurses[i].desc; Mid(dl, F_Semi, cx + 1, yy + 1, RGBA(0, 0, 0, 0.8f), t); Mid(dl, F_Semi, cx, yy, nights::kCurses[i].good ? RGBA(126, 214, 150) : RGBA(255, 190, 90), t); yy += 25 * S; }
        } else if (c.ntNote && !v.msg.empty()) {
            note = std::min(1.f, v.msgT / 0.4f) * std::min(1.f, (3.f - v.msgT) / 0.2f + 0.05f); g_alpha *= note; ImFont* f = TextSize(F_Huge, v.msg.c_str()).x < disp.x - 40 * S ? F_Huge : F_Title;
            Mid(dl, f, cx + 2 * S, disp.y * 0.22f + 3 * S, RGBA(0, 0, 0, 0.55f), v.msg); Mid(dl, f, cx, disp.y * 0.22f, C_TEXT, v.msg);
        }
    }
    if (rest > 0.01f && v.on) { g_alpha = 1; NightRest(dl, disp, EaseOut(rest)); }
    if (build > 0.01f) { g_alpha = build; dl->AddRectFilled(ImVec2(0, 0), disp, A(RGBA(4, 5, 7, 0.92f))); Mid(dl, F_Huge, disp.x * 0.5f, disp.y * 0.44f, C_TEXT, "Ночь " + std::to_string(v.run.night)); Mid(dl, F_Body, disp.x * 0.5f, disp.y * 0.44f + 60 * S, C_DIM, "Дом перестраивается"); }
    g_alpha = sa;
}

// ================================================================== the pages of the tab
void MapChoice(const char* id, const char* title, int* v, bool own) {
    ChoiceRow(id, title, v, house::kMapNames, house::MP_Count);
    Note(house::kMapNotes[std::min(*v, (int)house::MP_Own)], false);
    if (own && (*v == house::MP_Random || *v == house::MP_Any || *v == house::MP_Maze)) { static const char* n[] = {"Крошечный", "Небольшой", "Средний", "Большой", "Огромный"}; ChoiceRow("nts", "Размер дома", &g_cfg.ntSize, n, 5); }
}
void NightPlay(int kind) {
    Config& c = g_cfg;
    SectionLabel("НОВЫЙ ЗАБЕГ");
    MapChoice("ntm", "Карта", &c.ntMap, true);
    ChoiceRow("plv", "Начальный уровень врагов", &c.pvpLevel, kPvpLevels, 6);
    if (kind != nights::K_Thief) { IntSliderRow("ntl", "Жизни", &c.ntLives, 1, 9); ToggleRow("ntc", "Проклятия", "Со второй ночи дом получает случайные свойства: тьма, ищейки, ужин на двоих. За них дают больше душ", &c.ntCurses); }
    if (kind == nights::K_Dawn) SliderRow("ntt", "Длина ночи", &c.ntLength, 0.5f, 2.f, "×%.2f");
    if (g_nt.v.saved[kind].Live()) Note("Карта и число жизней изменятся только в новом забеге.");
    SectionLabel("КЛАВИШИ");
    BindRow(BA_NightStun); BindRow(BA_NightDash); if (kind == nights::K_Thief) BindRow(BA_NightLeave);
    static const char* tips[nights::K_Count] = {
        "Души появляются всё время и в случайных местах. Если долго не брать душу, она исчезнет и появится в другом. Когда выход открыт, можно собрать ещё до 10 душ: каждая прибавит одну к награде. Пройденные комнаты появляются на плане дома. Шкаф прячет, если враг не видел, как вы в него зашли. Каждая пятая ночь — кровавая: два проклятия, зато два усиления.",
        "Добыча поднимается сама, если подойти. Подойдите к воротам, чтобы сложить её, и можно идти за следующей. Попались — теряете то, что в сумке, и ночь заканчивается.",
        "Канистра поднимается сама. Подойдите с ней к генератору. Пока горит свет, враги просто ходят по дому, в темноте они идут прямо к вам."};
    Note(tips[kind]);
}
void NightPerks() {
    const auto& m = g_nt.v.meta; ImDrawList* dl = ImGui::GetWindowDrawList(); char id[24], b[64];
    const float w = ImGui::GetContentRegionAvail().x;
    { ImVec2 p = ImGui::GetCursorScreenPos(), e(p.x + w, p.y + 62 * S); Card(dl, p, e, 0, true); Text(dl, F_Big, ImVec2(p.x + 16 * S, p.y + 11 * S), Accent(), Souls(m.souls).c_str()); const std::string t = "Собрано за всё время: " + std::to_string(m.total); TextFit(dl, F_Small, ImVec2(p.x + 16 * S, p.y + 41 * S), C_DIM, t, w - 32 * S); ImGui::Dummy(ImVec2(w, 68 * S)); }
    SectionLabel("НАВСЕГДА");
    for (int i = 0; i < nights::P_Count; ++i) {
        const auto& d = nights::kPerks[i]; const int price = m.Price(i); const ImVec2 p = ImGui::GetCursorScreenPos(); const float h = 58 * S, bw = 118 * S; Card(dl, p, ImVec2(p.x + w, p.y + h), 0, m.perk[i] > 0);
        TextFit(dl, F_Semi, ImVec2(p.x + 14 * S, p.y + 10 * S), C_TEXT, d.name, w - bw - 100 * S); TextFit(dl, F_Small, ImVec2(p.x + 14 * S, p.y + 33 * S), C_DIM, d.desc, w - bw - 40 * S);
        for (int k = 0; k < d.most; ++k) { const ImVec2 q(p.x + w - bw - 24 * S - (d.most - k) * 12 * S, p.y + 19 * S); dl->AddCircleFilled(q, 4 * S, A(k < m.perk[i] ? Accent() : RGBA(255, 255, 255, 0.14f)), 14); }
        snprintf(id, sizeof id, "ntp%d", i); ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw - 10 * S, p.y + 12 * S)); if (price) snprintf(b, sizeof b, "%s", Souls(price).c_str()); else snprintf(b, sizeof b, "Куплено");
        if (Button(id, b, ImVec2(bw, 34 * S), price && m.souls >= price, F_Body) && price) { if (m.souls >= price) ActionNights(nights::NT_Perk, i); else Toast("Не хватает: " + Souls(price - m.souls), TK_Warning, TC_Game); }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h)); ImGui::Dummy(ImVec2(w, RowGap()));
    }
    SectionLabel("ДОСТИЖЕНИЯ");
    for (int i = 0; i < nights::D_Count; ++i) {
        const auto& d = nights::kDeeds[i]; const bool on = m.deeds >> i & 1; const ImVec2 p = ImGui::GetCursorScreenPos(); const float h = 52 * S; Card(dl, p, ImVec2(p.x + w, p.y + h), 0, on);
        DrawIcon(dl, on ? IC_CHECK : IC_FLAG, ImVec2(p.x + 24 * S, p.y + h * 0.5f), 9 * S, A(on ? Accent() : C_FAINT)); const std::string s = "+" + Souls(d.souls); const float sw = TextSize(F_Small, s.c_str()).x;
        TextFit(dl, F_Semi, ImVec2(p.x + 46 * S, p.y + 8 * S), on ? C_TEXT : C_DIM, d.name, w - 70 * S - sw); TextFit(dl, F_Small, ImVec2(p.x + 46 * S, p.y + 29 * S), C_DIM, d.desc, w - 60 * S); Text(dl, F_Small, ImVec2(p.x + w - 14 * S - sw, p.y + 11 * S), on ? Accent() : C_FAINT, s.c_str());
        ImGui::Dummy(ImVec2(w, h + RowGap()));
    }
}
void HouseLook();
void NightLook() {
    Config& c = g_cfg; static const std::initializer_list<const char*> corner = {"Слева сверху", "Справа сверху", "Слева снизу", "Справа снизу"};
    SectionLabel("КАРТОЧКА НОЧИ");
    ToggleRow("nh", "Показывать", "Задача, жизни, способности и сколько осталось до прихода врагов", &c.ntHud);
    if (c.ntHud) { SegRow("nhp", "Место", &c.ntHudPos, corner); PctRow("nhs", "Размер", &c.ntHudScale, 0.7f, 1.6f); PctRow("nha", "Плотность фона", &c.ntHudAlpha); }
    ToggleRow("ntn", "Крупные сообщения", "«Выход открыт», «Гренни в доме» и другие посреди экрана", &c.ntNote);
    ToggleRow("ntk", "Метки в доме", "Вещи рядом, выход и генератор. Сквозь стены вещи видны только с усилением «Чутьё»", &c.ntMarks);
    HouseLook();
}
void HouseLook() {                      // the plan and the light: the same in every house of our own
    Config& c = g_cfg; static const std::initializer_list<const char*> corner = {"Слева сверху", "Справа сверху", "Слева снизу", "Справа снизу"};
    SectionLabel("ПЛАН ДОМА");
    ToggleRow("nm", "Показывать", "Работает на своих картах и рисует комнаты, где вы уже были", &c.ntMini);
    if (c.ntMini) { SegRow("nmp", "Место", &c.ntMiniPos, corner); SliderRow("nms", "Размер", &c.ntMiniSize, 120.f, 400.f, "%.0f"); PctRow("nma", "Плотность фона", &c.ntMiniAlpha); ToggleRow("nmt", "Поворачивать вместе с вами", nullptr, &c.ntMiniTurn); ToggleRow("nmf", "Показывать врагов", "Красные точки Гренни и Деда", &c.ntMiniFoes); }
    SectionLabel("ЦВЕТ И ФОРМА");
    ToggleRow("nca", "Цветом акцента", nullptr, &c.ntHudAccent); if (!c.ntHudAccent) ColorRow("ncc", "Цвет", c.ntCol);
    SliderRow("ncr", "Скругление", &c.ntHudRound, 0.f, 26.f, "%.0f");
    SectionLabel("СВЕТ В СВОИХ ДОМАХ");
    PctRow("nlb", "Яркость ламп", &c.ntBright, 0.2f, 2.5f); PctRow("nla", "Общий свет", &c.ntAmbient); ColorRow("nlc", "Цвет ламп", c.ntLampCol);
    ToggleRow("nlf", "Лампы мигают", nullptr, &c.ntFlicker); ToggleRow("nll", "Фонарь", "Слабый тёплый свет вокруг вас", &c.ntLantern); if (c.ntLantern) PctRow("nlk", "Яркость фонаря", &c.ntLanternK, 0.1f, 2.f);
}

// ================================================================== the editor of houses
struct Editor { house::Plan p; int slot = 0, fl = 0, tool = 0, prop = house::PR_Crate, paint = -2; bool loaded = false, dirty = false; std::vector<std::string> back; ImVec2 at; float cs = 0; } g_ed;      // at, cs: where the picture is
enum { ET_Room, ET_Erase, ET_Wall, ET_Prop, ET_Stair, ET_Start, ET_Exit };

void EdNew(int w, int h, int f) { g_ed.p = house::Plan(); g_ed.p.Size(w, h, f); g_ed.p.name = house::kMapNames[house::MP_Own + g_ed.slot]; }
void EdLoad(int slot) {
    g_ed.slot = slot; g_ed.loaded = true; g_ed.dirty = false; g_ed.back.clear(); g_ed.fl = 0; std::string t;
    if (!ReadFileU8(house::OwnPath(slot), t) || !house::Parse(t, g_ed.p)) EdNew(8, 6, 1);
}
void EdKeep() { std::string t = house::Text(g_ed.p); if (g_ed.back.empty() || g_ed.back.back() != t) g_ed.back.push_back(std::move(t)); if (g_ed.back.size() > 60) g_ed.back.erase(g_ed.back.begin()); g_ed.dirty = true; }
void EdSize(int w, int h, int f) {
    EdKeep(); const house::Plan o = g_ed.p; house::Plan n; n.Size(w, h, f); n.name = o.name; n.look = o.look;
    auto to = [&](int i) { return i < 0 ? -1 : n.At(o.X(i), o.Z(i), o.F(i)); };
    for (int i = 0; i < (int)o.c.size(); ++i) if (const int j = to(i); j >= 0) n.c[j] = o.c[i];
    n.start = to(o.start); n.exit = to(o.exit); g_ed.p = std::move(n); g_ed.fl = std::min(g_ed.fl, f - 1);
    for (int i = 0; i < w * h; ++i) if (g_ed.p.c[i].stair >= 0 && !house::StairWhole(g_ed.p, i)) house::DropStair(g_ed.p, i);
}
bool EdSave() {
    if (!world::WriteAll(house::OwnPath(g_ed.slot), house::Text(g_ed.p))) { Toast("Не удалось записать карту на диск", TK_Error, TC_Game); return false; }
    g_ed.dirty = false; return true;
}
void EdGrid() {
    house::Plan& p = g_ed.p; ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x, pad = 12 * S, cs = std::min((w - pad * 2) / p.w, 46 * S), h = cs * p.h + pad * 2; const ImVec2 q = ImGui::GetCursorScreenPos(), o(q.x + (w - cs * p.w) * 0.5f, q.y + pad);
    g_ed.at = o; g_ed.cs = cs; Card(dl, q, ImVec2(q.x + w, q.y + h));
    ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("##edgrid", ImVec2(cs * p.w, cs * p.h)); const bool hot = ImGui::IsItemHovered(), held = ImGui::IsItemActive(), click = ImGui::IsItemActivated();
    // the picture has +z upwards, as on the plan over the game
    auto at = [&](float x, float z) { return ImVec2(o.x + x / house::kCell * cs, o.y + (p.h - z / house::kCell) * cs); };
    for (int x = 0; x <= p.w; ++x) dl->AddLine(ImVec2(o.x + x * cs, o.y), ImVec2(o.x + x * cs, o.y + p.h * cs), A(RGBA(255, 255, 255, 0.05f)));
    for (int z = 0; z <= p.h; ++z) dl->AddLine(ImVec2(o.x, o.y + z * cs), ImVec2(o.x + p.w * cs, o.y + z * cs), A(RGBA(255, 255, 255, 0.05f)));
    const ImVec2 m = ImGui::GetIO().MousePos; const float fx = (m.x - o.x) / cs, fz = p.h - (m.y - o.y) / cs; const int cx = (int)std::floor(fx), cz = (int)std::floor(fz), i = p.At(cx, cz, g_ed.fl);
    if ((hot || held) && i >= 0) {
        const float ax = fx - cx, az = fz - cz; int dir = 0; { const float d[4] = {1 - ax, 1 - az, ax, az}; for (int k = 1; k < 4; ++k) if (d[k] < d[dir]) dir = k; }
        if (g_ed.tool == ET_Room) {
            if (click) {                                     // the drag goes on with the room it began in, an empty cell begins a new one
                EdKeep(); g_ed.paint = p.c[i].room;
                if (g_ed.paint < 0) { bool used[house::kMostRooms] = {}; for (auto& c : p.c) if (c.room >= 0) used[c.room] = true; int r = 0; while (r < house::kMostRooms && used[r]) ++r; if (r < house::kMostRooms) g_ed.paint = r; else Toast("Комнат уже 26: растяните одну из них", TK_Warning, TC_Game); }
            }
            if (held && g_ed.paint >= 0 && p.c[i].room != g_ed.paint) house::SetRoom(p, i, g_ed.paint);
        } else if (g_ed.tool == ET_Erase) { if (click) EdKeep(); if (held && p.c[i].room >= 0) house::SetRoom(p, i, -1); }
        else if (click) {
            EdKeep(); const int j = p.Next(i, dir);
            if (g_ed.tool == ET_Wall) { if (p.Room(i) && p.Room(j) && p.c[i].stair < 0 && p.c[j].stair < 0) p.SetBorder(i, dir, p.Border(i, dir) == house::E_Wall ? house::E_Door : p.Border(i, dir) == house::E_Door ? house::E_Open : house::E_Wall); }
            else if (g_ed.tool == ET_Prop) { if (house::StairEnd(p, i)) Toast("Здесь начинается лестница: место должно быть свободно", TK_Warning, TC_Game); else if (p.Walk(i) && p.c[i].stair < 0) p.c[i].prop = p.c[i].prop == g_ed.prop ? house::PR_None : (uint8_t)g_ed.prop; }
            else if (g_ed.tool == ET_Stair) {
                const int g = p.At(cx, cz, 0); const int was = p.c[g].stair;
                if (p.f < 2) Toast("Лестнице нужен второй этаж: добавьте его выше", TK_Warning, TC_Game);
                else if (was >= 0) house::DropStair(p, g);
                else if (!house::PutStair(p, cx, cz, dir)) Toast("Лестница не помещается: нужны три клетки пола подряд внизу и две дальше наверху", TK_Warning, TC_Game);
            } else if (p.Walk(i) && p.c[i].stair < 0) { (g_ed.tool == ET_Start ? p.start : p.exit) = i; p.c[i].prop = house::PR_None; }
        }
        if (g_ed.tool == ET_Wall || g_ed.tool == ET_Stair) { const float C = house::kCell, x0 = (cx + (dir == 0)) * C, z0 = (cz + (dir == 1)) * C; dl->AddLine(at(x0, z0), dir % 2 == 0 ? at(x0, z0 + C) : at(x0 + C, z0), A(Accent()), 5 * S); }
        else dl->AddRectFilled(at(cx * house::kCell, (cz + 1) * house::kCell), at((cx + 1) * house::kCell, cz * house::kCell), A(Accent(0.18f)));
    }
    PlanDraw(dl, p, g_ed.fl, at, nullptr, 2.4f * S, 1.f, true);
    static const char* mark[house::PR_Count] = {"", "Я", "П", "С", "", "У"};
    for (int k = p.w * p.h * g_ed.fl; k < p.w * p.h * (g_ed.fl + 1); ++k) {
        const ImVec2 c = at(p.Mid(k).x, p.Mid(k).z);
        if (k == p.start || k == p.exit) { dl->AddCircleFilled(c, cs * 0.30f, A(k == p.start ? RGBA(90, 160, 255) : RGBA(90, 220, 130)), 24); DrawIcon(dl, k == p.start ? IC_USER : IC_EXIT, c, cs * 0.17f, A(IM_COL32_WHITE)); }
        else if (p.c[k].prop == house::PR_Pillar) dl->AddRectFilled(ImVec2(c.x - cs * 0.11f, c.y - cs * 0.11f), ImVec2(c.x + cs * 0.11f, c.y + cs * 0.11f), A(C_TEXT));
        else if (p.c[k].prop) { const ImVec2 t = TextSize(F_Semi, mark[p.c[k].prop]); if (t.y < cs) Text(dl, F_Semi, ImVec2(c.x - t.x * 0.5f, c.y - t.y * 0.5f), p.c[k].prop == house::PR_Hide ? Accent() : C_TEXT, mark[p.c[k].prop]); }
    }
    ImGui::SetCursorScreenPos(ImVec2(q.x, q.y + h)); ImGui::Dummy(ImVec2(w, RowGap()));
}
void NightEditor() {
    Config& c = g_cfg; if (!g_ed.loaded) EdLoad(0);
    int slot = g_ed.slot;
    if (SegRow("eds", "Моя карта", &slot, {"1", "2", "3", "4", "5"})) { if (g_ed.dirty) EdSave(); EdLoad(slot); }
    house::Plan& p = g_ed.p;
    if (p.f > 1) SegRow("edfl", "Рисуем", &g_ed.fl, {"Первый этаж", "Второй этаж"});
    SegRow("edt", "Инструмент", &g_ed.tool, {"Комната", "Стереть", "Стены и двери", "Мебель", "Лестница", "Вход", "Выход"});
    if (g_ed.tool == ET_Prop) { int k = g_ed.prop - 1; if (SegRow("edp", nullptr, &k, {"Ящик", "Стеллаж", "Стол", "Столб", "Шкаф"})) g_ed.prop = k + 1; }
    EdGrid();
    static const char* help[] = {"Нажмите на пустую клетку и ведите: получится новая комната. Начните с готовой комнаты, чтобы её растянуть.", "Ведите по клеткам, чтобы убрать их.", "Нажмите на край между двумя клетками: стена, дверь, проём, снова стена.",
        "Нажмите на клетку. Второе нажатие убирает. В шкафу можно спрятаться.", "Нажмите на нижнюю клетку у того края, куда лестница должна подниматься. Она займёт две клетки. Второе нажатие убирает.", "Где вы появляетесь.", "Куда нужно уйти. Ставьте подальше от входа."};
    Note(help[std::clamp(g_ed.tool, 0, 6)]);
    std::string why; const bool good = house::Check(p, why); Note(good ? "Карта готова: по ней можно играть, и враги смогут по ней ходить." : why.c_str(), !good);
    const int b = ButtonLine("edb", {"Отменить", "Случайная", "Очистить"});
    if (b == 0) { if (g_ed.back.empty()) Toast("Отменять нечего", TK_Info, TC_Game); else { house::Plan o; if (house::Parse(g_ed.back.back(), o)) p = std::move(o); g_ed.back.pop_back(); g_ed.fl = std::min(g_ed.fl, p.f - 1); g_ed.dirty = true; } }
    if (b == 1) { EdKeep(); const std::string n = p.name; p = house::Generate((uint32_t)(g_time * 1000) * 2654435761u + (uint32_t)g_ed.back.size(), c.ntSize, -1); p.name = n; g_ed.fl = 0; }
    if (b == 2 && ConfirmClick("edclr")) { EdKeep(); const std::string n = p.name; EdNew(p.w, p.h, p.f); p.name = n; } else if (b == 2) Toast("Нажмите «Очистить» ещё раз", TK_Warning, TC_Game);
    const int s = ButtonLine("edv", {"Сохранить", "Сохранить и выбрать для игры"}, 1);
    if (s >= 0 && EdSave()) {
        if (s == 0) Toast(good ? "Карта сохранена" : "Карта сохранена, но играть по ней пока нельзя", good ? TK_Success : TK_Warning, TC_Game);
        else if (!good) Toast(why, TK_Warning, TC_Game);
        else { c.ntMap = house::MP_Own + g_ed.slot; ConfigMarkDirty(); Toast(std::string("Выбрана: ") + p.name, TK_Success, TC_Game); }
    }
    SectionLabel("НАЗВАНИЕ И РАЗМЕР");
    if (TextRow("edn", "Название", &p.name, "Как назвать карту")) g_ed.dirty = true;
    if (p.name.size() > 60) { size_t n = 60; while (n && ((unsigned char)p.name[n] & 0xC0) == 0x80) --n; p.name.resize(n); }      // not in the middle of a letter
    int w = p.w, h = p.h, f = p.f - 1; bool sized = IntSliderRow("edw", "Ширина", &w, 4, house::kMostW);      // every row is drawn, whichever changes
    sized |= IntSliderRow("edh", "Глубина", &h, 4, house::kMostH); sized |= SegRow("edf", "Этажи", &f, {"Один", "Два"}); if (sized) EdSize(w, h, f + 1);
    if (ChoiceRow("edl", "Оформление", &p.look, house::kLookNames, house::LK_Count)) g_ed.dirty = true;
    Note("Карты лежат в ZenClient\\configs\\world, файлы house_1.txt … house_5.txt: ими можно делиться. Для режимов с Дедом карта выбирается во вкладке «Режимы».");
}
