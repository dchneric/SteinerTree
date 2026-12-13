#include "app/AppWindow.h"

#include "sim/PointSets.h"
#include "ui/UiKit.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

using ui::S;

static AppWindow* gApp = nullptr;   // one instance per process

int AppWindow::Run(HINSTANCE inst, int show) {
    gApp = this;

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"SteinerMain";
    wc.hbrBackground = ui::St().panelBrush;
    RegisterClassExW(&wc);
    wc.lpfnWndProc = ViewProc;
    wc.lpszClassName = L"SteinerView";
    wc.style = CS_OWNDC;
    wc.hbrBackground = nullptr;
    wc.hCursor = nullptr;   // set in WM_SETCURSOR
    RegisterClassExW(&wc);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = std::min(S(1440), (int)((wa.right - wa.left) * 0.92f));
    int wh = std::min(S(920), (int)((wa.bottom - wa.top) * 0.92f));
    main_ = CreateWindowExW(0, L"SteinerMain", L"Steiner Trees & Soap Bubbles (OpenGL)",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, wa.left + ((wa.right - wa.left) - ww) / 2,
                            wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, nullptr, nullptr, inst, nullptr);
    view_ = CreateWindowExW(0, L"SteinerView", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, main_,
                            nullptr, inst, nullptr);

    std::string error;
    if (!gl_.Create(view_, error) || !renderer_.Init(error)) {
        MessageBoxA(main_, error.c_str(), "Steiner Trees & Soap Bubbles", MB_ICONERROR);
        return 1;
    }
    panel_.Create(main_, &st_, this);
    Layout();
    ResetView();
    SetMode(kSteiner2D);
    ShowWindow(main_, show);
    UpdateWindow(main_);
    NewPoints();   // after the window has its real size, so 2D points fill the view
    SetFocus(view_);

    MSG msg;
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11) { SetFullscreen(!fullscreen_); continue; }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && fullscreen_) { SetFullscreen(false); continue; }
            if (!IsDialogMessageW(main_, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (IsIconic(main_)) { Sleep(30); continue; }
        Frame();
    }
}

void AppWindow::ClientSize(int& w, int& h) const {
    RECT rc;
    GetClientRect(view_, &rc);
    w = std::max(1, (int)rc.right);
    h = std::max(1, (int)rc.bottom);
}

Map2D AppWindow::CurrentMap() const {
    int w, h;
    ClientSize(w, h);
    Map2D m;
    m.scale = std::min(h * 0.5, w * 0.5 / genAspect_) * 0.9;
    m.ox = w * 0.5;
    m.oy = h * 0.5;
    return m;
}

// The flat bubble view follows the cluster as it grows; the wheel zooms on top.
Map2D AppWindow::BubbleMap() const {
    int w, h;
    ClientSize(w, h);
    Map2D m;
    m.scale = std::min(w, h) * 0.5 / viewExt2_ * zoom2_;
    m.ox = w * 0.5;
    m.oy = h * 0.5;
    return m;
}

// --- Scenes ----------------------------------------------------------------

void AppWindow::NewPoints() {
    history_.clear();
    if (st_.mode == kSteiner3D) {
        solver3_.Reset(points::Generate(st_.layout3, (int)st_.count3, true, 1.0, rng_));
    } else {
        int w, h;
        ClientSize(w, h);
        genAspect_ = std::clamp((double)w / h, 0.6, 2.6);
        solver2_.Reset(points::Generate(st_.layout2, (int)st_.count2, false, genAspect_, rng_));
    }
    hover_ = dragTerminal_ = -1;
}

void AppWindow::NewCluster() {
    history_.clear();
    bool flat = st_.mode == kBubbles2D;
    Cluster().Reset((int)(flat ? st_.bubbles2 : st_.bubbles), st_.preset, (unsigned)rng_(), flat);
    if (flat) viewExt2_ = std::max(1.2, Cluster().Extent() * 1.15);
    hoverBubble_ = -1;
    swirlT_ = 0;
}

void AppWindow::ResetView() {
    cam3_ = OrbitCamera();
    cam3_.yaw = 0.6;
    cam3_.pitch = 0.35;
    cam3_.dist = 4.2;
    camB_ = OrbitCamera();
    camB_.yaw = 0.35;
    camB_.pitch = 0.18;
    camB_.dist = 7.0;
    zoom2_ = 1.0;
}

void AppWindow::SetMode(int mode) {
    st_.mode = mode;
    panel_.SyncAll();
    panel_.Relayout();
    history_.clear();
    rotating_ = false;
    dragTerminal_ = hover_ = hoverBubble_ = -1;
    if (IsBubbleMode(mode)) {
        if (Cluster().Bubbles().empty()) NewCluster();
    } else if (Solver().Terminals() == 0) {
        NewPoints();
    }
}

// --- Frame -----------------------------------------------------------------

void AppWindow::Frame() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq_.QuadPart) {
        QueryPerformanceFrequency(&freq_);
        last_ = statT_ = now;
    }
    double dt = std::clamp((double)(now.QuadPart - last_.QuadPart) / freq_.QuadPart, 0.0, 0.05);
    last_ = now;
    time_ += dt;
    ++frameNo_;

    if (!st_.paused) {
        if (IsBubbleMode(st_.mode)) {
            Cluster().Step(dt, st_.cohesion, st_.drift);
            swirlT_ += dt * st_.swirl;
            if (frameNo_ % 2 == 0) history_.push_back((float)Cluster().Area());
        } else {
            SteinerSolver& s = Solver();
            s.Frame((int)st_.speed, st_.search, (int)st_.trials);
            auto ph = s.GetPhase();
            if (ph != SteinerSolver::Phase::Growing && ph != SteinerSolver::Phase::Empty)
                history_.push_back((float)s.Length());
        }
        if (history_.size() > 600) history_.erase(history_.begin(), history_.begin() + (history_.size() - 600));
    }
    if (st_.autoRotate && (st_.mode == kSteiner3D || st_.mode == kBubbles) && !rotating_) Cam().yaw += dt * 0.12;
    if (st_.mode == kBubbles2D) {
        double want = std::max(1.2, bubbles2_.Extent() * 1.15);
        viewExt2_ += (want - viewExt2_) * std::min(1.0, dt * 1.2);
    }

    int w, h;
    ClientSize(w, h);
    switch (st_.mode) {
    case kSteiner2D:
        renderer_.BeginWindow(w, h);
        renderer_.Background(0);
        renderer_.DrawSteiner2D(solver2_, CurrentMap(), st_.showMst, st_.showSteiner, hover_, (float)time_);
        break;
    case kSteiner3D:
        renderer_.Begin3D(w, h);
        renderer_.Background(1);
        renderer_.DrawSteiner3D(solver3_, cam3_, st_.showMst, st_.showSteiner);
        renderer_.End3D();
        break;
    case kBubbles: {
        renderer_.BeginWindow(w, h);
        BubbleLook look = st_.look;
        look.spp = st_.quality == 2 ? 4 : (st_.quality == 1 ? 2 : 1);
        look.scale = kResolutionScales[std::clamp(st_.resolution, 0, 3)];
        renderer_.DrawBubbles(bubbles_, camB_, look, (float)time_, (float)swirlT_);
        break;
    }
    case kBubbles2D:
        renderer_.BeginWindow(w, h);
        renderer_.DrawBubbles2D(bubbles2_, BubbleMap(), st_.look, (float)time_, (float)swirlT_, hoverBubble_);
        break;
    }
    float cw = (float)S(300), ch = (float)S(110);
    float ref = IsBubbleMode(st_.mode) ? (float)Cluster().FreeArea() : (float)Solver().MstLength();
    renderer_.DrawChart(history_, ref, w - cw - S(14), h - ch - S(14), cw, ch, (float)time_);
    gl_.Swap();

    ++frames_;
    double el = (double)(now.QuadPart - statT_.QuadPart) / freq_.QuadPart;
    if (el >= 0.25) {
        UpdateStatus(frames_ / el);
        frames_ = 0;
        statT_ = now;
    }
}

void AppWindow::UpdateStatus(double fps) {
    wchar_t buf[512];
    const wchar_t* run = st_.paused ? L"paused" : L"running";
    if (IsBubbleMode(st_.mode)) {
        BubbleCluster& c = Cluster();
        double a = c.Area(), f = c.FreeArea();
        bool flat = c.Flat();
        swprintf(buf, 512,
                 L"Bubbles %d  ·  shared walls %d\n"
                 L"%s  %.3f\n"
                 L"%s  %.3f\n"
                 L"Saving  %.1f %%\n"
                 L"Motion  %.4f\n"
                 L"%.0f FPS  ·  %s",
                 (int)c.Bubbles().size(), c.Walls(), flat ? L"Film length" : L"Film area", a,
                 flat ? L"As separate circles" : L"As separate spheres", f, f > 0 ? (1 - a / f) * 100 : 0.0,
                 c.MaxSpeed(), fps, run);
    } else {
        SteinerSolver& s = Solver();
        const wchar_t* phase = L"";
        switch (s.GetPhase()) {
        case SteinerSolver::Phase::Empty: phase = L"empty"; break;
        case SteinerSolver::Phase::Growing: phase = L"growing the minimum spanning tree"; break;
        case SteinerSolver::Phase::Relaxing: phase = L"relaxing · sprouting Steiner points"; break;
        case SteinerSolver::Phase::Searching: phase = L"topology search"; break;
        case SteinerSolver::Phase::Converged: phase = L"converged (local minimum)"; break;
        }
        double L = s.Length(), M = s.MstLength();
        wchar_t angle[64] = L"–";
        if (s.SteinerPoints() > 0) swprintf(angle, 64, L"%.2f°", s.MinSteinerAngle());
        swprintf(buf, 512,
                 L"Tree length  %.4f   ·   MST  %.4f\n"
                 L"Ratio  %.4f   (saving %.2f %%)\n"
                 L"Terminals %d  ·  Steiner points %d\n"
                 L"Smallest Steiner angle  %s\n"
                 L"Phase: %s\n"
                 L"Search: %lld trials, %lld improvements\n"
                 L"%.0f FPS  ·  %s",
                 L, M, M > 0 ? L / M : 0.0, M > 0 ? (1 - L / M) * 100 : 0.0, s.Terminals(), s.SteinerPoints(), angle,
                 phase, s.Trials(), s.Improvements(), fps, run);
    }
    panel_.SetStatus(buf);
}

// --- Layout and full screen ------------------------------------------------

void AppWindow::Layout() {
    RECT rc;
    GetClientRect(main_, &rc);
    int w = rc.right, h = rc.bottom;
    int pw = panelVisible_ ? S(ControlPanel::kWidth) + GetSystemMetrics(SM_CXVSCROLL) : 0;
    if (panel_.Hwnd()) {
        ShowWindow(panel_.Hwnd(), panelVisible_ ? SW_SHOW : SW_HIDE);
        if (panelVisible_) MoveWindow(panel_.Hwnd(), 0, 0, pw, h, TRUE);
    }
    if (view_) MoveWindow(view_, pw, 0, std::max(1, w - pw), std::max(1, h), TRUE);
}

void AppWindow::SetPanelVisible(bool visible) {
    panelVisible_ = visible;
    Layout();
    SetFocus(view_);
}

void AppWindow::SetFullscreen(bool on) {
    if (on == fullscreen_) return;
    if (on) {
        savedStyle_ = GetWindowLongW(main_, GWL_STYLE);
        savedPlacement_.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(main_, &savedPlacement_);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(main_, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(main_, GWL_STYLE, (savedStyle_ & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        fullscreen_ = true;
        panelVisible_ = false;
        // One pixel taller than the monitor avoids the direct-flip "fullscreen optimisation".
        SetWindowPos(main_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top + 1, SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongW(main_, GWL_STYLE, savedStyle_);
        fullscreen_ = false;
        panelVisible_ = true;
        SetWindowPlacement(main_, &savedPlacement_);
        SetWindowPos(main_, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    panel_.SetFullscreenLabel(fullscreen_);
    Layout();
    SetFocus(view_);
}

// --- Panel -----------------------------------------------------------------

void AppWindow::OnPanelCommand(PanelCommand cmd) {
    switch (cmd) {
    case PanelCommand::ModeChanged: SetMode(st_.mode); break;
    case PanelCommand::NewPoints: if (!IsBubbleMode(st_.mode)) NewPoints(); break;
    case PanelCommand::Restart:
        if (!IsBubbleMode(st_.mode)) { Solver().RestartFromMst(); history_.clear(); }
        break;
    case PanelCommand::NewCluster: if (IsBubbleMode(st_.mode)) NewCluster(); break;
    case PanelCommand::AddBubble: if (IsBubbleMode(st_.mode)) Cluster().Add(); break;
    case PanelCommand::PopBubble: {
        if (!IsBubbleMode(st_.mode)) break;
        int n = (int)Cluster().Bubbles().size();
        if (n > 0) Cluster().Pop(std::uniform_int_distribution<int>(0, n - 1)(rng_));
        hoverBubble_ = -1;
        break;
    }
    case PanelCommand::ToggleFullscreen: SetFullscreen(!fullscreen_); break;
    case PanelCommand::ResetView: ResetView(); break;
    case PanelCommand::None: break;
    }
    // Keep keyboard shortcuts working after a click, but leave sliders focused while dragged.
    HWND f = GetFocus();
    wchar_t cls[32] = {};
    if (f) GetClassNameW(f, cls, 32);
    if (wcscmp(cls, L"msctls_trackbar32") != 0) SetFocus(view_);
}

// --- Window procedures -----------------------------------------------------

LRESULT CALLBACK AppWindow::MainProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (gApp && gApp->main_) gApp->Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        auto mmi = (MINMAXINFO*)lp;
        mmi->ptMinTrackSize.x = S(ControlPanel::kWidth + 360);
        mmi->ptMinTrackSize.y = S(420);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

LRESULT CALLBACK AppWindow::ViewProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    return gApp ? gApp->HandleView(hw, msg, wp, lp) : DefWindowProcW(hw, msg, wp, lp);
}

LRESULT AppWindow::HandleView(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            LPCWSTR cur = IDC_CROSS;
            if (st_.mode == kSteiner2D) cur = (hover_ >= 0 || dragTerminal_ >= 0) ? IDC_HAND : IDC_CROSS;
            else if (st_.mode == kBubbles2D) cur = IDC_CROSS;
            else cur = rotating_ ? IDC_SIZEALL : IDC_ARROW;
            SetCursor(LoadCursorW(nullptr, cur));
            return TRUE;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hw, &ps);
        EndPaint(hw, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(hw);
        SetCapture(hw);
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        lastX_ = x;
        lastY_ = y;
        if (st_.mode == kSteiner2D) {
            Map2D m = CurrentMap();
            V3 p = m.ToWorld(x, y);
            int t = solver2_.NearestTerminal(p, S(12) / m.scale);
            if (t >= 0) {
                dragTerminal_ = t;
            } else {
                solver2_.AddTerminal(p);
                dragTerminal_ = solver2_.Terminals() - 1;
            }
        } else if (st_.mode == kBubbles2D) {
            bubbles2_.AddAt(BubbleMap().ToWorld(x, y));
        } else {
            rotating_ = true;
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (st_.mode == kSteiner2D) {
            Map2D m = CurrentMap();
            V3 p = m.ToWorld(x, y);
            if (dragTerminal_ >= 0) {
                int w, h;
                ClientSize(w, h);
                V3 lo = m.ToWorld(4, h - 4), hi = m.ToWorld(w - 4, 4);
                p.x = std::clamp(p.x, lo.x, hi.x);
                p.y = std::clamp(p.y, lo.y, hi.y);
                solver2_.MoveTerminal(dragTerminal_, p);
            } else {
                hover_ = solver2_.NearestTerminal(p, S(12) / m.scale);
            }
        } else if (st_.mode == kBubbles2D) {
            hoverBubble_ = bubbles2_.PickPoint(BubbleMap().ToWorld(x, y));
        } else if (rotating_) {
            OrbitCamera& c = Cam();
            c.yaw -= (x - lastX_) * 0.008;
            c.pitch = std::clamp(c.pitch + (y - lastY_) * 0.008, -1.45, 1.45);
        }
        lastX_ = x;
        lastY_ = y;
        return 0;
    }
    case WM_LBUTTONUP:
        rotating_ = false;
        dragTerminal_ = -1;
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        rotating_ = false;
        dragTerminal_ = -1;
        return 0;
    case WM_RBUTTONDOWN: {
        SetFocus(hw);
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (st_.mode == kSteiner2D) {
            Map2D m = CurrentMap();
            int t = solver2_.NearestTerminal(m.ToWorld(x, y), S(12) / m.scale);
            if (t >= 0) {
                solver2_.RemoveTerminal(t);
                hover_ = -1;
            }
        } else if (st_.mode == kBubbles) {
            int w, h;
            ClientSize(w, h);
            V3 ro, rd;
            camB_.Ray(x, y, w, h, ro, rd);
            bubbles_.Pop(bubbles_.Pick(ro, rd));
        } else if (st_.mode == kBubbles2D) {
            bubbles2_.Pop(bubbles2_.PickPoint(BubbleMap().ToWorld(x, y)));
            hoverBubble_ = -1;
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (st_.mode == kSteiner2D) return 0;
        float steps = GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        if (st_.mode == kBubbles2D) {
            zoom2_ = std::clamp(zoom2_ * std::pow(1.1, (double)steps), 0.3, 4.0);
            return 0;
        }
        OrbitCamera& c = Cam();
        c.dist = std::clamp(c.dist * std::pow(0.9, (double)steps), 1.2, 25.0);
        return 0;
    }
    case WM_KEYDOWN:
        switch (wp) {
        case 'H': SetPanelVisible(!panelVisible_); break;
        case 'V': ResetView(); break;
        case VK_SPACE: st_.paused = !st_.paused; panel_.SyncAll(); break;
        case 'R': IsBubbleMode(st_.mode) ? NewCluster() : NewPoints(); break;
        case 'M': st_.showMst = !st_.showMst; panel_.SyncAll(); break;
        case 'S': st_.search = !st_.search; panel_.SyncAll(); break;
        case 'A': st_.autoRotate = !st_.autoRotate; panel_.SyncAll(); break;
        case 'B': OnPanelCommand(PanelCommand::AddBubble); break;
        case 'P': OnPanelCommand(PanelCommand::PopBubble); break;
        case 'E': st_.look.env = (st_.look.env + 1) % 3; panel_.SyncAll(); break;
        case 'Q': st_.resolution = (st_.resolution + 1) % 4; panel_.SyncAll(); break;
        case '1': SetMode(kSteiner2D); break;
        case '2': SetMode(kSteiner3D); break;
        case '3': SetMode(kBubbles); break;
        case '4': SetMode(kBubbles2D); break;
        }
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}
