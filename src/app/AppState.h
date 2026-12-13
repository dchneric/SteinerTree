// Everything the control panel edits.
#pragma once

#include "render/Renderer.h"

enum Mode { kSteiner2D = 0, kSteiner3D = 1, kBubbles = 2, kBubbles2D = 3 };
inline bool IsBubbleMode(int mode) { return mode == kBubbles || mode == kBubbles2D; }

// Bubble render resolution choices (fraction of the window size).
constexpr float kResolutionScales[] = {1.0f, 0.75f, 0.5f, 0.35f};

struct AppState {
    int mode = kSteiner2D;
    bool paused = false;
    bool autoRotate = true;

    // Steiner tree modes (2D and 3D keep their own layout and point count).
    int layout2 = 0, layout3 = 0;
    float count2 = 30, count3 = 20;
    float speed = 3;          // relaxation sweeps per frame
    bool search = true;       // topology search once the tree is stable
    float trials = 3;         // search attempts per frame
    bool showMst = true, showSteiner = true;

    // Bubbles (3D and 2D keep their own count).
    int preset = 0;
    float bubbles = 7, bubbles2 = 14;
    float cohesion = 1.0f;
    float drift = 0.3f;
    float swirl = 1.0f;
    int quality = 0;          // 0: 1 sample, 1: 2 samples, 2: 4 samples per pixel
    int resolution = 1;       // index into kResolutionScales
    BubbleLook look;
};
