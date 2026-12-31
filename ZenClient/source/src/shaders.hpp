// ZenClient - "Шейдеры": light, air and colour over the picture of the game. The camera's picture and its depth are taken
// after the world is drawn and before the interface of the game, everything is worked out here and written back.
#pragma once
#include <atomic>
#include <string>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;
struct Config;

namespace shd {

// The camera of one frame, filled on the main thread.
struct Frame {
    float pos[3] = {}, right[3] = {1, 0, 0}, up[3] = {0, 1, 0}, fwd[3] = {0, 0, 1};
    float tanY = 0.6f, nearZ = 0.01f, farZ = 60.f;    // tan of half the vertical angle
    float sun[3] = {0, 1, 0};                         // towards the sun
    bool sunOn = false, linear = false;               // linear: the project works in linear colours
    bool ok = false;                                  // false: only the picture is known, no camera and depth
};

enum State { SS_Off = 0, SS_Wait, SS_Full, SS_Flat, SS_Failed };     // Flat: works without the depth

void Prepare(const std::string& dir);                 // reads the mark of a crash, compiles in the background
bool Crashed();                                       // the last start ended while the shaders were being switched on
void Retry();                                         // after a failure: once more
void Alive();                                         // the game closes normally
State Now();
float Cost();                                         // milliseconds of the video card, 0 = not known yet
int Presets();
const char* PresetName(int i);
void PresetSet(int i, Config& c);                     // only the look, not "on" and the quality
int PresetIs(const Config& c);                        // -1: own settings

// Render thread. Draws over the render target that is bound now, or over the given one. false: nothing was changed.
bool Run(ID3D11DeviceContext* ctx, const Frame& f, const Config& c, float time, float dt, ID3D11RenderTargetView* to = nullptr);
void Shutdown();
extern std::string g_error;                           // of the compiler (tests)

} // namespace shd
