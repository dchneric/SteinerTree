// Small Win32 helpers shared by the window and the control panel.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <string>

namespace ui {

struct Style {
    int dpi = 96;
    HFONT font = nullptr, bold = nullptr, title = nullptr, mono = nullptr;
    HBRUSH panelBrush = nullptr;
    COLORREF panelColor = RGB(248, 249, 251);
    COLORREF text = RGB(32, 34, 40), header = RGB(30, 96, 170), muted = RGB(96, 100, 110);
};

void InitStyle();
const Style& St();
inline int S(int v) { return MulDiv(v, St().dpi, 96); }   // logical px -> device px

// Creates a visible child control at logical (x, y, w, h), DPI-scaled here.
HWND Ctl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
         HFONT font = nullptr);

void SetCheck(HWND c, bool on);
bool IsChecked(HWND c);

}  // namespace ui
