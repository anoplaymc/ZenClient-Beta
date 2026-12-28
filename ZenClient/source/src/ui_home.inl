// ZenClient - the first tab: the long modes with everything that belongs to them, the most used switches and the way to the other tabs.
// Included from ui.cpp inside its anonymous namespace.

struct HomeSwitch { const char* id; const char* name; bool Config::*flag; bool Config::*other; };      // other: cannot be on together
const HomeSwitch kHome[] = {
    {"god", "God Mode", &Config::god, nullptr}, {"inv", "Невидимость", &Config::invisible, nullptr}, {"frz", "Заморозка врагов", &Config::freezeEnemies, nullptr},
    {"fly", "Полёт", &Config::fly, &Config::noclip}, {"nc", "Noclip", &Config::noclip, &Config::fly}, {"spd", "Ускорение", &Config::speed, nullptr},
    {"fb", "Full Bright", &Config::fullBright, nullptr}, {"hb", "Хитбоксы", &Config::hitboxes, nullptr}, {"tsc", "Скорость времени", &Config::timeOn, nullptr},
};
enum HomePage { HP_Quick, HP_Run, HP_Perks, HP_Maps, HP_Look };      // g_ntPage

// A cell of a grid that is switched on and off.
bool HomeChip(const char* id, const char* name, bool on, ImVec2 a, ImVec2 cell) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 e(a.x + cell.x, a.y + cell.y);
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(id);
    const bool hit = ImGui::InvisibleButton("##home", cell);
    float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), on ? 1.f : 0.f, 14.f);
    ImGui::PopID();
    dl->AddRectFilled(a, e, A(LerpCol(CardCol(hv), AccentMix(0.f), k * 0.22f)), CardR(-1));
    dl->AddRect(a, e, A(LerpCol(LerpCol(Edge(), Accent(0.4f), hv), Accent(0.85f), k)), CardR(-1));
    dl->AddCircleFilled(ImVec2(a.x + 16 * S, a.y + cell.y * 0.5f), 4 * S, A(LerpCol(WithAlpha(C_DIM, 0.5f), Accent(), k)), 14);
    TextFit(dl, F_Semi, ImVec2(a.x + 28 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), LerpCol(C_DIM, C_TEXT, 0.5f + 0.5f * k), name, cell.x - 36 * S);
    return hit;
}

void HomeStatus() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, pad = 16 * S, h = 54 * S;
    bool inGame, inMenu; int day, dayMax; float coins; PvpSnap pvp;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; day = g_snap.day; dayMax = g_snap.dayMax; coins = g_snap.coins; pvp = g_snap.pvp; }
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    Card(dl, p, b, 0.f, inGame, 11.f);
    std::string big = inGame ? "Идёт забег" : inMenu ? "Главное меню" : "Игра загружается", sub;
    if (inGame && pvp.on) sub = std::string("Режим: ") + kGameModes[std::clamp(pvp.mode, 0, GM_Count - 1)].name;
    else if (inGame && day > 0) sub = "День " + std::to_string(day) + (dayMax > 0 ? " из " + std::to_string(dayMax) : "");
    else sub = std::string("Меню открывает ") + MenuKeyName();
    int souls; { std::lock_guard<std::mutex> lk(nights::g_nights.m); souls = nights::g_nights.v.meta.souls; }
    float x = b.x - pad;
    auto sum = [&](Icon ic, const std::string& n, const std::string& what) {
        const float tw = std::max(TextSize(F_Semi, n.c_str()).x + 22 * S, TextSize(F_Small, what.c_str()).x);
        Text(dl, F_Semi, ImVec2(x - TextSize(F_Semi, n.c_str()).x, p.y + 9 * S), C_TEXT, n.c_str());
        DrawIcon(dl, ic, ImVec2(x - TextSize(F_Semi, n.c_str()).x - 14 * S, p.y + 9 * S + F_Semi->FontSize * 0.5f), 7 * S, A(Accent()));
        Text(dl, F_Small, ImVec2(x - TextSize(F_Small, what.c_str()).x, p.y + 31 * S), C_DIM, what.c_str());
        x -= tw + 22 * S;
    };
    sum(IC_COIN, std::to_string((long long)coins), "монеты");
    sum(IC_STAR, std::to_string(souls), "души");
    TextFit(dl, F_Semi, ImVec2(p.x + pad, p.y + 9 * S), C_TEXT, big, x - p.x - pad);
    TextFit(dl, F_Small, ImVec2(p.x + pad, p.y + 31 * S), C_DIM, sub, x - p.x - pad);
    ImGui::Dummy(ImVec2(w, h + RowGap()));
}

// The three long modes, side by side; the chosen one is started by the buttons below.
void HomeModes() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S, art = c.homeArt ? 88 * S : 0.f, h = art + 60 * S, cw = (w - gap * 2) / 3;
    bool on, inGame, inMenu; int playing; nights::Run saved[nights::K_Count]; int best[nights::K_Count];
    { std::lock_guard<std::mutex> lk(g_snap.mtx); on = g_snap.pvp.on; playing = g_snap.pvp.mode; inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; }
    NightsRead();
    for (int i = 0; i < nights::K_Count; ++i) { saved[i] = g_nt.v.saved[i]; best[i] = g_nt.v.meta.best[i]; }
    SectionLabel("ДОЛГИЕ РЕЖИМЫ");
    ImVec2 g = ImGui::GetCursorScreenPos();
    for (int i = 0; i < nights::K_Count; ++i) {
        const ImVec2 a(g.x + i * (cw + gap), g.y), b(a.x + cw, a.y + h);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(200 + i);
        if (ImGui::InvisibleButton("##mode", ImVec2(cw, h)) && c.ntMode != i) { c.ntMode = i; ConfigMarkDirty(); }
        const float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), c.ntMode == i ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        dl->AddRectFilled(a, b, A(LerpCol(CardCol(hv), AccentMix(0.f), k * 0.14f)), CardR(2));
        dl->PushClipRect(a, b, true);
        if (art > 0) {
            const float sa = g_alpha; g_alpha *= 0.55f + 0.45f * std::max(k, hv);
            ModeArt(dl, a, ImVec2(b.x, a.y + art), GM_Curse + i);
            g_alpha = sa;
        }
        TextFit(dl, F_Semi, ImVec2(a.x + 14 * S, a.y + art + 10 * S), LerpCol(C_DIM, C_TEXT, 0.6f + 0.4f * k), kGameModes[GM_Curse + i].name, cw - 28 * S);
        const std::string t = on && playing == GM_Curse + i ? "сейчас идёт" : saved[i].Live() ? "забег: ночь " + std::to_string(saved[i].night) : best[i] ? "рекорд: " + std::to_string(best[i]) : "ещё не пройден";
        TextFit(dl, F_Small, ImVec2(a.x + 14 * S, a.y + art + 33 * S), saved[i].Live() || (on && playing == GM_Curse + i) ? Accent() : C_DIM, t, cw - 28 * S);
        dl->PopClipRect();
        dl->AddRect(a, b, A(LerpCol(LerpCol(Edge(), Accent(0.4f), hv), Accent(0.9f), k)), CardR(2), 0, (1 + 0.6f * k) * S);
    }
    ImGui::SetCursorScreenPos(g); ImGui::Dummy(ImVec2(w, h + 2 * S));

    const int kind = std::clamp(c.ntMode, 0, nights::K_Count - 1), m = GM_Curse + kind;
    float textH = 0.f;                    // the tallest one: the buttons stay in place
    for (int i = GM_Curse; i < GM_Count; ++i) textH = std::max(textH, WrappedHeight(F_Small, kGameModes[i].desc, w - 8 * S));
    ImVec2 p = ImGui::GetCursorScreenPos();
    TextWrapped(dl, F_Small, ImVec2(p.x + 4 * S, p.y), C_DIM, kGameModes[m].desc, w - 8 * S);
    ImGui::Dummy(ImVec2(w, textH + 4 * S));

    // ---- to play
    const bool kept = saved[kind].Live();
    const int n = 1 + kept + on; const float bw = (w - gap * (n - 1)) / n;
    p = ImGui::GetCursorScreenPos(); float x = p.x;
    auto start = [&](bool drop) {
        if (!inGame && !inMenu) { Toast("Подождите, пока игра загрузится", TK_Warning, TC_Game); return; }
        if (drop) ActionNights(nights::NT_Drop, kind);
        ActionPvp(true, m); UiSetMenuOpen(false);
    };
    auto place = [&] { ImGui::SetCursorScreenPos(ImVec2(x, p.y)); x += bw + gap; };
    place(); if (Button("ntgo", kept ? "Продолжить забег" : "Играть", ImVec2(bw, 46 * S), true, F_Semi)) start(false);
    if (kept) { place(); if (Button("ntdrop", Confirming("ntdrop") ? "Удалить прежний?" : "Новый забег", ImVec2(bw, 46 * S), false, F_Semi) && ConfirmClick("ntdrop")) start(true); }
    if (on) { place(); if (Button("ntquit", "Выйти из режима", ImVec2(bw, 46 * S), false, F_Semi)) { ActionPvp(false); UiSetMenuOpen(false); } }
    ImGui::SetCursorScreenPos(p); ImGui::Dummy(ImVec2(w, 46 * S + RowGap()));

    if (c.god || c.invisible || c.freezeEnemies || c.fly || c.noclip || c.speed || c.timeOn) Note("Сейчас души и рекорды не начисляются: включён God Mode, невидимость, заморозка, полёт, noclip, ускорение или своя скорость времени.", true);
    else if (kept && saved[kind].cheated) Note("В этом забеге включались функции клиента, поэтому душ за него не будет. Начните новый, чтобы их получать.", true);
    if (inGame && !on) Note("Сейчас идёт обычный забег: он закончится, когда начнётся режим.");
}

void HomeQuick() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    const int cols = 3; const ImVec2 cell((w - gap * (cols - 1)) / cols, 44 * S);
    auto at = [&](ImVec2 g, int n) { return ImVec2(g.x + (n % cols) * (cell.x + gap), g.y + (n / cols) * (cell.y + gap)); };
    auto end = [&](ImVec2 g, int n) { ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (cell.y + gap))); ImGui::Dummy(ImVec2(w, 0)); };

    auto switches = [&] {
        int n = 0, on = 0; for (int i = 0; i < (int)std::size(kHome); ++i) { n += !(c.homeHide >> i & 1); on += c.*kHome[i].flag; }
        if (!c.homeQuick || (!n && !on)) return;
        SectionLabel("БЫСТРЫЕ ФУНКЦИИ");
        const ImVec2 g = ImGui::GetCursorScreenPos(); n = 0;
        for (int i = 0; i < (int)std::size(kHome); ++i) {
            const HomeSwitch& h = kHome[i]; bool& v = c.*h.flag;
            if (c.homeHide >> i & 1) continue;
            if (HomeChip(h.id, h.name, v, at(g, n++), cell)) { v = !v; if (v && h.other) c.*h.other = false; ConfigMarkDirty(); }
        }
        end(g, n);
        if (on) {
            std::string t = "Выключить всё  ·  " + std::to_string(on);
            if (Button("homeoff", t.c_str(), ImVec2(200 * S, 36 * S), false, F_Body)) { for (auto& h : kHome) c.*h.flag = false; ConfigMarkDirty(); }
            ImGui::Dummy(ImVec2(w, 2 * S));
        }
    };
    auto tabs = [&] {
        if (!c.homeTabs) return;
        SectionLabel("РАЗДЕЛЫ");
        const ImVec2 g = ImGui::GetCursorScreenPos(); int n = 0;
        for (int i : TabList()) {
            if (i == kTabHome) continue;
            const ImVec2 a = at(g, n++), e(a.x + cell.x, a.y + cell.y);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(100 + i);
            if (ImGui::InvisibleButton("##go", cell)) { c.tab = i; ConfigMarkDirty(); }
            float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
            ImGui::PopID();
            dl->AddRectFilled(a, e, A(CardCol(hv)), CardR(-1));
            dl->AddRect(a, e, A(LerpCol(Edge(), Accent(0.45f), hv)), CardR(-1));
            DrawIcon(dl, kTabs[i].icon, ImVec2(a.x + 20 * S, a.y + cell.y * 0.5f), 8 * S, A(LerpCol(C_DIM, Accent(), hv)));
            TextFit(dl, F_Semi, ImVec2(a.x + 38 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), C_TEXT, kTabs[i].name, cell.x - 46 * S);
        }
        end(g, n);
    };
    if (c.homeFirst) { tabs(); switches(); } else { switches(); tabs(); }

    if (c.homeInfo) {
        SectionLabel("СЕЙЧАС ВЫБРАНО");
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 4 * 34 * S + 12 * S;
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(CardCol()), CardR(1));
        dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Edge()), CardR(1));
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 8 * S));
        InfoRow("Автоматика", !c.autoOn ? "выключена" : c.autoRules.empty() ? "нет правил" : ("правил: " + std::to_string(world::RulesParse(c.autoRules).size())).c_str());
        InfoRow("Тема", c.theme.empty() ? "своя" : c.theme.c_str());
        InfoRow("Конфиг", c.profile.empty() ? "без имени" : c.profile.c_str());
        InfoRow("Версия", "ZenClient " ZEN_VERSION);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
        ImGui::Dummy(ImVec2(w, RowGap()));
    }
    Note("Новое в 3.1.4: долгие режимы переехали на главную, а души в «Проклятом доме» появляются без остановки и в случайных местах. Дуэли и другие режимы с Дедом остались во вкладке «Режимы».");
}

void HomeLook() {
    Config& c = g_cfg;
    SectionLabel("ГЛАВНАЯ");
    ToggleRow("hma", "Картинки режимов", "Без них карточки режимов ниже и всё умещается на одном экране", &c.homeArt);
    ToggleRow("hmq", "Быстрые функции", nullptr, &c.homeQuick);
    ToggleRow("hmt", "Разделы", "Кнопки всех вкладок", &c.homeTabs);
    ToggleRow("hmi", "Что сейчас выбрано", "Автоматика, тема, конфиг и версия", &c.homeInfo);
    if (c.homeQuick && c.homeTabs) { int v = c.homeFirst; if (SegRow("hmf", "Что выше", &v, {"Быстрые функции", "Разделы"})) c.homeFirst = v; }
    if (c.homeQuick) {
        SectionLabel("КАКИЕ ФУНКЦИИ ПОКАЗЫВАТЬ");
        const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S; const ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * 2) / 3, 44 * S);
        for (int i = 0; i < (int)std::size(kHome); ++i) if (HomeChip((std::string("sh_") + kHome[i].id).c_str(), kHome[i].name, !(c.homeHide >> i & 1), ImVec2(g.x + (i % 3) * (cell.x + gap), g.y + (i / 3) * (cell.y + gap)), cell)) { c.homeHide ^= 1 << i; ConfigMarkDirty(); }
        ImGui::SetCursorScreenPos(g); ImGui::Dummy(ImVec2(w, ((int)std::size(kHome) + 2) / 3 * (cell.y + gap)));
    }
    NightLook();
}

void TabHome() {
    HomeStatus();
    HomeModes();
    SegRow("ntpg", nullptr, &g_ntPage, {"Быстрое", "Забег", "Прокачка", "Редактор карт", "Вид"});
    switch (g_ntPage) {
    case HP_Run: NightPlay(std::clamp(g_cfg.ntMode, 0, nights::K_Count - 1)); break;
    case HP_Perks: NightPerks(); break;
    case HP_Maps: NightEditor(); break;
    case HP_Look: HomeLook(); break;
    default: HomeQuick();
    }
}
