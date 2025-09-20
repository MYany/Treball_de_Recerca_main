#include "Mesh.h"

bool CreateCubeMesh(ID3D11Device* device, Mesh& outMesh) {
    // ¶¥µã

Vertex vertices[] = {
    { { -1.0f, -1.0f, -1.0f }, { 0.0f, 1.0f } }, // 0
    { { -1.0f,  1.0f, -1.0f }, { 0.0f, 0.0f } }, // 1
    { {  1.0f,  1.0f, -1.0f }, { 1.0f, 0.0f } }, // 2
    { {  1.0f, -1.0f, -1.0f }, { 1.0f, 1.0f } }, // 3

    { { -1.0f, -1.0f,  1.0f }, { 0.0f, 1.0f } }, // 4
    { { -1.0f,  1.0f,  1.0f }, { 0.0f, 0.0f } }, // 5
    { {  1.0f,  1.0f,  1.0f }, { 1.0f, 0.0f } }, // 6
    { {  1.0f, -1.0f,  1.0f }, { 1.0f, 1.0f } }, // 7
};


    // Ë÷Òý
    uint16_t indices[] = {
        0,1,2, 0,2,3, // -Z
        4,6,5, 4,7,6, // +Z
        4,5,1, 4,1,0, // -X
        3,2,6, 3,6,7, // +X
        1,5,6, 1,6,2, // +Y
        4,0,3, 4,3,7  // -Y
    };
    outMesh.indexCount = (UINT)_countof(indices);

    // VB
    D3D11_BUFFER_DESC vbd{};
    vbd.ByteWidth = UINT(sizeof(vertices));
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vinit{};
    vinit.pSysMem = vertices;
    HRESULT hr = device->CreateBuffer(&vbd, &vinit, outMesh.vb.GetAddressOf());
    if (FAILED(hr)) return false;

    // IB
    D3D11_BUFFER_DESC ibd{};
    ibd.ByteWidth = UINT(sizeof(indices));
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA iinit{};
    iinit.pSysMem = indices;
    hr = device->CreateBuffer(&ibd, &iinit, outMesh.ib.GetAddressOf());
    if (FAILED(hr)) return false;

    return true;
}
