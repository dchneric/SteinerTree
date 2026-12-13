// The main window: a side panel plus an OpenGL view, and the frame loop.
#pragma once

#include "app/AppState.h"
#include "app/ControlPanel.h"
#include "gl/GLContext.h"
#include "render/Renderer.h"
#include "sim/BubbleCluster.h"
#include "sim/SteinerSolver.h"

#include <random>
#include <vector>

class AppWindow : public PanelListener {
public:
    int Run(HINSTANCE inst, int show);
    void OnPanelCommand(PanelCommand cmd) override;

private:
    static LRESULT CALLBACK MainProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK ViewProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleView(HWND hw, UINT msg, WPARAM wp, LPARAM lp);

    void Frame();
    void UpdateStatus(double fps);
    void Layout();
    void SetFullscreen(bool on);
    void SetPanelVisible(bool visible);
    void ClientSize(int& w, int& h) const;
    void SetMode(int mode);
    void NewPoints();
    void NewCluster();
    void ResetView();
    Map2D CurrentMap() const;
    Map2D BubbleMap() const;
    SteinerSolver& Solver() { return st_.mode == kSteiner3D ? solver3_ : solver2_; }
    BubbleCluster& Cluster() { return st_.mode == kBubbles2D ? bubbles2_ : bubbles_; }
    OrbitCamera& Cam() { return st_.mode == kBubbles ? camB_ : cam3_; }

    HWND main_ = nullptr, view_ = nullptr;
    GLContext gl_;
    Renderer renderer_;
    ControlPanel panel_;
    AppState st_;
    SteinerSolver solver2_, solver3_;
    BubbleCluster bubbles_, bubbles2_;
    OrbitCamera cam3_, camB_;
    double viewExt2_ = 2.5, zoom2_ = 1.0;   // flat bubble view: smoothed cluster extent, user zoom
    int hoverBubble_ = -1;
    std::mt19937 rng_{std::random_device{}()};
    double genAspect_ = 1.6;
    std::vector<float> history_;
    int frameNo_ = 0;

    // Input.
    bool rotating_ = false;
    int dragTerminal_ = -1, hover_ = -1, lastX_ = 0, lastY_ = 0;

    // Timing.
    LARGE_INTEGER freq_ = {}, last_ = {}, statT_ = {};
    int frames_ = 0;
    double time_ = 0, swirlT_ = 0;

    // Full screen.
    bool fullscreen_ = false, panelVisible_ = true;
    LONG savedStyle_ = 0;
    WINDOWPLACEMENT savedPlacement_ = {sizeof(WINDOWPLACEMENT)};
};
