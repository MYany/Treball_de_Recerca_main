#include <windows.h>
#include "Window.h"
#include "Renderer.h"

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    WindowApp app;
    if (!app.init(hInst, 1280, 720, L"D3D11 Cube")) return -1;

    Renderer renderer;
    if (!renderer.init(app.hwnd(), app.width(), app.height())) return -2;

    return app.run(renderer);
}
