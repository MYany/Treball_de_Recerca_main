
#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

struct CompiledShader {
    ComPtr<ID3DBlob> blob;
};

bool CompileFromFile(const std::wstring& path, const char* entry, const char* target, CompiledShader& out, std::string* errorLog = nullptr);

bool CreateVSPSAndInputLayout(
    ID3D11Device* device,
    const CompiledShader& vsBlob,
    const CompiledShader& psBlob,
    const D3D11_INPUT_ELEMENT_DESC* il, UINT ilCount,
    ComPtr<ID3D11VertexShader>& outVS,
    ComPtr<ID3D11PixelShader>& outPS,
    ComPtr<ID3D11InputLayout>& outIL
);
