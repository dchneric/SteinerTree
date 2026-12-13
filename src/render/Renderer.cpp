#include "render/Renderer.h"

#include "render/Shaders.h"
#include "sim/BubbleCluster.h"
#include "sim/SteinerSolver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

const float kPi = 3.14159265f;

// CIE 1931 colour matching functions, multi-lobe Gaussian fit (Wyman, Sloan &
// Shirley 2013), converted to linear sRGB.
double G(double x, double mu, double s1, double s2) {
    double t = (x - mu) / (x < mu ? s1 : s2);
    return std::exp(-0.5 * t * t);
}

std::vector<float> SpectralWeights(int n) {
    std::vector<double> rgb(3 * n);
    double sum[3] = {0, 0, 0};
    for (int i = 0; i < n; ++i) {
        double lam = 390.0 + i * (310.0 / (n - 1));
        double X = 1.056 * G(lam, 599.8, 37.9, 31.0) + 0.362 * G(lam, 442.0, 16.0, 26.7) - 0.065 * G(lam, 501.1, 20.4, 26.2);
        double Y = 0.821 * G(lam, 568.8, 46.9, 40.5) + 0.286 * G(lam, 530.9, 16.3, 31.1);
        double Z = 1.217 * G(lam, 437.0, 11.8, 36.0) + 0.681 * G(lam, 459.0, 26.0, 13.8);
        double c[3] = {3.2406 * X - 1.5372 * Y - 0.4986 * Z, -0.9689 * X + 1.8758 * Y + 0.0415 * Z,
                       0.0557 * X - 0.2040 * Y + 1.0570 * Z};
        for (int k = 0; k < 3; ++k) {
            rgb[3 * i + k] = c[k];
            sum[k] += c[k];
        }
    }
    std::vector<float> w(3 * n);
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < 3; ++k) w[3 * i + k] = (float)(rgb[3 * i + k] / sum[k]);   // flat spectrum -> white
    return w;
}

void InstanceAttribs(GLuint vbo, GLuint first, int count, int stride) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (int i = 0; i < count; ++i) {
        glEnableVertexAttribArray(first + i);
        glVertexAttribPointer(first + i, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(intptr_t)(i * 16));
        glVertexAttribDivisor(first + i, 1);
    }
}

}  // namespace

bool Renderer::Init(std::string& error) {
    if (!bg_.Build(shaders::kFullscreenVS, shaders::kBackgroundFS, "background", error)) return false;
    if (!shape_.Build(shaders::kShapeVS, shaders::kShapeFS, "shapes", error)) return false;
    if (!mesh_.Build(shaders::kMeshVS, shaders::kMeshFS, "mesh", error)) return false;
    const std::string head = std::string("#version 330 core\n") + shaders::kFilmCommonFS;
    if (!bubble_.Build(shaders::kFullscreenVS, (head + shaders::kBubbleFS).c_str(), "bubbles", error)) return false;
    if (!bubble2_.Build(shaders::kFullscreenVS, (head + shaders::kBubble2DFS).c_str(), "bubbles 2D", error)) return false;
    wl_ = SpectralWeights(shaders::kWavelengths);

    // Shape quad + per-instance data.
    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenVertexArrays(1, &shapeVao_);
    glBindVertexArray(shapeVao_);
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, nullptr);
    glGenBuffers(1, &shapeInstVbo_);
    InstanceAttribs(shapeInstVbo_, 1, 3, sizeof(ShapeInst));

    // Unit sphere (position = normal).
    {
        const int stacks = 16, slices = 24;
        std::vector<float> v;
        std::vector<unsigned short> idx;
        for (int i = 0; i <= stacks; ++i) {
            float th = kPi * i / stacks;
            for (int j = 0; j <= slices; ++j) {
                float ph = 2 * kPi * j / slices;
                float x = std::sin(th) * std::cos(ph), y = std::cos(th), z = std::sin(th) * std::sin(ph);
                v.insert(v.end(), {x, y, z, x, y, z});
            }
        }
        for (int i = 0; i < stacks; ++i)
            for (int j = 0; j < slices; ++j) {
                unsigned short a = (unsigned short)(i * (slices + 1) + j), b = (unsigned short)(a + slices + 1);
                idx.insert(idx.end(), {a, b, (unsigned short)(a + 1), (unsigned short)(a + 1), b, (unsigned short)(b + 1)});
            }
        sphereIndexCount_ = (int)idx.size();
        glGenVertexArrays(1, &sphereVao_);
        glBindVertexArray(sphereVao_);
        glGenBuffers(1, &sphereVbo_);
        glBindBuffer(GL_ARRAY_BUFFER, sphereVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (const void*)12);
        glGenBuffers(1, &sphereIbo_);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereIbo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned short), idx.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &sphereInstVbo_);
        InstanceAttribs(sphereInstVbo_, 2, 3, sizeof(MeshInst));
    }
    // Unit open cylinder along z from 0 to 1.
    {
        const int slices = 20;
        std::vector<float> v;
        std::vector<unsigned short> idx;
        for (int j = 0; j <= slices; ++j) {
            float ph = 2 * kPi * j / slices, c = std::cos(ph), s = std::sin(ph);
            v.insert(v.end(), {c, s, 0, c, s, 0, c, s, 1, c, s, 0});
        }
        for (int j = 0; j < slices; ++j) {
            unsigned short a = (unsigned short)(2 * j);
            idx.insert(idx.end(), {a, (unsigned short)(a + 2), (unsigned short)(a + 1), (unsigned short)(a + 1),
                                   (unsigned short)(a + 2), (unsigned short)(a + 3)});
        }
        cylIndexCount_ = (int)idx.size();
        glGenVertexArrays(1, &cylVao_);
        glBindVertexArray(cylVao_);
        glGenBuffers(1, &cylVbo_);
        glBindBuffer(GL_ARRAY_BUFFER, cylVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (const void*)12);
        glGenBuffers(1, &cylIbo_);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cylIbo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned short), idx.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &cylInstVbo_);
        InstanceAttribs(cylInstVbo_, 2, 3, sizeof(MeshInst));
    }
    glBindVertexArray(0);
    GLint maxSamples = 4;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    samples_ = std::max(1, std::min(4, (int)maxSamples));
    return true;
}

// --- Frame structure -------------------------------------------------------

void Renderer::BeginWindow(int w, int h) {
    w_ = w;
    h_ = h;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
}

void Renderer::EnsureMsaa(int w, int h) {
    if (msFbo_ && msW_ == w && msH_ == h) return;
    if (!msFbo_) {
        glGenFramebuffers(1, &msFbo_);
        glGenRenderbuffers(1, &msColor_);
        glGenRenderbuffers(1, &msDepth_);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, msColor_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples_, GL_RGBA8, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, msDepth_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples_, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth_);
    msW_ = w;
    msH_ = h;
}

void Renderer::Begin3D(int w, int h) {
    w_ = w;
    h_ = h;
    EnsureMsaa(w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_BLEND);
}

void Renderer::End3D() {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, msW_, msH_, 0, 0, msW_, msH_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glDisable(GL_DEPTH_TEST);
}

void Renderer::Background(int mode) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    bg_.Use();
    bg_.SetVec2("uView", (float)w_, (float)h_);
    bg_.SetInt("uMode", mode);
    gl::DrawFullscreenTriangle();
}

// --- Shapes ----------------------------------------------------------------

void Renderer::Line(float x0, float y0, float x1, float y1, float radius, float glow, int style, float extra, float r,
                    float g, float b, float a) {
    shapes_.push_back({{x0, y0, x1, y1}, {radius, glow, (float)style, extra}, {r, g, b, a}});
}

void Renderer::Dot(float x, float y, float radius, float glow, int style, float r, float g, float b, float a) {
    shapes_.push_back({{x, y, x, y}, {radius, glow, (float)style, 0}, {r, g, b, a}});
}

void Renderer::Rect(float x0, float y0, float x1, float y1, float corner, float r, float g, float b, float a) {
    shapes_.push_back({{x0, y0, x1, y1}, {corner, 0, 4.0f, 0}, {r, g, b, a}});
}

void Renderer::FlushShapes(float time) {
    if (shapes_.empty()) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    shape_.Use();
    shape_.SetVec2("uView", (float)w_, (float)h_);
    shape_.SetFloat("uTime", time);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeInstVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(ShapeInst), shapes_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)shapes_.size());
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    shapes_.clear();
}

// --- Meshes ----------------------------------------------------------------

void Renderer::Sphere(const V3& c, float radius, float r, float g, float b, float emit) {
    spheres_.push_back({{(float)c.x, (float)c.y, (float)c.z, radius}, {0, 0, 0, 0}, {r, g, b, emit}});
}

void Renderer::Cylinder(const V3& a, const V3& b, float radius, float r, float g, float bl, float emit) {
    cyls_.push_back({{(float)a.x, (float)a.y, (float)a.z, radius}, {(float)b.x, (float)b.y, (float)b.z, 1}, {r, g, bl, emit}});
}

void Renderer::FlushMeshes(const OrbitCamera& cam) {
    V3 eye = cam.Eye();
    M4 vp = Mul(Perspective((float)(cam.fovDeg * kPi / 180.0), (float)w_ / h_, 0.05f, 100.0f),
                LookAt(eye, cam.target, V3(0, 1, 0)));
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    mesh_.Use();
    mesh_.SetMat4("uVP", vp.m);
    mesh_.SetVec3("uEye", (float)eye.x, (float)eye.y, (float)eye.z);
    // Faces are wound inconsistently between the two meshes, so cull nothing for cylinders.
    if (!spheres_.empty()) {
        glDisable(GL_CULL_FACE);
        glBindVertexArray(sphereVao_);
        glBindBuffer(GL_ARRAY_BUFFER, sphereInstVbo_);
        glBufferData(GL_ARRAY_BUFFER, spheres_.size() * sizeof(MeshInst), spheres_.data(), GL_STREAM_DRAW);
        glDrawElementsInstanced(GL_TRIANGLES, sphereIndexCount_, GL_UNSIGNED_SHORT, nullptr, (GLsizei)spheres_.size());
    }
    if (!cyls_.empty()) {
        glDisable(GL_CULL_FACE);
        glBindVertexArray(cylVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cylInstVbo_);
        glBufferData(GL_ARRAY_BUFFER, cyls_.size() * sizeof(MeshInst), cyls_.data(), GL_STREAM_DRAW);
        glDrawElementsInstanced(GL_TRIANGLES, cylIndexCount_, GL_UNSIGNED_SHORT, nullptr, (GLsizei)cyls_.size());
    }
    glBindVertexArray(0);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    spheres_.clear();
    cyls_.clear();
}

// --- Scenes ----------------------------------------------------------------

void Renderer::DrawSteiner2D(const SteinerSolver& s, const Map2D& m, bool showMst, bool showSteiner, int hover,
                             float time) {
    const auto& P = s.Positions();
    float x0, y0, x1, y1;
    bool growing = s.GetPhase() == SteinerSolver::Phase::Growing;
    if (showMst && !growing)
        for (auto& e : s.MstEdges()) {
            m.ToScreen(P[e.first], x0, y0);
            m.ToScreen(P[e.second], x1, y1);
            Line(x0, y0, x1, y1, 0.7f, 0, 1, 0, 0.55f, 0.62f, 0.75f, 0.55f);
        }
    std::vector<std::pair<int, int>> E;
    s.Edges(E);
    int k = 0;
    for (auto& e : E) {
        m.ToScreen(P[e.first], x0, y0);
        m.ToScreen(P[e.second], x1, y1);
        Line(x0, y0, x1, y1, 2.0f, 3.5f, 3, 0.137f * (k++), 0.85f, 0.95f, 1.0f, 1.0f);
    }
    if (showSteiner)
        for (int i = s.Terminals(); i < (int)P.size(); ++i) {
            m.ToScreen(P[i], x0, y0);
            Dot(x0, y0, 3.6f, 4.0f, 0, 1.0f, 0.62f, 0.22f, 1.0f);
        }
    for (int i = 0; i < s.Terminals(); ++i) {
        m.ToScreen(P[i], x0, y0);
        if (i == hover) Dot(x0, y0, 9.5f, 5.0f, 0, 1.0f, 0.85f, 0.4f, 0.35f);
        Dot(x0, y0, 6.5f, 2.0f, 2, 0.93f, 0.95f, 1.0f, 1.0f);
    }
    FlushShapes(time);
}

void Renderer::DrawSteiner3D(const SteinerSolver& s, const OrbitCamera& cam, bool showMst, bool showSteiner) {
    // Bounding cube.
    for (int e = 0; e < 12; ++e) {
        int axis = e / 4, a = e % 4;
        double s1 = a & 1 ? 1 : -1, s2 = a & 2 ? 1 : -1;
        V3 p0 = axis == 0 ? V3(-1, s1, s2) : (axis == 1 ? V3(s1, -1, s2) : V3(s1, s2, -1));
        V3 p1 = axis == 0 ? V3(1, s1, s2) : (axis == 1 ? V3(s1, 1, s2) : V3(s1, s2, 1));
        Cylinder(p0, p1, 0.003f, 0.22f, 0.27f, 0.36f, 0.4f);
    }
    const auto& P = s.Positions();
    if (showMst && s.GetPhase() != SteinerSolver::Phase::Growing)
        for (auto& e : s.MstEdges()) Cylinder(P[e.first], P[e.second], 0.0045f, 0.42f, 0.46f, 0.56f, 0.0f);
    std::vector<std::pair<int, int>> E;
    s.Edges(E);
    for (auto& e : E) Cylinder(P[e.first], P[e.second], 0.011f, 0.35f, 0.80f, 1.0f, 0.25f);
    for (int i = 0; i < s.Terminals(); ++i) Sphere(P[i], 0.032f, 0.92f, 0.93f, 0.96f, 0.0f);
    if (showSteiner)
        for (int i = s.Terminals(); i < (int)P.size(); ++i) Sphere(P[i], 0.019f, 1.0f, 0.55f, 0.15f, 0.35f);
    FlushMeshes(cam);
}

void Renderer::DrawBubbles(const BubbleCluster& c, const OrbitCamera& cam, const BubbleLook& look, float time,
                           float swirlT) {
    const auto& B = c.Bubbles();
    float b[16 * 4] = {}, info[16 * 4] = {};
    int n = std::min((int)B.size(), 16);
    for (int i = 0; i < n; ++i) {
        b[4 * i + 0] = (float)B[i].c.x;
        b[4 * i + 1] = (float)B[i].c.y;
        b[4 * i + 2] = (float)B[i].c.z;
        b[4 * i + 3] = (float)B[i].r;
        info[4 * i + 0] = B[i].seed;
        info[4 * i + 1] = B[i].thick;
        info[4 * i + 2] = (float)std::max(0.0, B[i].age - B[i].delay);
    }
    V3 eye = cam.Eye(), r, u, f;
    cam.Basis(r, u, f);
    V3 sun = look.env == 2 ? Normalize(V3(-0.55, 0.07, 0.83)) : Normalize(V3(-0.4, 0.62, 0.68));
    // Optionally trace at a lower resolution into an offscreen buffer, then upscale.
    int rw = w_, rh = h_;
    bool low = look.scale < 0.99f;
    if (low) {
        rw = std::max(1, (int)std::lround(w_ * look.scale));
        rh = std::max(1, (int)std::lround(h_ * look.scale));
        if (!lowFbo_) {
            glGenFramebuffers(1, &lowFbo_);
            glGenRenderbuffers(1, &lowColor_);
        }
        if (rw != lowW_ || rh != lowH_) {
            glBindRenderbuffer(GL_RENDERBUFFER, lowColor_);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_RGBA8, rw, rh);
            glBindFramebuffer(GL_FRAMEBUFFER, lowFbo_);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, lowColor_);
            lowW_ = rw;
            lowH_ = rh;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, lowFbo_);
        glViewport(0, 0, rw, rh);
    }
    bubble_.Use();
    bubble_.SetVec2("uView", (float)rw, (float)rh);
    bubble_.SetVec3("uCamPos", (float)eye.x, (float)eye.y, (float)eye.z);
    bubble_.SetVec3("uCamRight", (float)r.x, (float)r.y, (float)r.z);
    bubble_.SetVec3("uCamUp", (float)u.x, (float)u.y, (float)u.z);
    bubble_.SetVec3("uCamFwd", (float)f.x, (float)f.y, (float)f.z);
    bubble_.SetFloat("uTanHalfFov", (float)std::tan(cam.fovDeg * kPi / 360.0));
    bubble_.SetInt("uN", n);
    bubble_.SetVec4Array("uB", b, 16);
    bubble_.SetVec4Array("uInfo", info, 16);
    bubble_.SetVec3Array("uWl", wl_.data(), shaders::kWavelengths);
    bubble_.SetFloat("uTime", time);
    bubble_.SetFloat("uSwirlT", swirlT);
    bubble_.SetFloat("uThick", look.thickness);
    bubble_.SetFloat("uDrain", look.drainage);
    bubble_.SetFloat("uExposure", look.exposure);
    bubble_.SetFloat("uBorder", look.border);
    bubble_.SetInt("uEnv", look.env);
    bubble_.SetInt("uSpp", look.spp == 4 ? 4 : (look.spp == 2 ? 2 : 1));
    bubble_.SetVec3("uSun", (float)sun.x, (float)sun.y, (float)sun.z);
    glDisable(GL_BLEND);
    gl::DrawFullscreenTriangle();
    if (low) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, lowFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, rw, rh, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w_, h_);
    }
}

void Renderer::DrawBubbles2D(const BubbleCluster& c, const Map2D& m, const BubbleLook& look, float time, float swirlT,
                             int hover) {
    const auto& B = c.Bubbles();
    float b[32 * 4] = {}, info[32 * 4] = {};
    int n = std::min((int)B.size(), 32);
    for (int i = 0; i < n; ++i) {
        b[4 * i + 0] = (float)B[i].c.x;
        b[4 * i + 1] = (float)B[i].c.y;
        b[4 * i + 3] = (float)B[i].r;
        info[4 * i + 0] = B[i].seed;
        info[4 * i + 1] = B[i].thick;
        info[4 * i + 2] = (float)std::max(0.0, B[i].age - B[i].delay);
    }
    bubble2_.Use();
    bubble2_.SetVec2("uView", (float)w_, (float)h_);
    bubble2_.SetVec3("uMap", (float)m.scale, (float)m.ox, (float)m.oy);
    bubble2_.SetFloat("uPx", 1.0f);
    bubble2_.SetInt("uN", n);
    bubble2_.SetVec4Array("uB", b, 32);
    bubble2_.SetVec4Array("uInfo", info, 32);
    bubble2_.SetVec3Array("uWl", wl_.data(), shaders::kWavelengths);
    bubble2_.SetFloat("uTime", time);
    bubble2_.SetFloat("uSwirlT", swirlT);
    bubble2_.SetFloat("uThick", look.thickness);
    bubble2_.SetFloat("uDrain", look.drainage);
    bubble2_.SetFloat("uExposure", look.exposure);
    bubble2_.SetFloat("uBorder", look.border);
    bubble2_.SetInt("uEnv", look.env);
    bubble2_.SetInt("uHover", hover);
    glDisable(GL_BLEND);
    gl::DrawFullscreenTriangle();
}

void Renderer::DrawChart(const std::vector<float>& data, float ref, float x, float y, float w, float h, float time) {
    Rect(x, y, x + w, y + h, 8, 0.03f, 0.04f, 0.06f, 0.72f);
    if (data.size() >= 2) {
        float lo = data[0], hi = data[0];
        for (float v : data) { lo = std::min(lo, v); hi = std::max(hi, v); }
        if (ref > 0) { lo = std::min(lo, ref); hi = std::max(hi, ref); }
        float pad = std::max((hi - lo) * 0.12f, 1e-6f * std::max(1.0f, std::fabs(hi)));
        lo -= pad;
        hi += pad;
        float px0 = x + 10, px1 = x + w - 10, py0 = y + 10, py1 = y + h - 10;
        auto Y = [&](float v) { return py1 - (v - lo) / (hi - lo) * (py1 - py0); };
        if (ref > 0) Line(px0, Y(ref), px1, Y(ref), 0.6f, 0, 1, 0, 0.6f, 0.65f, 0.75f, 0.7f);
        size_t n = data.size();
        for (size_t i = 1; i < n; ++i) {
            float xa = px0 + (px1 - px0) * (i - 1) / (n - 1), xb = px0 + (px1 - px0) * i / (n - 1);
            Line(xa, Y(data[i - 1]), xb, Y(data[i]), 1.1f, 2.0f, 0, 0, 0.45f, 0.85f, 1.0f, 1.0f);
        }
        Dot(px1, Y(data.back()), 3.0f, 3.0f, 0, 1.0f, 0.75f, 0.3f, 1.0f);
    }
    FlushShapes(time);
}
