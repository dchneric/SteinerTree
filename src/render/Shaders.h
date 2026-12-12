// GLSL sources (OpenGL 3.3 core).
#pragma once

namespace shaders {

extern const char* kFullscreenVS;   // one triangle covering the viewport
extern const char* kBackgroundFS;   // gradient backdrops for the Steiner views
extern const char* kShapeVS;        // instanced screen-space capsules (lines and dots)
extern const char* kShapeFS;
extern const char* kMeshVS;         // instanced spheres and cylinders (3D tree)
extern const char* kMeshFS;
extern const char* kBubbleFS;       // ray-traced thin-film bubble clusters

constexpr int kWavelengths = 24;    // spectral samples in kBubbleFS

}  // namespace shaders
