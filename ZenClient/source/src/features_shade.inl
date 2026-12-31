// ZenClient - the game's side of the shaders: the moment between the world and the interface of the game, the camera of
// the frame, and a real sun with shadows (the level itself has none). Included from features.cpp inside its namespace.
namespace sx {
using fb::R;
Il2CppObject* (*camTarget)(Il2CppObject*) = nullptr;
float (*camNear)(Il2CppObject*) = nullptr, (*camFar)(Il2CppObject*) = nullptr;
bool (*camOrtho)(Il2CppObject*) = nullptr;
void (*plugin)(void*, int) = nullptr;                            // calls back on the render thread, in its turn
int (*space)() = nullptr;
int (*qShadows)() = nullptr; void (*qShadowsSet)(int) = nullptr;
float (*qDist)() = nullptr; void (*qDistSet)(float) = nullptr;
int (*qRes)() = nullptr; void (*qResSet)(int) = nullptr;
int (*qCasc)() = nullptr; void (*qCascSet)(int) = nullptr;
int (*castGet)(Il2CppObject*) = nullptr; void (*castSet)(Il2CppObject*, int) = nullptr;
Il2CppObject* (*matOf)(Il2CppObject*) = nullptr; int (*matQueue)(Il2CppObject*) = nullptr;
int (*typeOf)(Il2CppObject*) = nullptr;
void (*strength)(Il2CppObject*, float) = nullptr, (*bias)(Il2CppObject*, float) = nullptr, (*normalBias)(Il2CppObject*, float) = nullptr;
void (*o_Post)(Il2CppObject*, const MethodInfo*) = nullptr;
bool able = false, sunAble = false;

// ---------------------------------------------------------------- the picture
shd::Frame ring[8]; std::atomic<unsigned> ringAt{0};
struct Seen { void* cam[8]; int n = 0; } now, was; int seenFrame = -1;

void WINAPI OnRender(int id) {                                   // render thread
    static LARGE_INTEGER q0{}, qf{};
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!qf.QuadPart) { QueryPerformanceFrequency(&qf); q0 = t; }
    static float before = 0;
    const float time = (float)((double)(t.QuadPart - q0.QuadPart) / qf.QuadPart), dt = time - before;
    before = time;
    OverlayShaders(ring[id & 7], time, dt);
}
// Several cameras can draw one over another: the effects go over the last one. A camera that has just appeared counts too.
bool Last(void* cam) {
    const int f = U::FrameCount();
    if (f != seenFrame) { was = f == seenFrame + 1 ? now : Seen{}; now.n = 0; seenFrame = f; }
    if (now.n < 8) now.cam[now.n++] = cam;
    for (int i = 0; i < was.n; ++i) if (was.cam[i] == cam) return i == was.n - 1;
    return true;
}
constexpr float kUnit = 2.f;                                    // the people and the house of the game are twice as big as in metres
float sunDir[3] = {0, 1, 0}; bool sunNow = false;
void hk_Post(Il2CppObject* cam, const MethodInfo* mi) {
    if (o_Post) o_Post(cam, mi);
    if (!g_cfg.shOn || !g_inGame || !il2::Alive(cam)) return;
    if ((camTarget && il2::Alive(camTarget(cam))) || (camOrtho && camOrtho(cam)) || !Last(cam)) return;
    Il2CppObject* tr = U::TransformOf(cam);
    if (!il2::Alive(tr)) return;
    const unsigned at = ringAt++ & 7;
    shd::Frame& f = ring[at];
    const V3 p = U::Pos(tr), r = U::Right(tr), d = U::Forward(tr), u{d.y * r.z - d.z * r.y, d.z * r.x - d.x * r.z, d.x * r.y - d.y * r.x};
    f.pos[0] = p.x / kUnit; f.pos[1] = p.y / kUnit; f.pos[2] = p.z / kUnit;      // the effects count in metres
    f.right[0] = r.x; f.right[1] = r.y; f.right[2] = r.z;
    f.up[0] = u.x; f.up[1] = u.y; f.up[2] = u.z;
    f.fwd[0] = d.x; f.fwd[1] = d.y; f.fwd[2] = d.z;
    f.tanY = std::tan(std::clamp(U::CamFov(cam), 1.f, 175.f) * 0.5f * 0.01745329f);
    f.nearZ = camNear(cam) / kUnit; f.farZ = camFar(cam) / kUnit;
    memcpy(f.sun, sunDir, sizeof f.sun);
    f.sunOn = sunNow;
    static const bool lin = space && space() == 1;
    f.linear = lin;
    f.ok = f.nearZ > 0.f && f.farZ > f.nearZ;
    plugin(reinterpret_cast<void*>(&OnRender), (int)at);
}

// ---------------------------------------------------------------- the sun
uint32_t goH = 0, lightH = 0; float set[7] = {};
struct Cast { uint32_t h; int was; }; std::vector<Cast> casts;
bool haveQ = false; int q0 = 0, q2 = 0, q3 = 0; float q1 = 0; int scene = -1; float castT = 0, foreignT = 0; bool foreign = false;

void SunOff() {
    if (haveQ) {
        haveQ = false;
        qShadowsSet(q0); qDistSet(q1); qResSet(q2); qCascSet(q3);
        for (auto& e : casts) { Il2CppObject* r = il2::GcGet(e.h); if (il2::Alive(r)) castSet(r, e.was); il2::GcFree(e.h); }
        casts.clear();
        LOG("shaders: the sun is gone");
    }
    if (Il2CppObject* go = il2::GcGet(goH); il2::Alive(go) && fb::destroy) fb::destroy(go, 0.f);
    il2::GcFree(goH); il2::GcFree(lightH); goH = lightH = 0; sunNow = false;
    std::fill(std::begin(set), std::end(set), -999.f);
}
Il2CppObject* Sun() {
    Il2CppObject* l = il2::GcGet(lightH);
    if (il2::Alive(l)) return l;
    il2::GcFree(goH); il2::GcFree(lightH); goH = lightH = 0;
    Il2CppObject* go = il2::New(U::C.GameObject); if (!go) return nullptr;
    fb::createGo(go, il2::Str("ZenClient Sun"));
    if (!il2::Alive(go)) return nullptr;
    l = fb::addComp(go, il2::TypeObject(fb::kLight));
    if (!il2::Alive(l)) return nullptr;
    fb::lightType(l, 1); fb::lightShadows(l, 2);                 // directional, soft shadows
    if (fb::lightRenderMode) fb::lightRenderMode(l, 1);
    if (fb::lightCulling) fb::lightCulling(l, -1);
    if (bias) bias(l, 0.06f);
    if (normalBias) normalBias(l, 0.35f);
    goH = il2::GcNew(go); lightH = il2::GcNew(l);
    std::fill(std::begin(set), std::end(set), -999.f);
    castT = 0.f;
    LOG("shaders: the sun is up");
    return l;
}
// The walls are drawn from inside only: for the light they have to be solid from both sides. Glass lets it through.
void Walls() {
    casts.erase(std::remove_if(casts.begin(), casts.end(), [](const Cast& e) { if (il2::Alive(il2::GcGet(e.h))) return false; il2::GcFree(e.h); return true; }), casts.end());
    Il2CppArray* a = U::FindObjectsOfType(U::C.Renderer);
    int solid = 0, glass = 0;
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* r = (Il2CppObject*)a->items[i];
        if (!il2::Alive(r) || castGet(r) != 1) continue;
        Il2CppObject* m = matOf ? matOf(r) : nullptr;
        const bool clear = il2::Alive(m) && matQueue && matQueue(m) >= 2900;
        casts.push_back({il2::GcNew(r), 1});
        castSet(r, clear ? 0 : 2);
        ++(clear ? glass : solid);
    }
    if (solid + glass) LOG("shaders: %d things are solid for the sun, %d let it through", solid, glass);
}
// "Nightmare" has a moon of its own.
bool OtherSun() {
    Il2CppArray* a = U::FindObjectsOfType(fb::kLight);
    Il2CppObject *mine = il2::GcGet(lightH), *full = il2::GcGet(fb::lightH);
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* l = (Il2CppObject*)a->items[i];
        if (l != mine && l != full && il2::Alive(l) && typeOf(l) == 1 && U::Enabled(l)) return true;
    }
    return false;
}
void Tick(float dt) {
    static bool said = false;
    if (!said && shd::Crashed() && !g_cfg.shOn) { said = true; Toast("Шейдеры выключены: прошлый запуск с ними оборвался. Включить снова: вкладка «Шейдеры»", TK_Warning, TC_Game); }
    const Config& c = g_cfg;
    if (!(c.shOn && c.shSun && c.shSunPower > 0.f && g_inGame && sunAble)) { if (haveQ || goH) SunOff(); return; }
    foreignT -= dt;
    if (foreignT <= 0.f) { foreignT = 5.f; const bool f = OtherSun(); if (f && !foreign) LOG("shaders: the level has its own moon"); foreign = f; }
    if (foreign) { if (haveQ || goH) SunOff(); return; }
    Il2CppObject* l = Sun(); if (!l) return;
    const int q = std::clamp(c.shQuality, 0, 2);
    if (!haveQ) { q0 = qShadows(); q1 = qDist(); q2 = qRes(); q3 = qCasc(); haveQ = true; LOG("shaders: shadows of the game: %d, %.0f m, %d, %d", q0, q1, q2, q3); }
    const float reach = 60.f;                                    // past the end of the shadows the sun would shine through the walls: further than the camera sees (52)
    static const int res[3] = {1, 2, 3}, casc[3] = {2, 2, 4};
    if (qShadows() != 2) qShadowsSet(2);
    if (std::fabs(qDist() - reach) > 0.1f) qDistSet(reach);
    if (qRes() != res[q]) qResSet(res[q]);
    if (qCasc() != casc[q]) qCascSet(casc[q]);
    const float want[7] = {c.shSunTurn, c.shSunHigh, c.shSunPower, c.shSunCol[0], c.shSunCol[1], c.shSunCol[2], c.shSunDark};
    if (memcmp(want, set, sizeof set)) {
        memcpy(set, want, sizeof set);
        const float t = want[0] * 0.01745329f, h = want[1] * 0.01745329f;
        Quat rot{std::cos(t / 2) * std::sin(h / 2), std::sin(t / 2) * std::cos(h / 2), -std::sin(t / 2) * std::sin(h / 2), std::cos(t / 2) * std::cos(h / 2)};
        fb::trSetRot(U::TransformOf(l), &rot);
        sunDir[0] = -std::cos(h) * std::sin(t); sunDir[1] = std::sin(h); sunDir[2] = -std::cos(h) * std::cos(t);
        Color col{want[3], want[4], want[5], 1.f};
        fb::lightColor(l, &col); fb::lightIntensity(l, want[2]);
        if (strength) strength(l, want[6]);
    }
    sunNow = true;
    castT -= dt;
    const int sc = U::ActiveSceneIndex();
    if (castT <= 0.f || sc != scene) { scene = sc; castT = 12.f; Walls(); }
}

void Init() {
    R(camTarget, "UnityEngine.Camera::get_targetTexture()");
    R(camNear, "UnityEngine.Camera::get_nearClipPlane()"); R(camFar, "UnityEngine.Camera::get_farClipPlane()"); R(camOrtho, "UnityEngine.Camera::get_orthographic()");
    R(plugin, "UnityEngine.GL::GLIssuePluginEvent(System.IntPtr,System.Int32)");
    R(space, "UnityEngine.QualitySettings::get_activeColorSpace()");
    R(qShadows, "UnityEngine.QualitySettings::get_shadows()"); R(qShadowsSet, "UnityEngine.QualitySettings::set_shadows(UnityEngine.ShadowQuality)");
    R(qDist, "UnityEngine.QualitySettings::get_shadowDistance()"); R(qDistSet, "UnityEngine.QualitySettings::set_shadowDistance(System.Single)");
    R(qRes, "UnityEngine.QualitySettings::get_shadowResolution()"); R(qResSet, "UnityEngine.QualitySettings::set_shadowResolution(UnityEngine.ShadowResolution)");
    R(qCasc, "UnityEngine.QualitySettings::get_shadowCascades()"); R(qCascSet, "UnityEngine.QualitySettings::set_shadowCascades(System.Int32)");
    R(castGet, "UnityEngine.Renderer::get_shadowCastingMode()"); R(castSet, "UnityEngine.Renderer::set_shadowCastingMode(UnityEngine.Rendering.ShadowCastingMode)");
    R(matOf, "UnityEngine.Renderer::GetSharedMaterial()"); R(matQueue, "UnityEngine.Material::get_renderQueue()");
    R(typeOf, "UnityEngine.Light::get_type()"); R(strength, "UnityEngine.Light::set_shadowStrength(System.Single)");
    R(bias, "UnityEngine.Light::set_shadowBias(System.Single)"); R(normalBias, "UnityEngine.Light::set_shadowNormalBias(System.Single)");
    sunAble = fb::createGo && fb::addComp && fb::lightType && fb::lightShadows && fb::lightColor && fb::lightIntensity && fb::trSetRot && fb::kLight && U::C.GameObject && U::C.Renderer &&
              qShadows && qShadowsSet && qDist && qDistSet && qRes && qResSet && qCasc && qCascSet && castGet && castSet && typeOf;
    if (camNear && camFar && plugin) able = Hook(il2::Fn(U::C.Camera, "FireOnPostRender", 1), reinterpret_cast<void*>(&hk_Post), &o_Post);
    LOG("shaders: picture=%d (near=%d far=%d event=%d) sun=%d", able, camNear != nullptr, camFar != nullptr, plugin != nullptr, sunAble);
}
} // namespace sx
