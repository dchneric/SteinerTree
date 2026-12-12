#include "ui/UiKit.h"

namespace ui {

static Style gStyle;

void InitStyle() {
    HDC sdc = GetDC(nullptr);
    gStyle.dpi = GetDeviceCaps(sdc, LOGPIXELSY);
    ReleaseDC(nullptr, sdc);
    NONCLIENTMETRICSW ncm = {sizeof(ncm)};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    gStyle.font = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfWeight = FW_SEMIBOLD;
    gStyle.bold = CreateFontIndirectW(&lf);
    LOGFONTW tf = lf;
    tf.lfHeight = tf.lfHeight * 13 / 10;
    tf.lfWeight = FW_BOLD;
    gStyle.title = CreateFontIndirectW(&tf);
    LOGFONTW mf = ncm.lfMessageFont;
    wcscpy_s(mf.lfFaceName, L"Consolas");
    mf.lfWeight = FW_NORMAL;
    gStyle.mono = CreateFontIndirectW(&mf);
    gStyle.panelBrush = CreateSolidBrush(gStyle.panelColor);
}

const Style& St() { return gStyle; }

HWND Ctl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
         HFONT font) {
    HWND hw = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), parent,
                              (HMENU)(INT_PTR)id, (HINSTANCE)GetModuleHandleW(nullptr), nullptr);
    SendMessageW(hw, WM_SETFONT, (WPARAM)(font ? font : gStyle.font), TRUE);
    return hw;
}

void SetCheck(HWND c, bool on) { SendMessageW(c, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
bool IsChecked(HWND c) { return SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED; }

}  // namespace ui
