// ZenClient - the tab with the ordinary game in another house, and what is drawn over the game while it is played.
// Included from ui.cpp inside its anonymous namespace, after ui_nights.inl. The rules are homes.hpp.

void HomesRead() {
    std::lock_guard<std::mutex> lk(homes::g_home.m); auto& s = homes::g_home;
    g_hm.on = s.on; g_hm.building = s.building; g_hm.lair = s.lair; g_hm.hidden = s.hidden; g_hm.marks = s.marks; g_hm.found = s.found; g_hm.total = s.total; g_hm.hint = s.hint; g_hm.hold = s.hold;
    for (int i = 0; i < 2; ++i) { g_hm.foe[i] = s.foe[i]; g_hm.foeOn[i] = s.foeOn[i]; }
}
void DrawHomes(ImDrawList* dl, ImVec2 disp, bool show) {
    static float build = 0, hint = 0, hide = 0; static std::string last;
    const Config& c = g_cfg; const float sa = g_alpha, cx = disp.x * 0.5f;
    if (!g_hm.hint.empty()) last = g_hm.hint;
    build = Approach(build, g_hm.building && show ? 1.f : 0.f, 12.f); hint = Approach(hint, !g_hm.hint.empty() && show && !g_open ? 1.f : 0.f, 12.f); hide = Approach(hide, g_hm.on && g_hm.hidden && show ? 1.f : 0.f, 12.f);
    if (g_hm.on && !g_hm.lair && show && !g_open && c.hmTags && g_nv.cam.ok) {
        g_alpha = 1; ImVec2 q; char b[96];
        for (auto& m : g_hm.marks) {
            const float d = world::Dist(m.p, g_nt.v.me); if (c.hmTags == 1 && (d > 14 || !MarkFound(m))) continue;
            if (d > 2.5f && WPoint(m.p, q)) { snprintf(b, sizeof b, "%s · %.0f м", homes::kMarkNames[m.kind], d); WTag(dl, q, b, m.kind == homes::MK_Hatch ? RGBA(190, 130, 255) : NtCol(), 1.f, true); }
        }
    }
    if (hint > 0.01f) {
        g_alpha = hint; const std::string t = "Держите " + NightKey(BA_NightLeave, 'E') + ", " + last; const float w = TextSize(F_Semi, t.c_str()).x + 36 * S, y = disp.y * 0.66f; const ImVec2 a(cx - w * 0.5f, y), b(cx + w * 0.5f, y + 40 * S);
        dl->AddRectFilled(a, b, A(RGBA(10, 11, 15, 0.8f)), 12 * S); if (g_hm.hold > 0.02f) dl->AddRectFilled(a, ImVec2(a.x + w * g_hm.hold, b.y), A(WithAlpha(NtCol(), 0.45f)), 12 * S); Mid(dl, F_Semi, cx, y + (40 * S - F_Semi->FontSize) * 0.5f, C_TEXT, t);
    }
    if (hide > 0.01f) { g_alpha = hide; const char* t = "Вас не видно"; const float w = TextSize(F_Semi, t).x + 32 * S, y = disp.y * 0.72f; dl->AddRectFilled(ImVec2(cx - w * 0.5f, y), ImVec2(cx + w * 0.5f, y + 34 * S), A(RGBA(10, 11, 15, 0.7f)), 17 * S); Mid(dl, F_Semi, cx, y + (34 * S - F_Semi->FontSize) * 0.5f, RGBA(126, 214, 150), t); }
    if (build > 0.01f) { g_alpha = build; dl->AddRectFilled(ImVec2(0, 0), disp, A(RGBA(4, 5, 7, 0.94f))); Mid(dl, F_Huge, cx, disp.y * 0.44f, C_TEXT, "Дом строится"); Mid(dl, F_Body, cx, disp.y * 0.44f + 60 * S, C_DIM, "Переставляем дверь, машину и вещи"); }
    g_alpha = sa;
}

// ================================================================== the tab
int g_hmPage = 0;
homes::Options HomeOptions() { const Config& c = g_cfg; homes::Options o; o.map = c.hmMap; o.size = c.hmSize; o.look = c.hmLook; o.want = {c.hmDoor, c.hmCar, c.hmLair, true}; if (!c.hmDoor && !c.hmCar && !c.hmLair) o.want.door = true; return o; }

// The house that will be built: the same plan the game gets.
struct HomePreview { std::string key, why; homes::Home h; bool ok = false; float t = 0; } g_hmPre;
void HomePicture() {
    const Config& c = g_cfg; ImDrawList* dl = ImGui::GetWindowDrawList(); HomePreview& v = g_hmPre;
    char key[96]; snprintf(key, sizeof key, "%d %d %d %d %d%d%d", c.hmMap, c.hmSize, c.hmLook, c.hmSeed, c.hmDoor, c.hmCar, c.hmLair);
    const bool ownMap = c.hmMap >= house::MP_Own || (c.hmMap == house::MP_Any);      // a file that the editor can change
    if (v.key != key || (ownMap && g_time - v.t > 1.f)) { v.key = key; v.t = g_time; v.ok = homes::Compose(HomeOptions(), (uint32_t)c.hmSeed, v.h, v.why); }
    const float w = ImGui::GetContentRegionAvail().x, h = 236 * S, pad = 14 * S, foot = 34 * S; const ImVec2 p = ImGui::GetCursorScreenPos(), e(p.x + w, p.y + h);
    Card(dl, p, e, 0, true, 14.f); dl->AddRectFilled(ImVec2(p.x + 1, p.y + 1), ImVec2(e.x - 1, e.y - foot), A(RGBA(13, 15, 20)), 14 * S, ImDrawFlags_RoundCornersTop);
    if (!v.ok) { TextWrapped(dl, F_Body, ImVec2(p.x + 20 * S, p.y + 84 * S), RGBA(255, 190, 90), (v.why + ". Выберите другой дом или измените выходы в «Правилах».").c_str(), w - 40 * S); ImGui::Dummy(ImVec2(w, h + RowGap())); return; }
    const house::Plan& m = v.h.plan; const int fl = m.f; const float gap = 26 * S, bw = (w - pad * 2 - gap * (fl - 1)) / fl, top = fl > 1 ? 14 * S : 0.f, bh = h - foot - pad * 2 - top, cs = std::min(bw / m.w, bh / m.h);
    for (int f = 0; f < fl; ++f) {
        const ImVec2 o(p.x + pad + f * (bw + gap) + (bw - cs * m.w) * 0.5f, p.y + pad + top + (bh - cs * m.h) * 0.5f);
        auto at = [&](float x, float z) { return ImVec2(o.x + x / house::kCell * cs, o.y + (m.h - z / house::kCell) * cs); };
        PlanDraw(dl, m, f, at, nullptr, std::max(1.4f * S, cs * 0.07f), 1.f, true);
        if (f) { Text(dl, F_Small, ImVec2(p.x + pad + bw + gap, p.y + 8 * S), C_FAINT, "2 этаж"); continue; }
        if (fl > 1) Text(dl, F_Small, ImVec2(p.x + 10 * S, p.y + 8 * S), C_FAINT, "1 этаж");
        const float r = std::clamp(cs * 0.42f, 7 * S, 13 * S);
        auto dot = [&](P3 q, Icon ic, ImU32 col) { const ImVec2 s = at(q.x, q.z); dl->AddCircleFilled(s, r, A(col), 24); DrawIcon(dl, ic, s, r * 0.55f, A(IM_COL32_WHITE)); };
        if (m.F(m.start) == 0) dot(m.Mid(m.start), IC_USER, RGBA(70, 140, 240));
        if (v.h.door.cell >= 0) dot(m.Mid(v.h.door.cell), IC_EXIT, RGBA(50, 170, 95));
        if (m.gate >= 0) { P3 q = m.Mid(m.gate - 1); q.z += house::kCell / 2; dot(q, IC_CART, RGBA(205, 140, 40)); }
        if (v.h.hatch.cell >= 0) dot(m.Mid(v.h.hatch.cell), IC_GHOST, RGBA(140, 85, 215));
    }
    int cells = 0; for (auto& q : m.c) cells += q.room >= 0; char t[160];
    snprintf(t, sizeof t, "%s · %s · комнаты: %d м²", c.hmFresh ? "Пример: каждый раз новый" : m.name.empty() ? "Дом" : m.name.c_str(), house::kLookNames[std::clamp(m.look, 0, (int)house::LK_Count - 1)], cells * 9);
    TextFit(dl, F_Small, ImVec2(p.x + pad, e.y - foot + (foot - F_Small->FontSize) * 0.5f), C_DIM, t, w - pad * 2); ImGui::Dummy(ImVec2(w, h + RowGap()));
}
void HomesHouse() {
    Config& c = g_cfg; int m = c.hmMap - 1;
    if (ChoiceRow("hmm", "Дом", &m, house::kMapNames + 1, house::MP_Count - 1)) { c.hmMap = m + 1; ConfigMarkDirty(); }
    Note(c.hmMap == house::MP_Random ? "Комнаты, двери и лестницы складываются сами: у каждого номера свой дом." : c.hmMap == house::MP_Maze ? "Стены без комнат: мало дверей, много тупиков. У каждого номера свой лабиринт." : house::kMapNotes[std::min(c.hmMap, (int)house::MP_Own)]);
    if (c.hmMap == house::MP_Random || c.hmMap == house::MP_Any || c.hmMap == house::MP_Maze) {
        static const char* n[] = {"Крошечный", "Небольшой", "Средний", "Большой", "Огромный"}; ChoiceRow("hms", "Размер дома", &c.hmSize, n, 5);
    }
    static const char* looks[house::LK_Count + 1] = {"Как у карты"}; for (int i = 0; i < house::LK_Count; ++i) looks[i + 1] = house::kLookNames[i];
    ChoiceRow("hml", "Стены и пол", &c.hmLook, looks, house::LK_Count + 1);
    ToggleRow("hmr", "Каждый раз новый дом", "Перед каждым запуском дом и места выходов меняются сами", &c.hmFresh);
    if (!c.hmFresh) {
        const float w = ImGui::GetContentRegionAvail().x; char t[96]; snprintf(t, sizeof t, "Другой дом  ·  сейчас номер %d", c.hmSeed);
        if (Button("hmnext", t, ImVec2(w, 38 * S), false, F_Body)) { c.hmSeed = 1 + (int)(((uint32_t)c.hmSeed * 2654435761u ^ (uint32_t)(g_time * 1000)) % 999999u); ConfigMarkDirty(); }
        ImGui::Dummy(ImVec2(w, 2 * S)); Note("У готовых и своих карт меняются только места двери, гаража и люка. Дом с тем же номером всегда одинаковый.");
    }
}
void HomesRules() {
    Config& c = g_cfg; static const char* days[] = {"Как в игре", "Один", "Два", "Три", "Четыре", "Без конца"};
    SectionLabel("СЛОЖНОСТЬ"); ChoiceRow("hmd", "Сложность", &c.hmDiff, kPvpLevels, 6); ChoiceRow("hmy", "Сколько дней", &c.hmDays, days, 6);
    SectionLabel("КТО В ДОМЕ"); ToggleRow("hmg", "Гренни", nullptr, &c.hmGranny); SegRow("hmp", "Дед", &c.hmGrandpa, {"Нет", "С тростью", "С дробовиком"});
    SectionLabel("ВЫХОДЫ");
    ToggleRow("hmxd", "Главная дверь", "Те же замки, что и в игре на этой сложности", &c.hmDoor); ToggleRow("hmxc", "Машина в гараже", "Соберите её, заведите и выезжайте через ворота", &c.hmCar);
    ToggleRow("hmxl", "Люк к паучихе", "Ключ от люка лежит в доме. Внизу её настоящее логово со своим выходом. Вернуться можно по лестнице там, где вы упали", &c.hmLair);
    if (!c.hmDoor && !c.hmCar && !c.hmLair) Note("Хотя бы один выход нужен: останется главная дверь.", true);
}
void HomesItems() {
    Config& c = g_cfg; static const char* spread[] = {"Как попало", "По разным комнатам", "Подальше от входа"};
    ChoiceRow("hmsp", "Нужные вещи лежат", &c.hmSpread, spread, 3);
    if (c.hmLair) IntSliderRow("hmdp", "Из них у паучихи", &c.hmDeep, 0, 3);
    IntSliderRow("hmex", "Лишние вещи", &c.hmExtra, 0, 8); Note("Лишние вещи ничего не открывают, зато их легко спутать с нужными. Каждый запуск вещи раскладываются заново.");
    SectionLabel("ОРУЖИЕ"); ToggleRow("hmbw", "Арбалет и дротики", nullptr, &c.hmBow); ToggleRow("hmpp", "Перцовый баллончик", nullptr, &c.hmSpray);
}
void HomesLook() {
    Config& c = g_cfg; SectionLabel("ВЫХОДЫ");
    SegRow("hmmk", "На плане дома", &c.hmMarks, {"Нет", "Найденные", "Все"}); SegRow("hmtg", "Подписи в доме", &c.hmTags, {"Нет", "Рядом", "Всегда"}); ToggleRow("hmct", "Счётчик вещей", "Сколько нужных вещей найдено, в углу плана", &c.hmCount);
    HouseLook();
    SectionLabel("ЦВЕТ И ФОРМА"); ToggleRow("nca", "Цветом акцента", nullptr, &c.ntHudAccent); if (!c.ntHudAccent) ColorRow("ncc", "Цвет", c.ntCol); SliderRow("ncr", "Скругление", &c.ntHudRound, 0.f, 26.f, "%.0f");
}
void TabHomes() {
    Config& c = g_cfg; bool on, inGame, inMenu; int playing;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); on = g_snap.pvp.on; playing = g_snap.pvp.mode; inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; }
    HomePicture();
    const bool mine = on && playing == GM_House; const float w = ImGui::GetContentRegionAvail().x, bw = on ? (w - 8 * S) * 0.5f : w; const ImVec2 p = ImGui::GetCursorScreenPos();
    if (Button("hmgo", mine ? "Начать заново" : "Играть в этом доме", ImVec2(bw, 46 * S), true, F_Semi)) {
        if (!g_hmPre.ok) Toast(g_hmPre.why, TK_Warning, TC_Game);
        else if (inGame || inMenu) { ActionPvp(true, GM_House); UiSetMenuOpen(false); }
        else Toast("Подождите, пока игра загрузится", TK_Warning, TC_Game);
    }
    if (on) { ImGui::SetCursorScreenPos(ImVec2(p.x + bw + 8 * S, p.y)); if (Button("hmquit", mine ? "Выйти в меню" : "Выйти из режима", ImVec2(bw, 46 * S), false, F_Semi)) { ActionPvp(false); UiSetMenuOpen(false); } }
    ImGui::SetCursorScreenPos(p); ImGui::Dummy(ImVec2(w, 46 * S + RowGap()));
    if (mine) Note("Изменения подействуют, когда вы начнёте заново."); else if (inGame) Note("Сейчас идёт другой забег: он закончится, когда начнётся этот.");
    if (c.god || c.invisible || c.freezeEnemies) Note("Включён God Mode, невидимость или заморозка врагов: играть будет намного легче.", true);
    SegRow("hmpg", nullptr, &g_hmPage, {"Дом", "Правила", "Вещи", "Вид"});
    switch (g_hmPage) { case 1: HomesRules(); break; case 2: HomesItems(); break; case 3: HomesLook(); break; default: HomesHouse(); }
}
