#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include <string>
#include "Vertex.h"

using Microsoft::WRL::ComPtr;

// GPU 网格资源：顶点缓冲、索引缓冲、索引数
struct MeshGPU {
    ComPtr<ID3D11Buffer> vb;
    ComPtr<ID3D11Buffer> ib;
    UINT indexCount = 0;
};




class Renderer {
public:
    bool init(HWND hwnd, int width, int height);
    void resize(int width, int height);
    void render(float timeSec, int width, int height);
    void onSize(int newW, int newH) { resize(newW, newH); }
    void OnMouseWheel(int delta);   // 鼠标滚轮
    void OnPinchZoom(float factor); // 触控板捏合（倍率）

    // 方向键控制 —— 角速度（弧度/秒）
    void setAngularVel(float vx, float vy) { velX_ = vx; velY_ = vy; }
    void stop() { velX_ = velY_ = 0.0f; }

    bool LoadTextureWIC(const std::wstring& path,
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& outSRV);

private:
    bool createDeviceAndSwapchain(HWND hwnd, int width, int height);
    bool createRTVAndDSV(int width, int height);
    bool createShaders();
    bool createConstantBuffer();

    // 新增：加载 OBJ → VB/IB
    bool LoadOBJMesh(const std::wstring& path, MeshGPU& out);

private:
    // Core
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swapchain_;
    // Targets
    ComPtr<ID3D11RenderTargetView> rtv_;
    ComPtr<ID3D11Texture2D> depthTex_;
    ComPtr<ID3D11DepthStencilView> dsv_;
    D3D11_VIEWPORT viewport_{};
    // Pipeline
    ComPtr<ID3D11VertexShader> vs_;
    ComPtr<ID3D11PixelShader> ps_;
    ComPtr<ID3D11InputLayout> inputLayout_;
    ComPtr<ID3D11Buffer> cb_;
    // Geometry
    MeshGPU table_;   // ← 桌子网格（替换 cube_）

    // ===== 动画状态 =====
    float prevTime_ = -1.0f;
    float angleX_ = 0.0f;   // 绕 X 轴的累计角度（上/下）
    float angleY_ = 0.0f;   // 绕 Y 轴的累计角度（左/右）

    // 角速度（由方向键设置）
    float velX_ = 0.0f;   // 上正下负
    float velY_ = 0.0f;   // 右正左负

    float scale_ = 1.0f;            // 物体缩放

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> albedoSRV_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState>       sampler_;
};
