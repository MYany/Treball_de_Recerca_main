#include "ShaderUtils.h"
#include <iostream>

#pragma comment(lib, "d3dcompiler.lib")

bool CompileFromFile(const std::wstring& path, const char* entry, const char* target, CompiledShader& out, std::string* errorLog) {
    UINT flags = 0;
#if defined(_DEBUG)
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
    ComPtr<ID3DBlob> code, err;
    HRESULT hr = D3DCompileFromFile(
        path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entry, target, flags, 0, code.GetAddressOf(), err.GetAddressOf()
    );
    if (FAILED(hr)) {
        if (errorLog && err) (*errorLog) = std::string((const char*)err->GetBufferPointer(), err->GetBufferSize());
        return false;
    }
    out.blob = code;
    return true;
}

bool CreateVSPSAndInputLayout(
    ID3D11Device* device,
    const CompiledShader& vsBlob,
    const CompiledShader& psBlob,
    const D3D11_INPUT_ELEMENT_DESC* il, UINT ilCount,
    ComPtr<ID3D11VertexShader>& outVS,
    ComPtr<ID3D11PixelShader>& outPS,
    ComPtr<ID3D11InputLayout>& outIL
) {
    HRESULT hr = device->CreateVertexShader(vsBlob.blob->GetBufferPointer(), vsBlob.blob->GetBufferSize(), nullptr, outVS.GetAddressOf());
    if (FAILED(hr)) return false;
    hr = device->CreatePixelShader(psBlob.blob->GetBufferPointer(), psBlob.blob->GetBufferSize(), nullptr, outPS.GetAddressOf());
    if (FAILED(hr)) return false;
    hr = device->CreateInputLayout(il, ilCount, vsBlob.blob->GetBufferPointer(), vsBlob.blob->GetBufferSize(), outIL.GetAddressOf());
    return SUCCEEDED(hr);
}
