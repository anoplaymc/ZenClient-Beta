// ZenClient Launcher - its own look: settings, their panel and the background.
// Included from launcher.cpp inside its anonymous namespace. Kept in ZenClient\launcher_ui.ini.

struct Look {
    int bg = 0;                     // 0 moving lights, 1 gradient, 2 one colour, 3 own picture
    float bg1[3] = {0.031f, 0.035f, 0.047f}, bg2[3] = {0.10f, 0.05f, 0.20f};
    float light = 1.f;              // brightness of the lights
    std::string image;              // full path
    float dim = 0.40f;              // darkness over the picture
    bool imageBlur = false;
    int particles = 1;              // 0 none, 1 sparks, 2 snow
    bool ownAccent = false;         // otherwise the accent colour of the menu in the game
    float accent[3] = {0.27f, 0.87f, 0.55f};
    bool glass = true;
    float density = 0.5f, radius = 18.f;
    int button = 0;                 // 0 filled, 1 gradient, 2 outline
    bool left = false;              // start button and channels on the left
    bool news = true, pills = true, motion = true;
    std::string tag = "G R A N N Y   L E G A C Y", title1 = "Zen", title2 = "Client", play = "Играть";
};
Look g_look;
float g_menuAccent[3];              // from config.ini
bool g_lookOpen = false;
int g_lookTab = 0;
float g_lookDirty = -1.f;

struct LookKey { const char* key; char type; void* ptr; float lo, hi; };   // b, i, f, c = three colours, s
const LookKey kLook[] = {
    {"background", 'i', &g_look.bg, 0, 3}, {"color1", 'c', g_look.bg1, 0, 1}, {"color2", 'c', g_look.bg2, 0, 1}, {"light", 'f', &g_look.light, 0, 2},
    {"image", 's', &g_look.image, 0, 1000}, {"image_dim", 'f', &g_look.dim, 0, 0.95f}, {"image_blur", 'b', &g_look.imageBlur, 0, 1}, {"particles", 'i', &g_look.particles, 0, 2},
    {"own_accent", 'b', &g_look.ownAccent, 0, 1}, {"accent", 'c', g_look.accent, 0, 1}, {"glass", 'b', &g_look.glass, 0, 1}, {"density", 'f', &g_look.density, 0.1f, 1},
    {"radius", 'f', &g_look.radius, 0, 28}, {"button", 'i', &g_look.button, 0, 2}, {"left", 'b', &g_look.left, 0, 1}, {"news", 'b', &g_look.news, 0, 1},
    {"pills", 'b', &g_look.pills, 0, 1}, {"motion", 'b', &g_look.motion, 0, 1}, {"tag", 's', &g_look.tag, 0, 90}, {"title1", 's', &g_look.title1, 0, 60},
    {"title2", 's', &g_look.title2, 0, 60}, {"play", 's', &g_look.play, 0, 36}};

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
void ApplyAccent() { memcpy(g_accent, g_look.ownAccent ? g_look.accent : g_menuAccent, sizeof g_accent); }
void LookChanged() { g_lookDirty = 0.6f; ApplyAccent(); }

void LoadLook() {
    memcpy(g_menuAccent, g_accent, sizeof g_accent);
    FILE* f = _wfopen((g_dir + L"ZenClient\\launcher_ui.ini").c_str(), L"rb");
    if (!f) return;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        std::string l = line;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        size_t q = l.find('=');
        if (q == std::string::npos) continue;
        std::string v = l.substr(q + 1);
        l.resize(q);
        auto num = [](const char* s, float lo, float hi, float old) { float x = (float)atof(s); return x == x ? std::clamp(x, lo, hi) : old; };
        for (auto& k : kLook) {
            if (l != k.key) continue;
            if (k.type == 'b') *(bool*)k.ptr = atoi(v.c_str()) != 0;
            else if (k.type == 'i') *(int*)k.ptr = std::clamp(atoi(v.c_str()), (int)k.lo, (int)k.hi);
            else if (k.type == 'f') *(float*)k.ptr = num(v.c_str(), k.lo, k.hi, *(float*)k.ptr);
            else if (k.type == 's') { if (v.size() <= (size_t)k.hi) *(std::string*)k.ptr = v; }
            else {
                const char* s = v.c_str();
                for (int i = 0; i < 3 && s; ++i) { ((float*)k.ptr)[i] = num(s, 0, 1, ((float*)k.ptr)[i]); s = strchr(s, ' '); if (s) ++s; }
            }
        }
    }
    fclose(f);
    ApplyAccent();
}
void SaveLook() {
    g_lookDirty = -1.f;
    FILE* f = _wfopen((g_dir + L"ZenClient\\launcher_ui.ini").c_str(), L"wb");
    if (!f) return;
    for (auto& k : kLook) {
        if (k.type == 'b') fprintf(f, "%s=%d\n", k.key, *(bool*)k.ptr);
        else if (k.type == 'i') fprintf(f, "%s=%d\n", k.key, *(int*)k.ptr);
        else if (k.type == 'f') fprintf(f, "%s=%.3f\n", k.key, *(float*)k.ptr);
        else if (k.type == 's') fprintf(f, "%s=%s\n", k.key, ((std::string*)k.ptr)->c_str());
        else fprintf(f, "%s=%.3f %.3f %.3f\n", k.key, ((float*)k.ptr)[0], ((float*)k.ptr)[1], ((float*)k.ptr)[2]);
    }
    fclose(f);
}

// ------------------------------------------------------------------ the picture
ID3D11ShaderResourceView* g_pic = nullptr;
std::string g_picPath;              // what g_pic was made of (also after a failure: tried once)
template <class T> void Free(T*& p) { if (p) p->Release(); p = nullptr; }

// Decodes the file and scales it so that it covers the window.
void LoadPicture() {
    if (g_picPath == g_look.image) return;
    g_picPath = g_look.image;
    Free(g_pic);
    if (g_picPath.empty()) return;
    IWICImagingFactory* fac = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICBitmapScaler* sc = nullptr; IWICFormatConverter* cv = nullptr;
    UINT w = 0, h = 0;
    std::vector<uint8_t> px((size_t)W * H * 4);
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateDecoderFromFilename(Wide(g_picPath).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
              SUCCEEDED(dec->GetFrame(0, &fr)) && SUCCEEDED(fr->GetSize(&w, &h)) && w && h;
    if (ok) {
        double k = std::max((double)W / w, (double)H / h);
        UINT sw = std::max<UINT>(W, (UINT)std::lround(w * k)), sh = std::max<UINT>(H, (UINT)std::lround(h * k));
        WICRect part{(INT)(sw - W) / 2, (INT)(sh - H) / 2, W, H};
        ok = sw < 20000 && sh < 20000 && SUCCEEDED(fac->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(fr, sw, sh, WICBitmapInterpolationModeFant)) &&
             SUCCEEDED(fac->CreateFormatConverter(&cv)) && SUCCEEDED(cv->Initialize(sc, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
             SUCCEEDED(cv->CopyPixels(&part, W * 4, (UINT)px.size(), px.data()));
    }
    if (ok) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = W; td.Height = H; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{px.data(), (UINT)W * 4, 0};
        ID3D11Texture2D* t = nullptr;
        if (SUCCEEDED(g_dev->CreateTexture2D(&td, &sd, &t))) g_dev->CreateShaderResourceView(t, nullptr, &g_pic);
        Free(t);
    }
    Free(cv); Free(sc); Free(fr); Free(dec); Free(fac);
}
void ChoosePicture() {
    wchar_t p[1024] = {};
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o; o.hwndOwner = g_hwnd; o.lpstrFile = p; o.nMaxFile = 1023;
    o.lpstrFilter = L"Картинки\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp;*.tif;*.tiff\0Все файлы\0*.*\0";
    o.lpstrTitle = L"Фон лаунчера";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&o)) return;
    g_look.image = Utf8(p);
    g_picPath.clear();
    LookChanged();
}

// ------------------------------------------------------------------ background
void DrawBackground(ImDrawList* bg, ImVec2 disp, float e) {
    const Look& l = g_look;
    const float t0 = l.motion ? g_time : 12.f;
    auto col = [](const float* c, float a = 1.f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], a)); };
    bg->AddRectFilled(ImVec2(0, 0), disp, col(l.bg1));
    if (l.bg == 0 && l.light > 0.01f) {
        const ImVec4 ac(g_accent[0], g_accent[1], g_accent[2], 1);
        auto light = [&](ImVec2 c, float r, ImVec4 v, float k) {
            v.w = k * e * l.light;
            for (int i = 30; i >= 1; --i) bg->AddCircleFilled(c, r * i / 30.f, ImGui::ColorConvertFloat4ToU32(v), 96);
        };
        light(ImVec2(disp.x * (0.78f + 0.07f * std::sin(t0 * 0.21f)), disp.y * (0.30f + 0.12f * std::cos(t0 * 0.27f))), 300, ac, 0.013f);
        light(ImVec2(disp.x * (0.22f + 0.08f * std::cos(t0 * 0.17f)), disp.y * (0.86f + 0.08f * std::sin(t0 * 0.23f))), 280, ImVec4(ac.x * 0.45f + 0.10f, ac.y * 0.35f + 0.10f, ac.z * 0.5f + 0.45f, 1), 0.012f);
    } else if (l.bg == 1) {
        ImU32 a = col(l.bg1), b = col(l.bg2), m = Lerp(a, b, 0.5f);
        bg->AddRectFilledMultiColor(ImVec2(0, 0), disp, a, m, b, m);
    } else if (l.bg == 3) {
        LoadPicture();
        if (g_pic) {
            bg->AddImage((ImTextureID)(intptr_t)g_pic, ImVec2(0, 0), disp);
            if (l.imageBlur) { BlurCapture(bg); BlurRect(bg, ImVec2(0, 0), disp, 0.f, 1.f); }
            bg->AddRectFilled(ImVec2(0, 0), disp, RGBA(0, 0, 0, l.dim));
        }
    }
    if (l.particles == 1) for (int i = 0; i < 9; ++i) {
        float t = std::fmod(t0 * (0.018f + 0.004f * (i % 4)) + i * 0.37f, 1.f), x = disp.x * std::fmod(0.13f + i * 0.271f, 1.f) + 18 * std::sin(t0 * 0.4f + i);
        bg->AddCircleFilled(ImVec2(x, disp.y * (1.05f - 1.1f * t)), 1.4f + (i % 3) * 0.7f, Accent(0.35f * e * std::sin(t * IM_PI)), 12);
    }
    if (l.particles == 2) for (int i = 0; i < 46; ++i) {
        float t = std::fmod(t0 * (0.035f + 0.012f * (i % 5)) + i * 0.217f, 1.f), x = disp.x * std::fmod(i * 0.6180f, 1.f) + 14 * std::sin(t0 * 0.7f + i * 1.7f);
        bg->AddCircleFilled(ImVec2(x, disp.y * (1.04f * t - 0.02f)), 1.2f + (i % 4) * 0.6f, RGBA(255, 255, 255, (0.25f + 0.12f * (i % 4)) * e), 10);
    }
    bg->AddRect(ImVec2(0, 0), disp, RGBA(255, 255, 255, 0.08f));
}

// ------------------------------------------------------------------ rows of the panel
const float kRow = 36, kName = 150;
ImVec2 RowBegin(const char* name) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    Tx(ImGui::GetWindowDrawList(), F_Item, ImVec2(p.x + 4, p.y + (kRow - F_Item->FontSize) * 0.5f), RGBA(222, 226, 234), name);
    return p;
}
void RowEnd(ImVec2 p) { ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + kRow)); ImGui::Dummy(ImVec2(1, 0)); }

bool Segments(const char* id, ImVec2 p, float w, float h, int* v, std::initializer_list<const char*> names) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cw = w / names.size();
    bool changed = false;
    ImGui::PushID(id);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Fade(RGBA(0, 0, 0, 0.32f), g_alpha), 9);
    float at = Anim(ImGui::GetID("at"), (float)*v, 18.f);
    dl->AddRectFilled(ImVec2(p.x + at * cw + 2, p.y + 2), ImVec2(p.x + (at + 1) * cw - 2, p.y + h - 2), Fade(Accent(0.9f), g_alpha), 7);
    int i = 0;
    for (const char* n : names) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + i * cw, p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##s", ImVec2(cw, h)) && *v != i) { *v = i; changed = true; }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        ImVec2 ts = TS(F_Small, n);
        Tx(dl, F_Small, ImVec2(p.x + i * cw + (cw - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), *v == i ? OnAccent() : hov ? RGBA(240, 242, 246) : RGBA(160, 166, 178), n);
        ++i;
    }
    ImGui::PopID();
    return changed;
}
void SegRow(const char* name, int* v, std::initializer_list<const char*> names) {
    ImVec2 p = RowBegin(name);
    if (Segments(name, ImVec2(p.x + kName, p.y + 4), ImGui::GetContentRegionAvail().x - kName, kRow - 8, v, names)) LookChanged();
    RowEnd(p);
}
void ToggleRow(const char* name, bool* v) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x;
    if (ImGui::InvisibleButton(name, ImVec2(w, kRow))) { *v = !*v; LookChanged(); }
    float t = Anim(ImGui::GetID(name), *v ? 1.f : 0.f, 16.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a(p.x + w - 38, p.y + 8), b(p.x + w, p.y + 28);
    dl->AddRectFilled(a, b, Fade(Lerp(RGBA(70, 75, 88, 0.8f), Accent(), t), g_alpha), 10);
    dl->AddCircleFilled(ImVec2(a.x + 10 + 18 * t, a.y + 10), 7, Fade(RGBA(255, 255, 255), g_alpha), 20);
    RowEnd(p);
}
void SliderRow(const char* name, float* v, float lo, float hi, const char* fmt, float show = 1.f) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x, x0 = p.x + kName + 6, x1 = p.x + w - 56, y = p.y + kRow * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(x0 - 6, p.y));
    ImGui::InvisibleButton(name, ImVec2(x1 - x0 + 12, kRow));
    if (ImGui::IsItemActive()) {
        float nv = lo + (hi - lo) * std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.f, 1.f);
        if (nv != *v) { *v = nv; LookChanged(); }
    }
    float t = std::clamp((*v - lo) / (hi - lo), 0.f, 1.f), k = x0 + (x1 - x0) * t;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(x0, y - 2), ImVec2(x1, y + 2), Fade(RGBA(255, 255, 255, 0.14f), g_alpha), 2);
    dl->AddRectFilled(ImVec2(x0, y - 2), ImVec2(k, y + 2), Fade(Accent(), g_alpha), 2);
    dl->AddCircleFilled(ImVec2(k, y), ImGui::IsItemHovered() || ImGui::IsItemActive() ? 8.f : 6.5f, Fade(RGBA(255, 255, 255), g_alpha), 24);
    char b[32];
    snprintf(b, sizeof b, fmt, *v * show);
    ImVec2 ts = TS(F_Small, b);
    Tx(dl, F_Small, ImVec2(p.x + w - ts.x, y - ts.y * 0.5f), Accent(), b);
    RowEnd(p);
}
void ColorRow(const char* name, float* c) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushID(name);
    if (ImGui::InvisibleButton("##c", ImVec2(w, kRow))) ImGui::OpenPopup("##pick");
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a(p.x + w - 52, p.y + 7), b(p.x + w, p.y + kRow - 7);
    dl->AddRectFilled(a, b, Fade(ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1)), g_alpha), 7);
    dl->AddRect(a, b, Fade(RGBA(255, 255, 255, hov ? 0.6f : 0.28f), g_alpha), 7);
    if (ImGui::BeginPopup("##pick")) {
        ImGui::SetNextItemWidth(190);
        if (ImGui::ColorPicker3("##p", c, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_PickerHueWheel)) LookChanged();
        ImGui::EndPopup();
    }
    ImGui::PopID();
    RowEnd(p);
}
void TextRow(const char* name, std::string* s, size_t limit) {
    ImVec2 p = RowBegin(name);
    char b[128];
    snprintf(b, sizeof b, "%s", s->c_str());
    ImGui::SetCursorScreenPos(ImVec2(p.x + kName, p.y + 3));
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::PushID(name);
    if (ImGui::InputText("##t", b, std::min(sizeof b, limit + 1))) { *s = b; LookChanged(); }
    ImGui::PopID();
    RowEnd(p);
}
bool PlainButton(const char* name, ImVec2 p, ImVec2 size, bool on = false) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool c = ImGui::InvisibleButton(name, size);
    float ht = Anim(ImGui::GetID(name), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
    ImVec2 b(p.x + size.x, p.y + size.y), ts = TS(F_Small, name);
    dl->AddRectFilled(p, b, Fade(on ? Accent(0.22f) : RGBA(255, 255, 255, 0.06f + 0.06f * ht), g_alpha), 9);
    dl->AddRect(p, b, Fade(Lerp(RGBA(255, 255, 255, 0.08f), Accent(0.6f), on ? 1.f : ht), g_alpha), 9);
    Tx(dl, F_Small, ImVec2(p.x + (size.x - ts.x) * 0.5f, p.y + (size.y - ts.y) * 0.5f), RGBA(230, 233, 240), name);
    return c;
}

// ------------------------------------------------------------------ the panel
const char* const kStyles[] = {"Стандарт", "Океан", "Закат", "Снегопад", "Неон", "Минимал"};
// Ready looks change colours and shapes only: texts, the picture and the places of things stay.
void ApplyStyle(int i) {
    Look d;
    d.image = g_look.image; d.left = g_look.left; d.news = g_look.news; d.pills = g_look.pills;
    d.tag = g_look.tag; d.title1 = g_look.title1; d.title2 = g_look.title2; d.play = g_look.play;
    auto set = [](float* c, float r, float g, float b) { c[0] = r; c[1] = g; c[2] = b; };
    if (i) d.ownAccent = true;
    switch (i) {
    case 1: d.bg = 1; set(d.bg1, 0.02f, 0.06f, 0.13f); set(d.bg2, 0.03f, 0.25f, 0.36f); set(d.accent, 0.30f, 0.80f, 1.f); d.button = 1; break;
    case 2: d.bg = 1; set(d.bg1, 0.16f, 0.05f, 0.18f); set(d.bg2, 0.45f, 0.17f, 0.12f); set(d.accent, 1.f, 0.60f, 0.35f); d.button = 1; d.radius = 22; break;
    case 3: d.bg = 1; set(d.bg1, 0.07f, 0.11f, 0.19f); set(d.bg2, 0.22f, 0.32f, 0.45f); set(d.accent, 0.72f, 0.90f, 1.f); d.particles = 2; d.radius = 24; d.density = 0.35f; break;
    case 4: set(d.bg1, 0.02f, 0.01f, 0.05f); set(d.accent, 1.f, 0.25f, 0.80f); d.light = 1.7f; d.button = 2; d.radius = 8; break;
    case 5: d.bg = 2; set(d.bg1, 0.05f, 0.05f, 0.055f); set(d.accent, 0.90f, 0.91f, 0.93f); d.particles = 0; d.glass = false; d.radius = 6; break;
    default: break;
    }
    g_look = d;
    LookChanged();
}

void LookPanel(ImVec2 a, ImVec2 b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Tx(dl, F_Small, ImVec2(a.x + 22, a.y + 16), RGBA(130, 136, 148), "ОФОРМЛЕНИЕ ЛАУНЧЕРА");
    ImVec2 x(b.x - 42, a.y + 8);
    ImGui::SetCursorScreenPos(x);
    if (ImGui::InvisibleButton("##lookx", ImVec2(30, 28))) g_lookOpen = false;
    Cross(dl, ImVec2(x.x + 15, x.y + 14), 4.5f, Fade(ImGui::IsItemHovered() ? RGBA(255, 255, 255) : RGBA(150, 156, 168), g_alpha), 1.6f);
    Segments("tabs", ImVec2(a.x + 16, a.y + 42), b.x - a.x - 32, 32, &g_lookTab, {"Стили", "Фон", "Панели", "Тексты"});
    ImGui::SetCursorScreenPos(ImVec2(a.x + 16, a.y + 82));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0.32f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.07f, 0.08f, 0.10f, 0.98f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 12.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 7));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5.f);
    ImGui::PushID(g_lookTab);
    ImGui::BeginChild("##look", ImVec2(b.x - a.x - 26, b.y - a.y - 94), 0, 0);
    ImGui::BeginChild("##rows", ImVec2(b.x - a.x - 40, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar);
    Look& l = g_look;
    float w = ImGui::GetContentRegionAvail().x;
    switch (g_lookTab) {
    case 0: {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float cw = (w - 16) / 3;
        for (int i = 0; i < 6; ++i) if (PlainButton(kStyles[i], ImVec2(p.x + (i % 3) * (cw + 8), p.y + (i / 3) * 42), ImVec2(cw, 34))) ApplyStyle(i);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 88));
        ToggleRow("Свой акцентный цвет", &l.ownAccent);
        if (l.ownAccent) ColorRow("Акцент", l.accent);
        SegRow("Кнопка «Играть»", &l.button, {"Заливка", "Градиент", "Контур"});
        break;
    }
    case 1:
        SegRow("Фон", &l.bg, {"Сияние", "Градиент", "Цвет", "Картинка"});
        if (l.bg == 3) {
            ImVec2 p = RowBegin(l.image.empty() ? "Файл не выбран" : g_pic ? "Картинка выбрана" : "Файл не открылся");
            if (PlainButton("Выбрать файл…", ImVec2(p.x + kName, p.y + 3), ImVec2(w - kName, kRow - 6))) ChoosePicture();
            RowEnd(p);
            SliderRow("Затемнение", &l.dim, 0, 0.95f, "%.0f%%", 100);
            ToggleRow("Размыть картинку", &l.imageBlur);
        }
        if (l.bg == 0) SliderRow("Яркость сияния", &l.light, 0, 2, "%.0f%%", 100);
        if (l.bg != 3) ColorRow(l.bg == 1 ? "Первый цвет" : "Цвет фона", l.bg1);
        if (l.bg == 1) ColorRow("Второй цвет", l.bg2);
        SegRow("Частицы", &l.particles, {"Нет", "Искры", "Снег"});
        ToggleRow("Движение фона", &l.motion);
        break;
    case 2: {
        ToggleRow("Блюр под панелями", &l.glass);
        SliderRow("Плотность панелей", &l.density, 0.1f, 1, "%.0f%%", 100);
        SliderRow("Скругление", &l.radius, 0, 28, "%.0f px");
        int side = l.left ? 0 : 1;
        SegRow("Кнопка запуска", &side, {"Слева", "Справа"});
        l.left = side == 0;
        ToggleRow("Блок «Что нового»", &l.news);
        ToggleRow("Плашки под названием", &l.pills);
        break;
    }
    default: {
        TextRow("Название", &l.title1, 60);
        TextRow("Цветная часть", &l.title2, 60);
        TextRow("Строка над ним", &l.tag, 90);
        TextRow("Кнопка запуска", &l.play, 36);
        ImVec2 p = ImGui::GetCursorScreenPos();
        if (PlainButton("Сбросить всё оформление", ImVec2(p.x, p.y + 8), ImVec2(w, 32))) { g_look = Look(); g_picPath.clear(); LookChanged(); }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 44));
        ImGui::Dummy(ImVec2(1, 1));
    }
    }
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor(3);
}
