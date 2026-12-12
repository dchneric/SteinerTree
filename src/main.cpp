// Steiner trees and soap bubbles: minimal networks and minimal surfaces.
// Win32 + OpenGL 3.3 core, no third-party dependencies.
//
// Source layout:
//   gl/      OpenGL loader, context and shader programs
//   core/    vector and matrix helpers, orbit camera
//   sim/     Steiner tree solver, point layouts, bubble cluster physics
//   render/  GLSL sources and the renderer
//   ui/      Win32 helpers (fonts, DPI)
//   app/     the main window and the control panel

#include "app/AppWindow.h"
#include "ui/UiKit.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    ui::InitStyle();
    AppWindow app;
    return app.Run(inst, show);
}
