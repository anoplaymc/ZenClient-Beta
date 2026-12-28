// A tree of objects for modes_test.cpp: enough of the engine to move the exits and the things of the level into another house.
// Included right after the imitation of the runtime. Positions only: the parents are neither turned nor scaled.
static Obj g_cam, g_exitSc;
static std::vector<Obj*> g_sceneAll;          // what is switched on
static bool g_batchWorks = true;              // the engine draws the parts of joined meshes where it is asked to
static bool OnTree(Obj* o) { for (; o; o = o->parent) if (!o->active) return false; return true; }
static void Tree(Obj* o, std::vector<Obj*>& v) { v.push_back(o); for (Obj* k : o->kids) Tree(k, v); }
static void MoveTree(Obj* o, V3 d) { o->pos = o->pos + d; for (Obj* k : o->kids) MoveTree(k, d); }
static void SetParentOf(Il2CppObject* t, Il2CppObject* np, bool stays) {
    Obj *o = Of(t), *n = np ? Of(np) : nullptr; const V3 zero{0, 0, 0}, was = o->parent ? o->parent->pos : zero, now = n ? n->pos : zero;
    if (o->parent) o->parent->kids.erase(std::find(o->parent->kids.begin(), o->parent->kids.end(), o));
    o->parent = n; if (n) n->kids.push_back(o);
    if (!stays) MoveTree(o, now - was);
}
static void ScaleOf(Il2CppObject*, V3* v) { *v = V3{1, 1, 1}; }
static void SetScaleOf(Il2CppObject*, V3*) {}
static bool Joined(Il2CppObject* o) { return Of(o)->joined; }
static void BatchTo(Il2CppObject* o, Il2CppObject* root) { if (g_batchWorks) Of(o)->seen = Of(o)->seen + Of(root)->pos; }
static void DrawSet(Il2CppObject* o, bool on) { Of(o)->drawn = on; }
static bool DrawGet(Il2CppObject* o) { return Of(o)->drawn; }
static void LightRangeOf(Il2CppObject*, float) {}
void* il2::ResolveICall(const char* n) {
    static const std::pair<const char*, void*> all[] = {{"Light::set_range", (void*)&LightRangeOf}, {"Transform::SetParent", (void*)&SetParentOf}, {"get_lossyScale", (void*)&ScaleOf}, {"set_localScale", (void*)&SetScaleOf},
        {"set_staticBatchRoot", (void*)&BatchTo}, {"get_isPartOfStaticBatch", (void*)&Joined}, {"Renderer::set_enabled", (void*)&DrawSet}, {"Renderer::get_enabled", (void*)&DrawGet}};
    for (auto& a : all) if (strstr(n, a.first)) return a.second;
    return nullptr;
}
