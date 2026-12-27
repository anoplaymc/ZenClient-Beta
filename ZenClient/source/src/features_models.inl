// ZenClient - another look for Granny (the models: models.hpp).
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
//
// Her own objects stay as they are: next to her skinned mesh a second one is put, moved by the same bones, and the engine
// is told not to draw the original (Renderer.forceRenderingOff, a switch the game itself never uses). Taking the look off
// removes the second mesh and turns the switch back. The AI, the animations and the colliders are not touched.
namespace mdl {
struct Wish { std::string key; int turn = 0, up = 0; float bright = 1; };
Wish wish;
struct Skin { uint32_t orig = 0, go = 0, smr = 0, mat = 0; std::vector<uint32_t> hidden; bool on = true; float base[4] = {1, 1, 1, 1}, bright = -1; };
std::vector<Skin> skins;
struct Asset { std::string id; uint32_t mesh = 0, tex = 0, mat = 0; std::vector<int> bone; } asset;       // bone: Granny's bone of every bone of the mesh
std::string failed, why;                // the look that could not be made, and the reason
bool ready = false;
float timer = 0;

void *k_Mesh, *k_Material, *k_Texture2D, *k_V3, *k_V2, *k_Color32, *k_M44, *k_Int, *k_Float;
const MethodInfo *m_GoNew, *m_AddComponent, *m_SetLayer, *m_SetParent, *m_MeshNew, *m_SetVerts, *m_SetNormals, *m_SetUv, *m_SetTris, *m_SetBounds, *m_GetMesh, *m_SetMesh, *m_GetRoot,
    *m_GetMat, *m_SetMat, *m_REnabled, *m_RSetEnabled, *m_MatNew, *m_MatTex, *m_MatColor, *m_MatSetColor, *m_TexNew, *m_TexPixels, *m_TexApply, *m_Destroy, *m_Clone, *m_Flags;
Il2CppArray* (*i_GetBones)(Il2CppObject*);
void (*i_SetBones)(Il2CppObject*, Il2CppArray*);
void (*i_SetRoot)(Il2CppObject*, Il2CppObject*);
void (*i_SetOffscreen)(Il2CppObject*, bool);
void (*i_ForceOff)(Il2CppObject*, bool);
void (*i_SetWeights)(Il2CppObject*, Il2CppArray*);
void (*i_SetBinds)(Il2CppObject*, Il2CppArray*);
Il2CppArray* (*i_GetBinds)(Il2CppObject*);

Il2CppObject* Call(const MethodInfo* m, Il2CppObject* o, void* a0 = nullptr, void* a1 = nullptr, bool* ok = nullptr) { void* a[2] = {a0, a1}; return il2::Invoke(m, o, a, ok); }
Il2CppObject* Obj(uint32_t h) { Il2CppObject* o = il2::GcGet(h); return il2::Alive(o) ? o : nullptr; }
void Drop(uint32_t& h) { il2::GcFree(h); h = 0; }
void Kill(uint32_t& h) { if (Il2CppObject* o = Obj(h)) Call(m_Destroy, nullptr, o); Drop(h); }
void Keep(Il2CppObject* o) { int f = 32; Call(m_Flags, o, &f); }           // HideFlags.DontUnloadUnusedAsset
template <typename T> T* Data(Il2CppArray* a) { return reinterpret_cast<T*>(a->items); }
// Matrix4x4 keeps columns
void Put44(float* to, const float* rows) { for (int c = 0; c < 4; ++c) { for (int r = 0; r < 3; ++r) to[c * 4 + r] = rows[r * 4 + c]; to[c * 4 + 3] = c == 3 ? 1.f : 0.f; } }
Il2CppArray* BonesOf(Il2CppObject* smr, int n) {
    Il2CppArray* b = i_GetBones(smr);
    if (il2::ArrayLen(b) != n) return nullptr;
    for (int i = 0; i < n; ++i) if (!il2::Alive((Il2CppObject*)b->items[i])) return nullptr;
    return b;
}

void FreeAsset() { Kill(asset.mesh); Kill(asset.tex); Kill(asset.mat); asset = Asset(); }
void Undress(Skin& s) {
    for (uint32_t& h : s.hidden) { if (Il2CppObject* r = Obj(h)) i_ForceOff(r, false); Drop(h); }
    if (Il2CppObject* o = Obj(s.orig)) i_ForceOff(o, false);
    Kill(s.go); Kill(s.mat); Drop(s.smr); Drop(s.orig);
}
void UndressAll() { for (auto& s : skins) Undress(s); skins.clear(); }

// The engine objects of a model of ours.
bool Upload(const models::Model& m) {
    int n = (int)m.v.size(), ni = (int)m.idx.size();
    bool ok = true;
    Il2CppObject* mesh = il2::New(k_Mesh);
    Call(m_MeshNew, mesh, nullptr, nullptr, &ok);
    if (!ok || !il2::Alive(mesh)) return false;
    asset.mesh = il2::GcNew(mesh);
    Il2CppArray *p = il2::NewArray(k_V3, n), *nr = il2::NewArray(k_V3, n), *uv = il2::NewArray(k_V2, n), *tri = il2::NewArray(k_Int, ni), *w = il2::NewArray(k_Float, (size_t)n * 8), *b = il2::NewArray(k_M44, models::kBones);
    if (!p || !nr || !uv || !tri || !w || !b) return false;
    struct BoneWeight { float w[4]; int b[4]; };
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < n; ++i) {
        const models::Vert& v = m.v[i];
        memcpy(Data<float>(p) + i * 3, v.p, 12); memcpy(Data<float>(nr) + i * 3, v.n, 12); memcpy(Data<float>(uv) + i * 2, v.uv, 8);
        BoneWeight& q = Data<BoneWeight>(w)[i];
        memcpy(q.w, v.w, 16); memcpy(q.b, v.b, 16);
        for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v.p[k]); hi[k] = std::max(hi[k], v.p[k]); }
    }
    memcpy(Data<int>(tri), m.idx.data(), (size_t)ni * 4);
    for (int i = 0; i < models::kBones; ++i) Put44(Data<float>(b) + i * 16, models::kBone[i].bind);
    // the class BoneWeight is not in this game; the engine only looks at the length and the bytes of the array
    w->max_length = n;
    Call(m_SetVerts, mesh, p, nullptr, &ok); if (!ok) return false;
    Call(m_SetNormals, mesh, nr, nullptr, &ok); if (!ok) return false;
    Call(m_SetUv, mesh, uv, nullptr, &ok); if (!ok) return false;
    i_SetWeights(mesh, w);
    i_SetBinds(mesh, b);
    Call(m_SetTris, mesh, tri, nullptr, &ok); if (!ok) return false;
    U::Bounds bounds{{(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2}, {(hi[0] - lo[0]) / 2, (hi[1] - lo[1]) / 2, (hi[2] - lo[2]) / 2}};
    Call(m_SetBounds, mesh, &bounds);
    Keep(mesh);

    Il2CppObject* tex = il2::New(k_Texture2D);
    int tw = m.tw, th = m.th, fmt = 4;                 // RGBA32
    bool mips = tw >= 64 && th >= 64, no = true;
    void* a[4] = {&tw, &th, &fmt, &mips};
    il2::Invoke(m_TexNew, tex, a, &ok);
    if (!ok || !il2::Alive(tex)) return false;
    asset.tex = il2::GcNew(tex);
    Il2CppArray* px = il2::NewArray(k_Color32, m.tex.size());
    if (!px) return false;
    memcpy(Data<uint32_t>(px), m.tex.data(), m.tex.size() * 4);
    Call(m_TexPixels, tex, px, nullptr, &ok); if (!ok) return false;
    Call(m_TexApply, tex, &mips, &no, &ok); if (!ok) return false;
    Keep(tex);
    asset.bone.resize(models::kBones);
    for (int i = 0; i < models::kBones; ++i) asset.bone[i] = i;
    return true;
}
// Grandpa of this level, also while he is not taking part.
bool TakeGrandpa(Il2CppObject* near_) {
    Il2CppObject* t = U::TransformOf(near_);
    for (int i = 0; i < 40; ++i) { Il2CppObject* p = U::Parent(t); if (!il2::Alive(p)) break; t = p; }
    Il2CppArray* all = U::ComponentsIn(U::GameObjectOf(t), U::C.SkinnedMeshRenderer, true, true);
    for (int i = 0; i < il2::ArrayLen(all); ++i) {
        Il2CppObject *r = (Il2CppObject*)all->items[i], *mesh = Call(m_GetMesh, r), *mat = il2::Alive(mesh) ? Call(m_GetMat, r) : nullptr;
        if (!il2::Alive(mat) || U::Name(mesh).rfind("Grandpa", 0) != 0) continue;
        Il2CppArray *binds = i_GetBinds(mesh), *bones = BonesOf(r, il2::ArrayLen(binds));
        int n = il2::ArrayLen(bones);
        if (n < 20 || n > 80) continue;
        std::vector<std::string> names(n);
        std::vector<std::array<float, 12>> rows(n), out;
        for (int j = 0; j < n; ++j) { names[j] = U::Name((Il2CppObject*)bones->items[j]); const float* c = Data<float>(binds) + j * 16; for (int k = 0; k < 12; ++k) rows[j][k] = c[k % 4 * 4 + k / 4]; }
        if (!models::FitGrandpa(names, rows, asset.bone, out)) continue;
        Il2CppObject* copy = Call(m_Clone, nullptr, mesh);
        if (!il2::Alive(copy)) continue;
        asset.mesh = il2::GcNew(copy);
        Il2CppArray* b = il2::NewArray(k_M44, n);
        for (int j = 0; j < n; ++j) Put44(Data<float>(b) + j * 16, out[j].data());
        i_SetBinds(copy, b);
        Keep(copy);
        Il2CppObject* m = il2::New(k_Material);
        bool ok = true;
        Call(m_MatNew, m, mat, nullptr, &ok);
        if (!ok || !il2::Alive(m)) continue;
        asset.mat = il2::GcNew(m);
        Keep(m);
        return true;
    }
    return false;
}

// Granny's own mesh on Granny's own skeleton; not her ghost and not the golden statue.
Il2CppArray* IsGranny(Il2CppObject* r) {
    Il2CppObject* mesh = Call(m_GetMesh, r);
    if (!il2::Alive(mesh) || U::Name(mesh).rfind("Granny", 0) != 0) return nullptr;
    Il2CppArray* b = BonesOf(r, models::kBones);
    if (!b) return nullptr;
    for (int i = 0; i < models::kBones; ++i) if (U::Name((Il2CppObject*)b->items[i]) != models::kBone[i].name) return nullptr;
    Il2CppObject* t = U::TransformOf(r);
    for (int i = 0; i < 40 && il2::Alive(t); ++i, t = U::Parent(t)) { std::string n = U::Name(t); if (n.find("Spectral") != std::string::npos || n.find("Golden") != std::string::npos) return nullptr; }
    return b;
}
bool Dress(Il2CppObject* r, Il2CppArray* bones) {
    Il2CppObject *mesh = Obj(asset.mesh), *own = Call(m_GetMat, r), *from = asset.mat ? Obj(asset.mat) : own, *parent = U::Parent(U::TransformOf(r));
    if (!mesh || !il2::Alive(from) || !il2::Alive(parent)) return false;
    bool ok = true;
    Skin s;
    Il2CppObject* go = il2::New(U::C.GameObject);
    Call(m_GoNew, go, il2::Str("ZenModel"), nullptr, &ok);
    if (!ok || !il2::Alive(go)) return false;
    s.go = il2::GcNew(go);
    auto fail = [&] { Undress(s); return false; };
    int layer = U::Layer(U::GameObjectOf(r));
    bool stay = false, yes = true;
    Call(m_SetLayer, go, &layer);
    Call(m_SetParent, U::TransformOf(go), parent, &stay, &ok); if (!ok) return fail();
    Il2CppObject* smr = Call(m_AddComponent, go, il2::TypeObject(U::C.SkinnedMeshRenderer), nullptr, &ok);
    if (!ok || !il2::Alive(smr)) return fail();
    s.smr = il2::GcNew(smr);
    Il2CppObject* mat = il2::New(k_Material);
    Call(m_MatNew, mat, from, nullptr, &ok); if (!ok || !il2::Alive(mat)) return fail();
    s.mat = il2::GcNew(mat);
    if (Il2CppObject* c = Call(m_MatColor, mat)) memcpy(s.base, il2::Unbox(c), sizeof s.base);
    if (Il2CppObject* tex = Obj(asset.tex)) { Call(m_MatTex, mat, tex, nullptr, &ok); if (!ok) return fail(); }
    Il2CppArray* to = il2::NewArray(U::C.Transform, asset.bone.size());
    if (!to) return fail();
    for (size_t i = 0; i < asset.bone.size(); ++i) to->items[i] = bones->items[asset.bone[i]];
    Call(m_SetMesh, smr, mesh, nullptr, &ok); if (!ok) return fail();
    i_SetBones(smr, to);
    Il2CppObject* root = Call(m_GetRoot, r);
    if (il2::Alive(root)) i_SetRoot(smr, root);
    i_SetOffscreen(smr, true);                          // the box around her follows the new shape
    Call(m_SetMat, smr, mat, nullptr, &ok); if (!ok) return fail();
    Call(m_RSetEnabled, smr, &yes);

    // what belongs to her old look: the head's own parts (eyes, hair, teeth, hats) and the feet
    s.orig = il2::GcNew(r);
    Il2CppArray* all = U::ComponentsIn(U::GameObjectOf(parent), U::C.Renderer, true, true);
    for (int i = 0; i < il2::ArrayLen(all) && s.hidden.size() < 64; ++i) {
        Il2CppObject* o = (Il2CppObject*)all->items[i];
        if (o == r || o == smr || !il2::Alive(o)) continue;
        std::string name = U::Name(o);
        bool part = name == "GrannyLleg2" || name == "GrannyRleg2";
        Il2CppObject* t = U::TransformOf(o);
        for (int k = 0; k < 12 && !part && il2::Alive(t) && t != parent; ++k, t = U::Parent(t)) part = U::Name(t) == "Bip01 Head";
        if (!part) continue;
        i_ForceOff(o, true);
        s.hidden.push_back(il2::GcNew(o));
    }
    i_ForceOff(r, true);
    skins.push_back(std::move(s));
    return true;
}

void Say(int state, const std::string& text) {
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    g_snap.modelState = state; g_snap.modelText = text; g_snap.modelCount = (int)skins.size();
}
void Set(const Wish& w) {
    bool other = w.key != wish.key || w.turn != wish.turn || w.up != wish.up;
    wish = w;
    if (other) { timer = 0; failed.clear(); }
}
void Retry() { failed.clear(); asset.id.clear(); timer = 0; }     // the files were read again
bool Mine(Il2CppObject* r) { for (auto& s : skins) if (Obj(s.smr) == r || Obj(s.orig) == r) return true; return false; }

void Tick(float dt) {
    if (!ready) return;
    // follow what the game does with the original: shown, hidden, gone with the level
    for (size_t i = 0; i < skins.size();) {
        Skin& s = skins[i];
        Il2CppObject *r = Obj(s.orig), *smr = Obj(s.smr);
        if (!r || !smr) { Undress(s); skins.erase(skins.begin() + i); continue; }
        Il2CppObject* e = Call(m_REnabled, r);
        bool on = e && *(bool*)il2::Unbox(e) && U::ActiveSelf(U::GameObjectOf(r));
        if (on != s.on) { Call(m_RSetEnabled, smr, &on); s.on = on; }
        if (s.bright != wish.bright) if (Il2CppObject* m = Obj(s.mat)) {
            float k = wish.bright * (asset.mat ? 1.f : 1.35f), c[4] = {s.base[0] * k, s.base[1] * k, s.base[2] * k, s.base[3]};
            Call(m_MatSetColor, m, c);
            s.bright = wish.bright;
        }
        ++i;
    }
    if ((timer -= dt) > 0) return;
    timer = 0.25f;
    if (wish.key.empty()) {
        if (!skins.empty() || !asset.id.empty()) { UndressAll(); FreeAsset(); LOG("models: off"); }
        Say(0, "");
        return;
    }
    const std::string id = wish.key + "|" + std::to_string(wish.turn) + std::to_string(wish.up);
    if (failed == id) { Say(3, why); return; }
    auto give = [&](const std::string& t) { UndressAll(); FreeAsset(); failed = id; why = t; LOG("models: %s failed: %s", id.c_str(), t.c_str()); Say(3, t); };
    bool grandpa = wish.key == models::kGrandpa;
    models::Ptr m;
    if (asset.id != id) {
        if (!grandpa) {
            std::string err;
            models::State st = models::Get(wish.key, wish.turn, wish.up, m, &err);
            if (st == models::MS_Loading) { Say(1, ""); return; }
            if (st != models::MS_Ready || !m) { give(err.empty() ? "Модель не найдена" : err); return; }
        }
        UndressAll();
        FreeAsset();
    }
    // anybody to dress?
    struct Found { std::vector<uint32_t> h; ~Found() { for (uint32_t x : h) il2::GcFree(x); } } f;      // handles: the collector does not look into C++ memory
    Il2CppArray* all = U::FindObjectsOfType(U::C.SkinnedMeshRenderer);
    for (int i = 0; i < il2::ArrayLen(all); ++i) {
        Il2CppObject* r = (Il2CppObject*)all->items[i];
        if (!il2::Alive(r) || Mine(r)) continue;
        if (IsGranny(r)) f.h.push_back(il2::GcNew(r));
    }
    if (!f.h.empty() && (asset.id != id || !Obj(asset.mesh) || (asset.tex && !Obj(asset.tex)) || (asset.mat && !Obj(asset.mat)))) {
        UndressAll();
        FreeAsset();
        if (grandpa) {
            if (!TakeGrandpa(il2::GcGet(f.h[0]))) { FreeAsset(); Say(2, "Деда на этом уровне нет: Бабка станет им, когда начнётся забег"); return; }
        } else {
            if (!m) models::Get(wish.key, wish.turn, wish.up, m);
            if (!m) { Say(1, ""); return; }
            if (!Upload(*m)) { give("Игра не приняла эту модель"); return; }
        }
        asset.id = id;
        LOG("models: %s ready, bones %zu", id.c_str(), asset.bone.size());
    }
    for (uint32_t h : f.h) {
        Il2CppObject* r = Obj(h);
        Il2CppArray* b = r ? BonesOf(r, models::kBones) : nullptr;
        if (!b) continue;
        if (!Dress(r, b)) { give("Не удалось надеть модель на Бабку"); return; }
        LOG("models: dressed %s, parts hidden %zu", U::Name(r).c_str(), skins.back().hidden.size());
    }
    Say(skins.empty() ? 2 : 4, "");
}

void Init() {
    const char* CORE = "UnityEngine.CoreModule.dll";
    auto cls = [&](const char* n) { return il2::Class(CORE, "UnityEngine", n); };
    k_Mesh = cls("Mesh"); k_Material = cls("Material"); k_Texture2D = cls("Texture2D"); k_V3 = cls("Vector3"); k_V2 = cls("Vector2"); k_Color32 = cls("Color32"); k_M44 = cls("Matrix4x4");
    k_Int = il2::Class("mscorlib.dll", "System", "Int32"); k_Float = il2::Class("mscorlib.dll", "System", "Single");
    bool ok = k_Mesh && k_Material && k_Texture2D && k_V3 && k_V2 && k_Color32 && k_M44 && k_Int && k_Float;
    auto sig = [&](const MethodInfo*& m, void* k, const char* n, std::initializer_list<const char*> p) { m = k ? il2::MethodSig(k, n, p.begin(), (int)p.size()) : nullptr; if (!m || !m->methodPointer) { LOG("models: no method %s", n); ok = false; } };
    sig(m_GoNew, U::C.GameObject, ".ctor", {"System.String"}); sig(m_AddComponent, U::C.GameObject, "AddComponent", {"System.Type"}); sig(m_SetLayer, U::C.GameObject, "set_layer", {"System.Int32"});
    sig(m_SetParent, U::C.Transform, "SetParent", {"UnityEngine.Transform", "System.Boolean"});
    sig(m_MeshNew, k_Mesh, ".ctor", {}); sig(m_SetVerts, k_Mesh, "set_vertices", {"UnityEngine.Vector3[]"}); sig(m_SetNormals, k_Mesh, "set_normals", {"UnityEngine.Vector3[]"}); sig(m_SetUv, k_Mesh, "set_uv", {"UnityEngine.Vector2[]"});
    sig(m_SetTris, k_Mesh, "set_triangles", {"System.Int32[]"}); sig(m_SetBounds, k_Mesh, "set_bounds", {"UnityEngine.Bounds"});
    sig(m_GetMesh, U::C.SkinnedMeshRenderer, "get_sharedMesh", {}); sig(m_SetMesh, U::C.SkinnedMeshRenderer, "set_sharedMesh", {"UnityEngine.Mesh"}); sig(m_GetRoot, U::C.SkinnedMeshRenderer, "get_rootBone", {});
    sig(m_GetMat, U::C.Renderer, "get_sharedMaterial", {}); sig(m_SetMat, U::C.Renderer, "set_sharedMaterial", {"UnityEngine.Material"}); sig(m_REnabled, U::C.Renderer, "get_enabled", {}); sig(m_RSetEnabled, U::C.Renderer, "set_enabled", {"System.Boolean"});
    sig(m_MatNew, k_Material, ".ctor", {"UnityEngine.Material"}); sig(m_MatTex, k_Material, "set_mainTexture", {"UnityEngine.Texture"}); sig(m_MatColor, k_Material, "get_color", {}); sig(m_MatSetColor, k_Material, "set_color", {"UnityEngine.Color"});
    sig(m_TexNew, k_Texture2D, ".ctor", {"System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean"}); sig(m_TexPixels, k_Texture2D, "SetPixels32", {"UnityEngine.Color32[]"}); sig(m_TexApply, k_Texture2D, "Apply", {"System.Boolean", "System.Boolean"});
    sig(m_Destroy, U::C.Object, "Destroy", {"UnityEngine.Object"}); sig(m_Clone, U::C.Object, "Instantiate", {"UnityEngine.Object"}); sig(m_Flags, U::C.Object, "set_hideFlags", {"UnityEngine.HideFlags"});
    auto icall = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(il2::ResolveICall(n)); ok = ok && f; };
    icall(i_GetBones, "UnityEngine.SkinnedMeshRenderer::get_bones"); icall(i_SetBones, "UnityEngine.SkinnedMeshRenderer::set_bones"); icall(i_SetRoot, "UnityEngine.SkinnedMeshRenderer::set_rootBone");
    icall(i_SetOffscreen, "UnityEngine.SkinnedMeshRenderer::set_updateWhenOffscreen"); icall(i_ForceOff, "UnityEngine.Renderer::set_forceRenderingOff");
    icall(i_SetWeights, "UnityEngine.Mesh::SetBoneWeightsImpl"); icall(i_SetBinds, "UnityEngine.Mesh::set_bindposes"); icall(i_GetBinds, "UnityEngine.Mesh::get_bindposes");
    ready = ok;
    LOG("models: ready=%d", ready);
    if (!ready) Say(3, "Модельки не работают с этой версией игры");
}
} // namespace mdl
