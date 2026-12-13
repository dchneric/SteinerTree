// GLSL sources (OpenGL 3.3 core).
#pragma once

namespace shaders {

extern const char* kFullscreenVS;   // one triangle covering the viewport
extern const char* kBackgroundFS;   // gradient backdrops for the Steiner views
extern const char* kShapeVS;        // instanced screen-space capsules (lines and dots)
extern const char* kShapeFS;
extern const char* kMeshVS;         // instanced spheres and cylinders (3D tree)
extern const char* kMeshFS;
// The bubble shaders are compiled as "#version 330 core" + kFilmCommonFS + body.
extern const char* kFilmCommonFS;   // noise, thin-film reflectance, tone mapping
extern const char* kBubbleFS;       // ray-traced thin-film bubble clusters (3D)
extern const char* kBubble2DFS;     // flat bubble clusters seen from above

constexpr int kWavelengths = 24;    // spectral samples in kFilmCommonFS

}  // namespace shaders
