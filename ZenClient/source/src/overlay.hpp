#pragma once
namespace shd { struct Frame; }
void OverlayShaders(const shd::Frame& f, float time, float dt);      // render thread, between the world and the interface of the game
bool OverlayInit();   // hooks IDXGISwapChain::Present/Present1/ResizeBuffers
