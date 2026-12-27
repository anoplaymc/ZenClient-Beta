// ZenClient - looks for Granny: own characters built in code and models loaded from OBJ files.
// No game or UI code here: the game side is features_models.inl, the menu is ui_models.inl.
//
// Everything lives in the bind space of Granny's skeleton in even units: T-pose, Z up, the face looks at -Y, her left
// arm is at -X, the floor is z = 0, she is about 226 units tall (the game shows one unit as 0.02).
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace models {

inline constexpr int kBones = 39;
struct Bone { const char* name; int parent; float bind[12]; };      // bind: rows of the 3x4 matrix "model -> bone"
extern const Bone kBone[kBones];                                    // in the order of the game's own mesh

struct Vert { float p[3], n[3], uv[2], w[4]; int b[4]; };
struct Model {
    std::string key, name;
    std::vector<Vert> v;
    std::vector<int> idx;                 // front faces: cross(b - a, c - a) points outside, as in the game's meshes
    int tw = 0, th = 0;
    std::vector<uint32_t> tex;            // RGBA bytes, the first row is v = 0
};
using Ptr = std::shared_ptr<const Model>;

// ---- the list for the menu
struct Entry { std::string key, name, desc; };                      // key: Config::grannyModel
inline constexpr const char* kGrandpa = "grandpa";                  // the game's own model, nothing to build here
const std::vector<Entry>& Builtin();                                // own characters (without Grandpa)
std::string Folder();                                               // ...\ZenClient\configs\models\  (updates keep it)
std::vector<Entry> Files();                                         // OBJ files there: "file:cat.obj", "file:cat\\cat.obj"

// ---- getting a model; any thread
enum State { MS_None, MS_Loading, MS_Ready, MS_Failed };
// Characters are ready at once, files are read in the background: ask again while it says MS_Loading.
// turn: 0..3 quarter turns, up: 0 Y is up, 1 Z is up (files only).
State Get(const std::string& key, int turn, int up, Ptr& out, std::string* err = nullptr);
void Forget();                                                      // files may have changed: read them again
bool Known(const std::string& key);                                 // a key the settings may hold

bool LoadObj(const std::wstring& path, int turn, int up, Model& out, std::string& err);
void BuildCharacter(int i, Model& out);

// The game's Grandpa on Granny's skeleton. names, binds: the bones of his mesh with their bind matrices (rows of 3x4).
// For every one of them: the bone of Granny that moves it and the new bind matrix. False: it is another skeleton.
bool FitGrandpa(const std::vector<std::string>& names, const std::vector<std::array<float, 12>>& binds, std::vector<int>& bone, std::vector<std::array<float, 12>>& out);

// ---- picture for the menu
using Pose = float[kBones][12];
void IdlePose(float t, Pose& out);                                  // standing, arms down; t in seconds
void WalkPose(float t, Pose& out);
struct View { float yaw = 0.35f, pitch = 0.08f, zoom = 1.f; float z0 = -4.f, z1 = 238.f; };
// RGBA with transparent background, w x h, top row first.
void Render(const Model& m, const Pose& pose, const View& view, int w, int h, std::vector<uint32_t>& out);

} // namespace models
