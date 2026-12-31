// ZenClient - the tab "Шейдеры". Included from ui.cpp inside its anonymous namespace.

int g_shSub = 0;

void ShaderLooks() {
    Config& c = g_cfg;
    SectionLabel("ГОТОВЫЕ ВИДЫ");
    const int now = shd::PresetIs(c), n = shd::Presets();
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    const int cols = std::clamp((int)((w + gap) / (150 * S + gap)), 2, 4);
    const float bw = (w - gap * (cols - 1)) / cols;
    for (int i = 0; i < n; ++i) {
        if (i % cols) ImGui::SameLine(0, gap);
        char id[8]; snprintf(id, sizeof id, "shp%d", i);
        if (Button(id, shd::PresetName(i), ImVec2(bw, 40 * S), i == now, F_Body)) { shd::PresetSet(i, c); ConfigMarkDirty(); }
    }
    ImGui::Dummy(ImVec2(0, 2 * S));
    if (now < 0) Note("Сейчас свои настройки. Сохранить их можно вместе с остальными во вкладке «Конфиги».");
    SectionLabel("КАЧЕСТВО");
    SegRow("shq", "Качество", &c.shQuality, {"Быстро", "Средне", "Высоко"});
    ToggleRow("shsp", "Сравнить: слева с шейдерами, справа без них", nullptr, &c.shSplit, true);
    SectionLabel("КЛАВИША"); BindRow(BA_Shaders);
}
void ShaderSun() {
    Config& c = g_cfg;
    SectionLabel("СОЛНЦЕ");
    ToggleRow("shsu", "Солнце с настоящими тенями", "Свет падает через окна и двери, предметы и враги отбрасывают тени", &c.shSun);
    if (c.shSun) {
        SliderRow("shs1", "Яркость солнца", &c.shSunPower, 0.f, 3.f, "x%.2f");
        SliderRow("shs2", "С какой стороны светит", &c.shSunTurn, 0.f, 360.f, "%.0f°");
        SliderRow("shs3", "Высота над горизонтом", &c.shSunHigh, 5.f, 85.f, "%.0f°");
        PctRow("shs4", "Плотность теней", &c.shSunDark);
        ColorRow("shs5", "Цвет солнца", c.shSunCol);
        PctRow("shs6", "Лучи из окон и от солнца", &c.shRays, 0.f, 1.5f);
    }
    SectionLabel("ТЕНИ В УГЛАХ И ОТРАЖЁННЫЙ СВЕТ");
    PctRow("sha1", "Тени в углах и под предметами", &c.shAo, 0.f, 2.f);
    SliderRow("sha2", "Размер этих теней", &c.shAoR, 0.1f, 2.f, "%.2f м");
    PctRow("sha3", "Отражённый свет", &c.shBounce, 0.f, 2.f);
    SectionLabel("СВЕЧЕНИЕ");
    PctRow("shb1", "Свечение яркого", &c.shBloom, 0.f, 2.f);
    PctRow("shb2", "Что считать ярким", &c.shBloomFrom, 0.2f, 1.5f);
}
void ShaderAir() {
    Config& c = g_cfg;
    SectionLabel("ВОЗДУХ");
    PctRow("shh1", "Пыльная дымка", &c.shHaze, 0.f, 2.f);
    PctRow("shh2", "Туман у пола", &c.shHazeFloor, 0.f, 2.f);
    ColorRow("shh3", "Цвет дымки", c.shHazeCol);
    SectionLabel("ПОВЕРХНОСТИ");
    PctRow("shw1", "Мокрый пол с отражениями", &c.shWet);
    PctRow("shr1", "Рельеф дерева и стен", &c.shRelief);
    PctRow("shr2", "Чёткость", &c.shSharp);
    SectionLabel("ДВИЖЕНИЕ");
    PctRow("shm1", "Размытие при повороте", &c.shMotion, 0.f, 1.5f);
}
void ShaderColour() {
    Config& c = g_cfg;
    SectionLabel("ЦВЕТ");
    SegRow("sht", "Обработка", &c.shTone, {"Как в игре", "Киноплёнка", "Мягкая"});
    PctRow("shc1", "Яркость", &c.shExposure, 0.3f, 2.f);
    PctRow("shc2", "Контраст", &c.shContrast, 0.6f, 1.8f);
    PctRow("shc3", "Насыщенность", &c.shSat, 0.f, 2.f);
    PctRow("shc4", "Холоднее или теплее", &c.shWarm, -1.f, 1.f);
    PctRow("shc5", "Глаза привыкают к темноте", &c.shAdapt);
    SectionLabel("ОБЪЕКТИВ");
    PctRow("shl1", "Тёмные края", &c.shVignette);
    PctRow("shl2", "Зерно", &c.shGrain);
    PctRow("shl3", "Цветные края", &c.shAberr);
    PctRow("shl4", "Старая видеокассета", &c.shTape);
}
void TabShaders() {
    Config& c = g_cfg;
    if (ToggleRow("shon", "Шейдеры", "Солнце, тени, дымка, свечение и киноцвет прямо в игре", &c.shOn) && c.shOn) shd::Retry();
    if (!c.shOn) { Note("Выключено: картинка игры не меняется."); return; }
    bool game; { std::lock_guard<std::mutex> lk(g_snap.mtx); game = g_snap.inGame; }
    const shd::State st = shd::Now();
    char b[200];
    if (st == shd::SS_Failed) Note("Видеокарта не дала включить шейдеры: картинка остаётся обычной. Подробности в файле zen.log.");
    else if (!game) Note("Работают во время забега. Зайдите в дом, и настройки будут видны сразу.");
    else if (st == shd::SS_Flat) Note("Работают упрощённо: цвет, свечение и плёнка. Глубину сцены получить не удалось, поэтому теней в углах и дымки нет.");
    else if (st == shd::SS_Full) { if (shd::Cost() > 0.f) snprintf(b, sizeof b, "Работают полностью. Видеокарта тратит на них %.1f мс за кадр.", shd::Cost()); else snprintf(b, sizeof b, "Работают полностью."); Note(b, true); }
    else Note("Готовятся…");
    if (c.fullBright) {
        Note("Включён Full Bright: он заливает дом ровным светом, и солнца с тенями почти не видно.");
        if (Button("shfb", "Выключить Full Bright", ImVec2(230 * S, 36 * S), true, F_Body)) { c.fullBright = false; ConfigMarkDirty(); }
        ImGui::Dummy(ImVec2(0, 4 * S));
    }
    SegRow("shsub", nullptr, &g_shSub, {"Виды", "Свет", "Воздух", "Цвет"});
    switch (g_shSub) {
    case 1: ShaderSun(); break;
    case 2: ShaderAir(); break;
    case 3: ShaderColour(); break;
    default: ShaderLooks(); break;
    }
    ImGui::Dummy(ImVec2(0, 6 * S));
}
