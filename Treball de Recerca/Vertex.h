
#pragma once
#include <DirectXMath.h>
using namespace DirectX;

struct Vertex {
    DirectX::XMFLOAT3 pos;   // Î»ÖÃ
    DirectX::XMFLOAT2 uv;    // ÎÆÀí×ø±ê
};

struct alignas(16) CBTransform {
    DirectX::XMMATRIX mvp;
};
