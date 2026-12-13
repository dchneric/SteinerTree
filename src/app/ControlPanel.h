// The scrollable side panel of native Win32 widgets. Rows belong to one or
// more modes and only the current mode's rows are shown. It edits AppState
// directly and tells its listener about changes that need action.
#pragma once

#include "app/AppState.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <string>
#include <vector>

enum class PanelCommand {
    ModeChanged, NewPoints, Restart, NewCluster, AddBubble, PopBubble, ToggleFullscreen, ResetView, None,
};

class PanelListener {
public:
    virtual ~PanelListener() = default;
    virtual void OnPanelCommand(PanelCommand cmd) = 0;
};

class ControlPanel {
public:
    static constexpr int kWidth = 330;   // logical px, without the scroll bar

    bool Create(HWND parent, AppState* state, PanelListener* listener);
    HWND Hwnd() const { return hwnd_; }

    void SyncAll();         // every widget from the state
    void Relayout();        // show the current mode's rows
    void SetStatus(const std::wstring& text);
    void SetFullscreenLabel(bool fullscreen);

private:
    struct Item { HWND hw; int x, dy, w, h; };
    struct Row { std::vector<Item> items; int height; unsigned mask; };
    struct Slider {
        const wchar_t* name;
        float* value;
        float lo, hi;
        int decimals;
        PanelCommand cmd;   // sent when the (rounded) value changes
        HWND track = nullptr, label = nullptr;
    };
    struct Check { HWND hw; bool* value; };

    static LRESULT CALLBACK Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT Handle(UINT msg, WPARAM wp, LPARAM lp);
    void Build();
    void BeginRow(unsigned mask, int height);
    void Put(HWND hw, int x, int dy, int w, int h);
    void Header(const wchar_t* text, unsigned mask);
    HWND Combo(const wchar_t* label, int id, unsigned mask, std::initializer_list<const wchar_t*> items);
    void AddSlider(const wchar_t* name, float* value, float lo, float hi, int decimals, PanelCommand cmd, unsigned mask);
    HWND Button(const wchar_t* text, int id, int x, int w);
    void AddCheck(const wchar_t* text, bool* value, int x, int w);
    void SyncSlider(int i);
    void ScrollTo(int pos);
    void UpdateHelp();

    HWND hwnd_ = nullptr;
    AppState* st_ = nullptr;
    PanelListener* listener_ = nullptr;
    std::vector<Row> rows_;
    std::vector<Slider> sliders_;
    std::vector<Check> checks_;
    std::vector<HWND> headers_;
    int scroll_ = 0, contentH_ = 0;
    HWND mode_ = nullptr, layout2_ = nullptr, layout3_ = nullptr, preset_ = nullptr, preset2_ = nullptr, env_ =nullptr, quality_ = nullptr,
         resolution_ = nullptr;
    HWND fullscreen_ = nullptr, status_ = nullptr, help_ = nullptr;
};
