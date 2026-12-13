// All OpenGL drawing: backdrops, instanced 2D shapes, instanced 3D meshes,
// the ray-traced bubble pass and the history chart.
#pragma once

#include "core/Vec.h"
#include "gl/Program.h"

#include <string>
#include <vector>

class SteinerSolver;
class BubbleCluster;

// World (x, y) -> pixels for the 2D view (y down).
struct Map2D {
    double scale = 1, ox = 0, oy = 0;
    void ToScreen(const V3& p, float& x, float& y) const {
        x = (float)(ox + p.x * scale);
        y = (float)(oy - p.y * scale);
    }
    V3 ToWorld(double x, double y) const { return V3((x - ox) / scale, (oy - y) / scale, 0); }
};

struct BubbleLook {
    float thickness = 480;    // nm
    float drainage = 0.55f;   // 0..1: how thin the film gets at the top
    float exposure = 1.0f;
    float border = 0.02f;     // Plateau border width, fraction of the bubble radius (0 = off)
    int env = 0;              // 0 studio, 1 park, 2 sunset
    int spp = 1;              // samples per pixel: 1, 2 or 4
    float scale = 1.0f;       // render resolution relative to the window (upscaled smoothly)
};

class Renderer {
public:
    bool Init(std::string& error);

    // Frame structure. Begin3D renders into a multisampled offscreen buffer
    // with depth; End3D resolves it to the window.
    void BeginWindow(int w, int h);
    void Begin3D(int w, int h);
    void End3D();
    void Background(int mode);   // 0: 2D plate, 1: 3D backdrop

    // Scenes.
    void DrawSteiner2D(const SteinerSolver& s, const Map2D& m, bool showMst, bool showSteiner, int hover, float time);
    void DrawSteiner3D(const SteinerSolver& s, const OrbitCamera& cam, bool showMst, bool showSteiner);
    void DrawBubbles(const BubbleCluster& c, const OrbitCamera& cam, const BubbleLook& look, float time, float swirlT);
    void DrawBubbles2D(const BubbleCluster& c, const Map2D& m, const BubbleLook& look, float time, float swirlT, int hover);
    void DrawChart(const std::vector<float>& data, float ref, float x, float y, float w, float h, float time);

    // Instanced screen-space shapes (pixels, y down); flushed by FlushShapes.
    void Line(float x0, float y0, float x1, float y1, float radius, float glow, int style, float extra, float r, float g,
              float b, float a);
    void Dot(float x, float y, float radius, float glow, int style, float r, float g, float b, float a);
    void Rect(float x0, float y0, float x1, float y1, float corner, float r, float g, float b, float a);
    void FlushShapes(float time);

private:
    struct ShapeInst { float seg[4], param[4], color[4]; };
    struct MeshInst { float a[4], b[4], c[4]; };

    void Sphere(const V3& c, float radius, float r, float g, float b, float emit);
    void Cylinder(const V3& a, const V3& b, float radius, float r, float g, float bl, float emit);
    void FlushMeshes(const OrbitCamera& cam);
    void EnsureMsaa(int w, int h);

    Program bg_, shape_, mesh_, bubble_, bubble2_;
    GLuint shapeVao_ = 0, quadVbo_ = 0, shapeInstVbo_ = 0;
    GLuint sphereVao_ = 0, sphereVbo_ = 0, sphereIbo_ = 0, sphereInstVbo_ = 0;
    GLuint cylVao_ = 0, cylVbo_ = 0, cylIbo_ = 0, cylInstVbo_ = 0;
    int sphereIndexCount_ = 0, cylIndexCount_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0;
    GLuint lowFbo_ = 0, lowColor_ = 0;
    int lowW_ = 0, lowH_ = 0;
    int msW_ = 0, msH_ = 0, samples_ = 4;
    int w_ = 1, h_ = 1;
    std::vector<ShapeInst> shapes_;
    std::vector<MeshInst> spheres_, cyls_;
    std::vector<float> wl_;   // per-wavelength RGB weights for the thin-film shader
};
