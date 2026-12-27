// ZenClient - the tab with the looks for Granny: a turning preview, the characters and the user's own files.
// Included from ui.cpp inside its anonymous namespace. The pictures are drawn by models::Render on a worker thread, so
// the game does not wait for them.

struct ModelPic { std::string key; int w = 0, h = 0; ID3D11ShaderResourceView* srv = nullptr; };
struct ModelShot {                       // one picture at a time
    std::mutex m;
    bool busy = false, done = false;
    int slot = 0, w = 0, h = 0;
    std::string key, err;
    models::State st = models::MS_None;
    std::vector<uint32_t> px;
};
ModelShot& g_mshot = *new ModelShot;     // never freed: the worker may outlive the interface
std::vector<ModelPic> g_mpics;           // 0 the preview, then one per character
ID3D11Device* g_mdev = nullptr;          // whose textures they are; only compared
float g_myaw = 0.35f, g_mlast = -1.f;
bool g_mdrag = false;
std::string g_merr;                      // why the file cannot be shown

std::string ModelKeyId() { return g_cfg.grannyModel + "|" + std::to_string(g_cfg.grannyTurn) + std::to_string(g_cfg.grannyUp); }
std::string ModelName(const std::string& key) {
    if (key.empty()) return "Обычная Бабка";
    if (key == models::kGrandpa) return "Дед";
    for (auto& e : models::Builtin()) if (e.key == key) return e.name;
    std::string n = key.rfind("file:", 0) == 0 ? key.substr(5) : key;
    size_t s = n.find_last_of('\\');
    if (s != std::string::npos) n = n.substr(s + 1);
    return n;
}
void ModelPicSet(ModelPic& p, int w, int h, const std::vector<uint32_t>& px) {
    auto* font = reinterpret_cast<ID3D11ShaderResourceView*>((uintptr_t)ImGui::GetIO().Fonts->TexID);
    if (!font || w < 1 || h < 1 || px.size() < (size_t)w * h) return;
    ID3D11Device* dev = nullptr;
    font->GetDevice(&dev);
    if (!dev) return;
    if (dev != g_mdev) {                 // the game made a new device
        for (auto& q : g_mpics) { if (q.srv) q.srv->Release(); q = ModelPic(); }
        g_mdev = dev;
    }
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA s{px.data(), (UINT)w * 4, 0};
    ID3D11Texture2D* t = nullptr;
    ID3D11ShaderResourceView* v = nullptr;
    if (SUCCEEDED(dev->CreateTexture2D(&d, &s, &t))) { dev->CreateShaderResourceView(t, nullptr, &v); t->Release(); }
    dev->Release();
    if (!v) return;
    if (p.srv) p.srv->Release();
    p.srv = v; p.w = w; p.h = h;
}
// Takes the finished picture, starts the next one.
void ModelPictures(int pw, int ph, int tw, int th) {
    const auto& list = models::Builtin();
    g_mpics.resize(list.size() + 1);
    ModelShot& s = g_mshot;
    std::lock_guard<std::mutex> lk(s.m);
    if (s.done) {
        s.done = false;
        ModelPic& p = g_mpics[std::clamp(s.slot, 0, (int)list.size())];
        if (s.slot == 0 && s.key == ModelKeyId()) g_merr = s.st == models::MS_Failed ? s.err : "";
        if (s.st == models::MS_Ready) { ModelPicSet(p, s.w, s.h, s.px); p.key = s.key; }
    }
    if (s.busy) return;
    int slot = -1, w = tw, h = th;
    std::string key;
    for (size_t i = 0; i < list.size() && slot < 0; ++i) if (g_mpics[i + 1].key.empty() || std::abs(g_mpics[i + 1].w - tw) > 2) { slot = (int)i + 1; key = list[i].key; }
    const std::string& cur = g_cfg.grannyModel;
    const bool shown = !cur.empty() && cur != models::kGrandpa;
    if (shown && (g_mpics[0].key != ModelKeyId() || slot < 0)) {
        if (g_time - g_mlast < 1 / 30.f && g_time >= g_mlast) return;
        g_mlast = g_time;
        slot = 0; key = cur; w = pw; h = ph;
    }
    if (slot < 0) return;
    s.busy = true;
    s.slot = slot; s.w = w; s.h = h;
    s.key = slot ? key : ModelKeyId();
    std::thread([key, w, h, slot, turn = g_cfg.grannyTurn, up = g_cfg.grannyUp, yaw = slot ? 0.35f : g_myaw, t = slot ? 0.f : g_time] {
        models::Ptr m;
        std::string err;
        models::State st = models::Get(key, turn, up, m, &err);
        std::vector<uint32_t> px;
        if (st == models::MS_Ready && m) {
            models::Pose pose;
            models::IdlePose(t, pose);
            models::View v;
            v.yaw = yaw;
            v.zoom = 0.93f;
            models::Render(*m, pose, v, w, h, px);
        }
        std::lock_guard<std::mutex> lk2(g_mshot.m);
        g_mshot.px.swap(px); g_mshot.err = err; g_mshot.st = st;
        g_mshot.busy = false; g_mshot.done = true;
    }).detach();
}
void ModelPick(const std::string& key) {
    g_cfg.grannyModel = g_cfg.grannyModel == key ? "" : key;
    g_merr.clear();
    ConfigMarkDirty();
}
// The game side hears about every change, also from a loaded config. Every frame, render thread.
void ModelSync(bool again = false) {
    static std::string key;
    static int turn = 0, up = 0;
    static float bright = 1.f;
    const Config& c = g_cfg;
    if (!again && key == c.grannyModel && turn == c.grannyTurn && up == c.grannyUp && bright == c.grannyBright) return;
    key = c.grannyModel; turn = c.grannyTurn; up = c.grannyUp; bright = c.grannyBright;
    ActionModel(key, turn, up, bright, again);
}

bool ModelCard(const char* id, ImVec2 size, const std::string& name, const ModelPic* pic, const char* text, bool on) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + size.x, p.y + size.y);
    ImGui::PushID(id);
    bool press = ImGui::InvisibleButton("##b", size);
    float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), on ? 1.f : 0.f, 12.f);
    ImGui::PopID();
    float r = CardR(-2), nh = 28 * S;
    dl->AddRectFilled(p, b, A(LerpCol(LerpCol(Surface(2, 2, 3), Surface(14, 16, 19), hv), AccentMix(0.f), k * 0.20f)), r);
    if (pic && pic->srv) {
        float h = size.y - nh - 6 * S, w = h * pic->w / std::max(1, pic->h);
        dl->AddImage((ImTextureID)(uintptr_t)pic->srv, ImVec2(p.x + (size.x - w) * 0.5f, p.y + 6 * S), ImVec2(p.x + (size.x + w) * 0.5f, p.y + 6 * S + h), ImVec2(0, 0), ImVec2(1, 1), A(IM_COL32_WHITE));
    } else if (text) {
        ImFont* f = F_Small;
        float tw = size.x - 20 * S, th = WrappedHeight(f, text, tw);
        DrawIcon(dl, IC_USER, ImVec2(p.x + size.x * 0.5f, p.y + (size.y - nh - th) * 0.5f - 6 * S), 13 * S, A(LerpCol(C_DIM, Accent(), k)));
        TextWrapped(dl, f, ImVec2(p.x + (size.x - std::min(tw, TextSize(f, text).x)) * 0.5f, p.y + (size.y - nh - th) * 0.5f + 16 * S), C_DIM, text, tw);
    }
    dl->AddRect(p, b, A(LerpCol(LerpCol(Edge(), Accent(0.45f), hv), Accent(0.9f), k)), r);
    float tw = std::min(TextSize(F_Semi, name.c_str()).x, size.x - 12 * S);
    TextFit(dl, F_Semi, ImVec2(p.x + (size.x - tw) * 0.5f, b.y - nh + 4 * S), LerpCol(C_TEXT, Accent(), k), name, size.x - 12 * S);
    return press;
}

void TabModels() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    int state; std::string text;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); state = g_snap.modelState; text = g_snap.modelText; }
    static std::vector<models::Entry> files;
    static float scan = -100.f;
    if (g_time - scan > 2.f || g_time < scan) { scan = g_time; files = models::Files(); }
    const bool file = c.grannyModel.rfind("file:", 0) == 0, none = c.grannyModel.empty(), grandpa = c.grannyModel == models::kGrandpa;

    int cols = w > 640 * S ? 5 : 4;
    ImVec2 cell((w - gap * (cols - 1)) / cols, 168 * S), view(190 * S, 250 * S);
    int th = (int)(cell.y - 34 * S);
    ModelPictures((int)view.x, (int)view.y, (int)(th * 0.72f), th);

    // ---- preview and what is going on
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + view.y);
    Card(dl, p, b, 0.f, !none, 11.f);
    ImGui::InvisibleButton("##mview", view);
    if (ImGui::IsItemActive()) { g_mdrag = true; g_myaw += ImGui::GetIO().MouseDelta.x * 0.012f; }
    else if (g_mdrag && !ImGui::IsItemHovered()) g_mdrag = false;
    if (!g_mdrag) g_myaw += g_dt * 0.5f;
    if (g_myaw > IM_PI) g_myaw -= 2 * IM_PI; else if (g_myaw < -IM_PI) g_myaw += 2 * IM_PI;
    const ModelPic& pic = g_mpics[0];
    if (!none && !grandpa && pic.srv && pic.key == ModelKeyId())
        dl->AddImage((ImTextureID)(uintptr_t)pic.srv, p, ImVec2(p.x + view.x, b.y), ImVec2(0, 0), ImVec2(1, 1), A(IM_COL32_WHITE));
    else DrawIcon(dl, IC_USER, ImVec2(p.x + view.x * 0.5f, p.y + view.y * 0.5f), 34 * S, A(WithAlpha(C_DIM, 0.6f)));
    float x = p.x + view.x + 6 * S, tw = b.x - x - 16 * S, y = p.y + 16 * S;
    TextFit(dl, F_Title, ImVec2(x, y), C_TEXT, ModelName(c.grannyModel), tw);
    y += 30 * S;
    std::string desc = none ? "Бабка выглядит так, как задумано в игре." : grandpa ? "Настоящая модель Деда из самой игры на движениях Бабки. Картинки здесь нет: модель берётся прямо с уровня." : file ? "Модель из вашей папки." : "";
    for (auto& e : models::Builtin()) if (e.key == c.grannyModel) desc = e.desc;
    TextWrapped(dl, F_Small, ImVec2(x, y), C_DIM, desc.c_str(), tw);
    y += WrappedHeight(F_Small, desc.c_str(), tw) + 12 * S;
    std::string st;
    ImU32 col = C_DIM;
    if (!g_merr.empty() && file) { st = g_merr; col = RGBA(255, 120, 120); }
    else if (none) st = "";
    else if (state == 4) { st = "Надета на Бабку"; col = Accent(); }
    else if (state == 3) { st = text; col = RGBA(255, 120, 120); }
    else if (state == 1) st = "Модель загружается…";
    else st = text.empty() ? "Бабки сейчас нет на экране: модель наденется сама, когда она появится" : text;
    if (!st.empty()) TextWrapped(dl, F_Small, ImVec2(x, y), col, st.c_str(), tw);
    if (!none) {
        ImGui::SetCursorScreenPos(ImVec2(x, b.y - 48 * S));
        if (Button("moff", "Вернуть обычную", ImVec2(std::min(tw, 180 * S), 34 * S), false, F_Body)) ModelPick("");
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, b.y));
    ImGui::Dummy(ImVec2(w, RowGap()));

    // ---- characters
    SectionLabel("ПЕРСОНАЖИ");
    const auto& list = models::Builtin();
    ImVec2 g = ImGui::GetCursorScreenPos();
    int n = 0;
    auto place = [&] { ImGui::SetCursorScreenPos(ImVec2(g.x + (n % cols) * (cell.x + gap), g.y + (n / cols) * (cell.y + gap))); ++n; };
    place();
    if (ModelCard("m_none", cell, "Обычная", nullptr, "Как в игре", none) && !none) ModelPick("");
    place();
    if (ModelCard("m_grandpa", cell, "Дед", nullptr, "Из самой игры", grandpa)) ModelPick(models::kGrandpa);
    for (size_t i = 0; i < list.size(); ++i) {
        place();
        if (ModelCard(("m_" + list[i].key).c_str(), cell, list[i].name, &g_mpics[i + 1], nullptr, c.grannyModel == list[i].key)) ModelPick(list[i].key);
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 4 * S));

    // ---- files
    SectionLabel("СВОИ МОДЕЛИ");
    for (size_t i = 0; i < files.size(); ++i) {
        ImGui::PushID((int)i);
        if (Button("mfile", files[i].name.c_str(), ImVec2(w, 36 * S), c.grannyModel == files[i].key, F_Body)) ModelPick(files[i].key);
        ImGui::PopID();
    }
    float bw = (w - gap) * 0.5f;
    ImVec2 q = ImGui::GetCursorScreenPos();
    if (Button("mfolder", "Открыть папку моделей", ImVec2(bw, 36 * S), false, F_Body)) OpenFolder(models::Folder());
    ImGui::SetCursorScreenPos(ImVec2(q.x + bw + gap, q.y));
    if (Button("mrefresh", "Обновить", ImVec2(bw, 36 * S), false, F_Body)) {
        models::Forget();
        scan = -100.f;
        g_merr.clear();
        if (!g_mpics.empty()) g_mpics[0].key.clear();
        ModelSync(true);
    }
    ImGui::Dummy(ImVec2(w, 2 * S));
    if (file) {
        SegRow("mturn", "Повернуть модель", &c.grannyTurn, {"0°", "90°", "180°", "270°"});
        SegRow("mup", "Где у модели верх", &c.grannyUp, {"Ось Y", "Ось Z"});
    }
    Note("Положите в папку файл .obj вместе с .mtl и картинками (.png или .jpg). Лучше всего подходят фигуры человека с разведёнными в стороны руками: скелет подберётся сам. До 60 000 вершин.");
    if (!none) {
        SectionLabel("ВИД В ИГРЕ");
        SliderRow("mbright", "Яркость модели", &c.grannyBright, 0.3f, 3.f, "x%.2f");
    }
    Note("Меняется только внешность Бабки: движения, звуки и поведение остаются прежними. Дед в забеге не меняется.");
}
