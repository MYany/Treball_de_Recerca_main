#include "Window.h"
#include "Renderer.h"
#include <DirectXMath.h> // 为了使用 DirectX::XM_PI

static WindowApp* g_app = nullptr;
static Renderer* g_renderer = nullptr;

bool WindowApp::init(HINSTANCE hInst, int width, int height, const wchar_t* title) {
    g_app = this;
    width_ = width;
    height_ = height;

    const wchar_t* CLASS_NAME = L"D3D11CubeWnd";
    WNDCLASS wc{};
    wc.lpfnWndProc = WindowApp::WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClass(&wc);

    RECT r{ 0,0,width,height };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);

    hwnd_ = CreateWindowEx(
        0, CLASS_NAME, title,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        nullptr, nullptr, hInst, nullptr);

    return hwnd_ != nullptr;
}

int WindowApp::run(Renderer& renderer) {
    g_renderer = &renderer;
            
    MSG msg{};
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    while (true) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        QueryPerformanceCounter(&t1);
        float elapsed = float(double(t1.QuadPart - t0.QuadPart) / double(freq.QuadPart));
        renderer.render(elapsed, width_, height_);
    }
}

LRESULT CALLBACK WindowApp::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    // —— 方向键状态（共享于 KEYDOWN / KEYUP）——
    static bool kUp = false, kDown = false, kLeft = false, kRight = false;
    // 旋转速度（弧度/秒）
    const float SPEED_X = DirectX::XM_PI * 0.6f;  // 上下（绕X）
    const float SPEED_Y = DirectX::XM_PI * 0.8f;  // 左右（绕Y）

    switch (msg) {
        // === 添加：方向键控制（按下） ===
    case WM_KEYDOWN: {
        switch (wParam) {
        case VK_UP:    kUp = true;  break;
        case VK_DOWN:  kDown = true;  break;
        case VK_LEFT:  kLeft = true;  break;
        case VK_RIGHT: kRight = true;  break;
        default: break;
        }
        if (g_renderer) {
            float vx = (kUp ? +SPEED_X : 0.0f) + (kDown ? -SPEED_X : 0.0f);
            float vy = (kRight ? +SPEED_Y : 0.0f) + (kLeft ? -SPEED_Y : 0.0f);
            g_renderer->setAngularVel(vx, vy);
        }
        return 0;
    }
                   // === 添加：方向键控制（抬起） ===
    case WM_KEYUP: {
        switch (wParam) {
        case VK_UP:    kUp = false; break;
        case VK_DOWN:  kDown = false; break;
        case VK_LEFT:  kLeft = false; break;
        case VK_RIGHT: kRight = false; break;
        default: break;
        }
        if (g_renderer) {
            float vx = (kUp ? +SPEED_X : 0.0f) + (kDown ? -SPEED_X : 0.0f);
            float vy = (kRight ? +SPEED_Y : 0.0f) + (kLeft ? -SPEED_Y : 0.0f);
            g_renderer->setAngularVel(vx, vy); // 全松开则速度=0 → 立即静止
        }
        return 0;
    }

                 // === 删除：toggleAnimating（去掉鼠标点击切换动画） ===
                 // case WM_LBUTTONDOWN:
                 //     if (g_renderer) g_renderer->toggleAnimating();
                 //     return 0;

    case WM_MOUSEWHEEL: {
        int zDelta = GET_WHEEL_DELTA_WPARAM(wParam);   // 每格 ±120
        if (g_renderer) g_renderer->OnMouseWheel(zDelta);
        return 0;
    }

    case WM_GESTURE: {
        GESTUREINFO gi{}; gi.cbSize = sizeof(gi);
        if (GetGestureInfo((HGESTUREINFO)lParam, &gi)) {
            static double s_lastDist = 0.0;
            if (gi.dwID == GID_ZOOM) {
                if (gi.dwFlags & GF_BEGIN) {
                    s_lastDist = (double)gi.ullArguments;    // 开始时的距离
                }
                else {
                    double cur = (double)gi.ullArguments;
                    if (s_lastDist > 0.0) {
                        float factor = (float)(cur / s_lastDist);
                        if (g_renderer) g_renderer->OnPinchZoom(factor);
                        s_lastDist = cur;
                    }
                }
            }
            CloseGestureInfoHandle((HGESTUREINFO)lParam);
        }
        return 0;
    }

    case WM_SIZE: {
        int w = LOWORD(lParam), h = HIWORD(lParam);
        if (w == 0 || h == 0) break;
        if (g_app) { g_app->width_ = w; g_app->height_ = h; }
        if (g_renderer) {
            if (w == 0 || h == 0) return 0; // 最小化直接返回
            g_renderer->resize(w, h);       // ← 名字要对上
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }



    return DefWindowProc(hwnd, msg, wParam, lParam);
}
