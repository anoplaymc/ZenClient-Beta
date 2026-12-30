// ZenClient - what Discord shows about the game, and its settings in the tab "Клиент".
// Included from ui.cpp inside its anonymous namespace after ui_net.inl.

discord::Look g_dcLook;
float g_dcAt = -100.f;
bool g_dcRun = false;
const long long g_dcBorn = (long long)time(nullptr);
long long g_dcFrom = 0;                      // the run began

discord::Look DiscordLook() {
    const Config& c = g_cfg;
    discord::Look l;
    l.on = c.discordOn;
    bool game, menu, pause; int day, days, mode;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); game = g_snap.inGame; menu = g_snap.inMainMenu; pause = g_snap.inPause; day = g_snap.day; days = g_snap.dayMax; mode = g_snap.pvp.on ? g_snap.pvp.mode : -1; }
    if (game && !g_dcRun) g_dcFrom = (long long)time(nullptr);
    g_dcRun = game;
    if (c.discordWhat) {
        if (game && mode >= 0) l.details = std::string("Режим «") + kGameModes[std::clamp(mode, 0, (int)GM_Count - 1)].name + "»";
        else if (game) {
            l.details = pause ? "На паузе" : "В доме Гренни";
            if (c.discordDay && day > 0) l.details += " · день " + std::to_string(day) + (days > 0 ? " из " + std::to_string(days) : "");
        } else l.details = menu ? "В главном меню" : "Загрузка";
    }
    l.state = c.discordText;
    if (c.discordParty && g_nt.room) {
        const int n = std::max(1, (int)g_nt.members.size());
        l.state += (l.state.empty() ? "В пати: " : " · в пати: ") + std::to_string(n) + " из " + std::to_string(std::max(g_nt.size, n));
    }
    l.since = c.discordTime == 0 ? 0 : c.discordTime == 2 && game ? g_dcFrom : g_dcBorn;
    if (c.discordButton) { l.label = "Скачать с GitHub"; l.url = "https://github.com/" ZEN_REPO "/"; }
    return l;
}
void DiscordSync() {
    if (g_time - g_dcAt < 0.5f && g_time >= g_dcAt) return;
    g_dcAt = g_time;
    g_dcLook = DiscordLook();
    discord::Set(g_dcLook);
}
void DiscordRows() {
    Config& c = g_cfg;
    SectionLabel("DISCORD");
    ToggleRow("dcon", "Активность в Discord", "Друзья в Discord видят, что вы играете в ZenClient", &c.discordOn);
    if (!c.discordOn) return;
    const discord::State st = discord::Now();
    std::string t = "Подключение…";
    if (st == discord::DS_On) t = "Подключено: активность видна в Discord.";
    else if (st == discord::DS_NoId) t = "Не настроено: в файле ZenClient\\discord.txt нет ID приложения Discord.";
    else if (st == discord::DS_NoApp) t = "Discord на этом компьютере не найден. Запустите его, ZenClient подключится сам.";
    else if (st == discord::DS_Refused) { t = discord::Why(); t = "Discord отказал" + (t.empty() ? std::string(".") : ": " + t); }
    Note(t.c_str(), st == discord::DS_On);
    // ---- how it looks there
    const discord::Look l = DiscordLook();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool btn = !l.label.empty();
    const float w = ImGui::GetContentRegionAvail().x, pad = 14 * S, pic = 60 * S, h = (btn ? 134 : 90) * S, tx = p.x + pad * 2 + pic, tw = w - pad * 3 - pic;
    float y = p.y + pad;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(RGBA(35, 36, 41)), CardR(1));
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Edge()), CardR(1));
    dl->AddRectFilled(ImVec2(p.x + pad, y), ImVec2(p.x + pad + pic, y + pic), A(Accent(0.22f)), 10 * S);
    { const ImVec2 z = TextSize(F_Big, "Z"); Text(dl, F_Big, ImVec2(p.x + pad + (pic - z.x) * 0.5f, y + (pic - z.y) * 0.5f), Accent(), "Z"); }
    y -= 4 * S;
    Text(dl, F_Semi, ImVec2(tx, y), C_TEXT, "ZenClient"); y += 20 * S;
    for (const std::string* s : {&l.details, &l.state}) if (s->size() > 1) { TextFit(dl, F_Small, ImVec2(tx, y), RGBA(200, 203, 210), *s, tw); y += 17 * S; }
    if (l.since) {
        const long long s = std::max(0ll, (long long)time(nullptr) - l.since);
        char b[48];
        if (s >= 3600) snprintf(b, sizeof b, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60); else snprintf(b, sizeof b, "%02lld:%02lld", s / 60, s % 60);
        Text(dl, F_Small, ImVec2(tx, y), RGBA(85, 190, 120), b);
    }
    if (btn) {
        const ImVec2 a(p.x + pad, p.y + 88 * S), b(p.x + w - pad, p.y + 120 * S), z = TextSize(F_Body, l.label.c_str());
        dl->AddRectFilled(a, b, A(RGBA(78, 80, 88)), 6 * S);
        Text(dl, F_Body, ImVec2((a.x + b.x - z.x) * 0.5f, (a.y + b.y - z.y) * 0.5f), C_TEXT, l.label.c_str());
    }
    ImGui::Dummy(ImVec2(w, h + 8 * S));
    ToggleRow("dcwh", "Чем вы заняты", "Главное меню, дом, пауза или режим", &c.discordWhat, true);
    if (c.discordWhat) ToggleRow("dcda", "День забега", nullptr, &c.discordDay, true);
    ToggleRow("dcpa", "Сколько человек в пати", "Имена друзей и код комнаты не передаются", &c.discordParty, true);
    ToggleRow("dcbt", "Кнопка «Скачать с GitHub»", "Ведёт на github.com/" ZEN_REPO, &c.discordButton, true);
    SegRow("dcti", "Время", &c.discordTime, {"Нет", "С запуска", "Забега"});
    TextRow("dctx", "Своя строка", &c.discordText, "необязательно");
}
