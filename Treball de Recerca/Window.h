#pragma once
#include <windows.h>
class Renderer;

class WindowApp {
public:
    bool init(HINSTANCE hInst, int width, int height, const wchar_t* title);
    int  run(Renderer& renderer);

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

    // (可选) getter，供 main 用
    HWND hwnd()   const { return hwnd_; }
    int  width()  const { return width_; }
    int  height() const { return height_; }

private:
    HWND hwnd_ = nullptr;
    int  width_ = 0;
    int  height_ = 0;
};
