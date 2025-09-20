#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include "Vertex.h"

using Microsoft::WRL::ComPtr;

struct Mesh {
    ComPtr<ID3D11Buffer> vb;
    ComPtr<ID3D11Buffer> ib;
    UINT indexCount = 0;
};

bool CreateCubeMesh(ID3D11Device* device, Mesh& outMesh);
