#include "app/ControlPanel.h"

#include "sim/BubbleCluster.h"
#include "sim/PointSets.h"
#include "ui/UiKit.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

using ui::S;

namespace {

enum {
    ID_MODE = 100, ID_LAYOUT2, ID_LAYOUT3, ID_PRESET, ID_ENV, ID_QUALITY, ID_RESOLUTION,
    ID_NEWPOINTS = 120, ID_RESTART, ID_NEWCLUSTER, ID_ADD, ID_POP, ID_FULLSCREEN, ID_RESETVIEW,
    ID_CHECK0 = 150,
    ID_SLIDER0 = 200,
};

// Row masks, one bit per mode (1 << Mode).
const unsigned M2 = 1, M3 = 2, MB3 = 4, MB2 = 8, MS = M2 | M3, MB = MB3 | MB2, MALL = 15;
const int kX = 14, kW = ControlPanel::kWidth - 28;

}  // namespace

bool ControlPanel::Create(HWND parent, AppState* state, PanelListener* listener) {
    st_ = state;
    listener_ = listener;
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = Proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = ui::St().panelBrush;
        wc.lpszClassName = L"SteinerPanel";
        RegisterClassExW(&wc);
        registered = true;
    }
    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, L"SteinerPanel", L"",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN, 0, 0, 10, 10, parent, nullptr,
                            inst, nullptr);
    if (!hwnd_) return false;
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    Build();
    return true;
}

// --- Building --------------------------------------------------------------

void ControlPanel::BeginRow(unsigned mask, int height) { rows_.push_back({{}, height, mask}); }

void ControlPanel::Put(HWND hw, int x, int dy, int w, int h) { rows_.back().items.push_back({hw, x, dy, w, h}); }

void ControlPanel::Header(const wchar_t* text, unsigned mask) {
    BeginRow(mask, 36);
    HWND t = ui::Ctl(hwnd_, L"STATIC", text, SS_LEFT, 0, 0, kW, 20, 0, ui::St().bold);
    headers_.push_back(t);
    Put(t, kX, 8, kW, 20);
    Put(ui::Ctl(hwnd_, L"STATIC", L"", SS_ETCHEDHORZ, 0, 0, kW, 2, 0), kX, 29, kW, 2);
}

HWND ControlPanel::Combo(const wchar_t* label, int id, unsigned mask, std::initializer_list<const wchar_t*> items) {
    BeginRow(mask, 32);
    Put(ui::Ctl(hwnd_, L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, 0, 0, 96, 24, 0), kX, 0, 96, 24);
    HWND c = ui::Ctl(hwnd_, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 0, kW - 96, 300, id);
    for (const wchar_t* s : items) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)s);
    Put(c, kX + 96, 0, kW - 96, 300);
    return c;
}

void ControlPanel::AddSlider(const wchar_t* name, float* value, float lo, float hi, int decimals, PanelCommand cmd,
                             unsigned mask) {
    int i = (int)sliders_.size();
    sliders_.push_back({name, value, lo, hi, decimals, cmd});
    Slider& s = sliders_.back();
    BeginRow(mask, 30);
    Put(ui::Ctl(hwnd_, L"STATIC", name, SS_LEFT | SS_CENTERIMAGE, 0, 0, 96, 26, 0), kX, 0, 96, 26);
    s.track = ui::Ctl(hwnd_, TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, 0, 0, kW - 148, 26,
                      ID_SLIDER0 + i);
    SendMessageW(s.track, TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
    SendMessageW(s.track, TBM_SETPAGESIZE, 0, 50);
    Put(s.track, kX + 92, 0, kW - 148, 26);
    s.label = ui::Ctl(hwnd_, L"STATIC", L"", SS_RIGHT | SS_CENTERIMAGE, 0, 0, 56, 26, 0);
    Put(s.label, kX + kW - 56, 0, 56, 26);
}

HWND ControlPanel::Button(const wchar_t* text, int id, int x, int w) {
    HWND b = ui::Ctl(hwnd_, L"BUTTON", text, BS_PUSHBUTTON | WS_TABSTOP, 0, 0, w, 28, id);
    Put(b, x, 2, w, 28);
    return b;
}

void ControlPanel::AddCheck(const wchar_t* text, bool* value, int x, int w) {
    int id = ID_CHECK0 + (int)checks_.size();
    HWND c = ui::Ctl(hwnd_, L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, w, 24, id);
    checks_.push_back({c, value});
    Put(c, x, 0, w, 24);
}

void ControlPanel::Build() {
    const int half = (kW - 6) / 2, third = (kW - 12) / 3;

    BeginRow(MALL, 34);
    Put(ui::Ctl(hwnd_, L"STATIC", L"Steiner Trees & Soap Films", SS_LEFT | SS_NOPREFIX, 0, 0, kW, 26, 0, ui::St().title), kX, 0, kW,
        26);

    Header(L"Mode", MALL);
    mode_ = Combo(L"Simulation", ID_MODE, MALL, {L"Steiner tree · 2D", L"Steiner tree · 3D", L"Soap bubbles · 3D", L"Soap bubbles · 2D"});

    Header(L"Points", MS);
    layout2_ = Combo(L"Layout", ID_LAYOUT2, M2, {});
    layout3_ = Combo(L"Layout", ID_LAYOUT3, M3, {});
    for (int i = 0; i < points::kLayoutCount; ++i) {
        SendMessageW(layout2_, CB_ADDSTRING, 0, (LPARAM)points::LayoutName(i));
        SendMessageW(layout3_, CB_ADDSTRING, 0, (LPARAM)points::LayoutName(i));
    }
    AddSlider(L"Points", &st_->count2, 3, 200, 0, PanelCommand::NewPoints, M2);
    AddSlider(L"Points", &st_->count3, 3, 120, 0, PanelCommand::NewPoints, M3);
    BeginRow(MS, 36);
    Button(L"New points  (R)", ID_NEWPOINTS, kX, half);
    Button(L"Restart from MST", ID_RESTART, kX + half + 6, half);

    Header(L"Solver", MS);
    AddSlider(L"Relax speed", &st_->speed, 1, 40, 0, PanelCommand::None, MS);
    BeginRow(MS, 28);
    AddCheck(L"Topology search  (S) — escape local minima", &st_->search, kX, kW);
    AddSlider(L"Search trials", &st_->trials, 1, 20, 0, PanelCommand::None, MS);
    BeginRow(MS, 28);
    AddCheck(L"Show MST  (M)", &st_->showMst, kX, half);
    AddCheck(L"Steiner points", &st_->showSteiner, kX + half + 6, half);

    Header(L"Bubbles", MB);
    preset_ = Combo(L"Start from", ID_PRESET, MB3, {});
    preset2_ = Combo(L"Start from", ID_PRESET, MB2, {});
    for (int i = 0; i < BubbleCluster::kPresetCount; ++i) {
        SendMessageW(preset_, CB_ADDSTRING, 0, (LPARAM)BubbleCluster::PresetName(i, false));
        SendMessageW(preset2_, CB_ADDSTRING, 0, (LPARAM)BubbleCluster::PresetName(i, true));
    }
    AddSlider(L"Bubbles", &st_->bubbles, 1, BubbleCluster::kMax3D, 0, PanelCommand::NewCluster, MB3);
    AddSlider(L"Bubbles", &st_->bubbles2, 1, BubbleCluster::kMax2D, 0, PanelCommand::NewCluster, MB2);
    AddSlider(L"Cohesion", &st_->cohesion, 0, 3, 2, PanelCommand::None, MB);
    AddSlider(L"Air drift", &st_->drift, 0, 2, 2, PanelCommand::None, MB);
    BeginRow(MB, 36);
    Button(L"New  (R)", ID_NEWCLUSTER, kX, third);
    Button(L"Add  (B)", ID_ADD, kX + third + 6, third);
    Button(L"Pop  (P)", ID_POP, kX + 2 * (third + 6), third);

    Header(L"Film and light", MB);
    env_ = Combo(L"Environment", ID_ENV, MB, {L"Studio · black backdrop", L"Park · daylight", L"Sunset"});
    quality_ = Combo(L"Quality", ID_QUALITY, MB3, {L"Fast · 1 sample", L"Smooth · 2 samples", L"Best · 4 samples"});
    resolution_ = Combo(L"Resolution", ID_RESOLUTION, MB3,
                        {L"100 % · sharpest", L"75 % · balanced", L"50 % · fast", L"35 % · fastest"});
    AddSlider(L"Thickness nm", &st_->look.thickness, 120, 1200, 0, PanelCommand::None, MB);
    AddSlider(L"Drainage", &st_->look.drainage, 0, 1, 2, PanelCommand::None, MB);
    AddSlider(L"Swirl speed", &st_->swirl, 0, 4, 2, PanelCommand::None, MB);
    AddSlider(L"Plateau border", &st_->look.border, 0, 0.06f, 3, PanelCommand::None, MB);
    AddSlider(L"Exposure", &st_->look.exposure, 0.3f, 3, 2, PanelCommand::None, MB);

    Header(L"View", MALL);
    BeginRow(MALL, 28);
    AddCheck(L"Paused  (Space)", &st_->paused, kX, half);
    AddCheck(L"Auto-rotate  (A)", &st_->autoRotate, kX + half + 6, half);
    BeginRow(MALL, 38);
    fullscreen_ = Button(L"Full screen  (F11)", ID_FULLSCREEN, kX, half + 30);
    Button(L"Reset view  (V)", ID_RESETVIEW, kX + half + 36, half - 30);

    BeginRow(MALL, 116);
    status_ = ui::Ctl(hwnd_, L"STATIC", L"", SS_LEFT, 0, 0, kW, 110, 0);
    Put(status_, kX, 4, kW, 110);
    BeginRow(MALL, 144);
    help_ = ui::Ctl(hwnd_, L"STATIC", L"", SS_LEFT, 0, 0, kW, 140, 0);
    Put(help_, kX, 0, kW, 140);

    SyncAll();
    Relayout();
}

void ControlPanel::UpdateHelp() {
    const wchar_t* text = L"";
    switch (st_->mode) {
    case kSteiner2D:
        text = L"Click: add a point  ·  Drag: move it\n"
               L"Right-click: delete a point\n"
               L"Chart: tree length (dashed: MST)\n"
               L"Space pause · R new · M MST · S search\n"
               L"1-4 mode · H panel · F11 full screen";
        break;
    case kSteiner3D:
        text = L"Drag: orbit  ·  Wheel: zoom\n"
               L"Chart: tree length (dashed: MST)\n"
               L"Space pause · R new · M MST · S search\n"
               L"A auto-rotate · V reset view\n"
               L"1-4 mode · H panel · F11 full screen";
        break;
    case kBubbles:
        text = L"Drag: orbit  ·  Wheel: zoom\n"
               L"Right-click a bubble: pop it\n"
               L"Chart: film area (dashed: separate spheres)\n"
               L"Space pause · R new · B add · P pop\n"
               L"E light · Q resolution\n"
               L"1-4 mode · H panel · F11 full screen";
        break;
    case kBubbles2D:
        text = L"Click: blow a bubble  ·  Wheel: zoom\n"
               L"Right-click a bubble: pop it\n"
               L"Chart: film length (dashed: separate circles)\n"
               L"Space pause · R new · B add · P pop\n"
               L"E light · V reset zoom\n"
               L"1-4 mode · H panel · F11 full screen";
        break;
    }
    SetWindowTextW(help_, text);
}

// --- State <-> widgets -----------------------------------------------------

void ControlPanel::SyncSlider(int i) {
    const Slider& s = sliders_[i];
    int pos = (int)std::lround((*s.value - s.lo) / (s.hi - s.lo) * 1000.0f);
    SendMessageW(s.track, TBM_SETPOS, TRUE, std::clamp(pos, 0, 1000));
    wchar_t buf[32];
    swprintf(buf, 32, L"%.*f", s.decimals, *s.value);
    SetWindowTextW(s.label, buf);
}

void ControlPanel::SyncAll() {
    for (int i = 0; i < (int)sliders_.size(); ++i) SyncSlider(i);
    for (const Check& c : checks_) ui::SetCheck(c.hw, *c.value);
    SendMessageW(mode_, CB_SETCURSEL, st_->mode, 0);
    SendMessageW(layout2_, CB_SETCURSEL, st_->layout2, 0);
    SendMessageW(layout3_, CB_SETCURSEL, st_->layout3, 0);
    SendMessageW(preset_, CB_SETCURSEL, st_->preset, 0);
    SendMessageW(preset2_, CB_SETCURSEL, st_->preset, 0);
    SendMessageW(env_, CB_SETCURSEL, st_->look.env, 0);
    SendMessageW(quality_, CB_SETCURSEL, st_->quality, 0);
    SendMessageW(resolution_, CB_SETCURSEL, st_->resolution, 0);
    UpdateHelp();
}

void ControlPanel::Relayout() {
    unsigned cur = 1u << st_->mode;
    int y = 12;
    for (const Row& r : rows_) {
        bool vis = (r.mask & cur) != 0;
        for (const Item& it : r.items) {
            if (vis) MoveWindow(it.hw, S(it.x), S(y + it.dy) - scroll_, S(it.w), S(it.h), FALSE);
            ShowWindow(it.hw, vis ? SW_SHOWNA : SW_HIDE);
        }
        if (vis) y += r.height;
    }
    contentH_ = S(y + 8);
    UpdateHelp();
    ScrollTo(scroll_);
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void ControlPanel::SetFullscreenLabel(bool fullscreen) {
    SetWindowTextW(fullscreen_, fullscreen ? L"Exit full screen  (Esc)" : L"Full screen  (F11)");
}

void ControlPanel::SetStatus(const std::wstring& text) { SetWindowTextW(status_, text.c_str()); }

void ControlPanel::ScrollTo(int pos) {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    pos = std::clamp(pos, 0, std::max(0, contentH_ - (int)rc.bottom));
    int d = scroll_ - pos;
    if (d) {
        ScrollWindowEx(hwnd_, 0, d, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
        scroll_ = pos;
    }
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL, 0,
                     std::max(0, contentH_ - 1), (UINT)rc.bottom, scroll_, 0};
    SetScrollInfo(hwnd_, SB_VERT, &si, TRUE);
}

// --- Messages --------------------------------------------------------------

LRESULT CALLBACK ControlPanel::Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = (ControlPanel*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (self) return self->Handle(msg, wp, lp);
    return DefWindowProcW(hw, msg, wp, lp);
}

LRESULT ControlPanel::Handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_HSCROLL: {
        for (int i = 0; i < (int)sliders_.size(); ++i) {
            Slider& s = sliders_[i];
            if (s.track != (HWND)lp) continue;
            int pos = (int)SendMessageW(s.track, TBM_GETPOS, 0, 0);
            float v = s.lo + (s.hi - s.lo) * pos / 1000.0f;
            if (s.decimals == 0) v = std::round(v);
            bool changed = v != *s.value;
            *s.value = v;
            wchar_t buf[32];
            swprintf(buf, 32, L"%.*f", s.decimals, v);
            SetWindowTextW(s.label, buf);
            if (changed && s.cmd != PanelCommand::None) listener_->OnPanelCommand(s.cmd);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            if (sel < 0) return 0;
            switch (id) {
            case ID_MODE:
                st_->mode = sel;
                Relayout();
                listener_->OnPanelCommand(PanelCommand::ModeChanged);
                break;
            case ID_LAYOUT2: st_->layout2 = sel; listener_->OnPanelCommand(PanelCommand::NewPoints); break;
            case ID_LAYOUT3: st_->layout3 = sel; listener_->OnPanelCommand(PanelCommand::NewPoints); break;
            case ID_PRESET: st_->preset = sel; listener_->OnPanelCommand(PanelCommand::NewCluster); break;
            case ID_ENV: st_->look.env = sel; break;
            case ID_QUALITY: st_->quality = sel; break;
            case ID_RESOLUTION: st_->resolution = sel; break;
            }
            listener_->OnPanelCommand(PanelCommand::None);
        } else if (code == BN_CLICKED) {
            if (id >= ID_CHECK0 && id < ID_CHECK0 + (int)checks_.size()) {
                Check& c = checks_[id - ID_CHECK0];
                *c.value = ui::IsChecked(c.hw);
                listener_->OnPanelCommand(PanelCommand::None);
                return 0;
            }
            switch (id) {
            case ID_NEWPOINTS: listener_->OnPanelCommand(PanelCommand::NewPoints); break;
            case ID_RESTART: listener_->OnPanelCommand(PanelCommand::Restart); break;
            case ID_NEWCLUSTER: listener_->OnPanelCommand(PanelCommand::NewCluster); break;
            case ID_ADD: listener_->OnPanelCommand(PanelCommand::AddBubble); break;
            case ID_POP: listener_->OnPanelCommand(PanelCommand::PopBubble); break;
            case ID_FULLSCREEN: listener_->OnPanelCommand(PanelCommand::ToggleFullscreen); break;
            case ID_RESETVIEW: listener_->OnPanelCommand(PanelCommand::ResetView); break;
            }
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        HWND c = (HWND)lp;
        SetBkMode(dc, TRANSPARENT);
        COLORREF col = ui::St().text;
        if (std::find(headers_.begin(), headers_.end(), c) != headers_.end()) col = ui::St().header;
        else if (c == help_) col = ui::St().muted;
        SetTextColor(dc, col);
        return (LRESULT)ui::St().panelBrush;
    }
    case WM_VSCROLL: {
        SCROLLINFO si = {sizeof(si), SIF_ALL};
        GetScrollInfo(hwnd_, SB_VERT, &si);
        int pos = scroll_;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= S(24); break;
        case SB_LINEDOWN: pos += S(24); break;
        case SB_PAGEUP: pos -= (int)si.nPage; break;
        case SB_PAGEDOWN: pos += (int)si.nPage; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = contentH_; break;
        }
        ScrollTo(pos);
        return 0;
    }
    case WM_MOUSEWHEEL:
        ScrollTo(scroll_ - GET_WHEEL_DELTA_WPARAM(wp) * S(48) / WHEEL_DELTA);
        return 0;
    case WM_SIZE:
        ScrollTo(scroll_);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}
