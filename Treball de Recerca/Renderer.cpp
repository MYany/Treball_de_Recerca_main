#include <Windows.h>
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")
#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")

#include <string>

#define TINYOBJLOADER_IMPLEMENTATION

#define CHECK_OK(x, msg) do { if(!(x)) { MessageBoxA(nullptr, msg, "Renderer::init", MB_OK|MB_ICONERROR); return false; } } while(0)
#define CHECK_HR(hr, msg) do { if(FAILED(hr)) { char buf[256]; sprintf_s(buf,"%s (hr=0x%08X)", msg, (unsigned)hr); MessageBoxA(nullptr, buf, "Renderer", MB_OK|MB_ICONERROR); return false; } } while(0)

#include "Renderer.h"
#include "ShaderUtils.h"
#include "tiny_obj_loader.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")


using namespace DirectX;

// ============== 稳定路径工具：从 exe 目录起向上查找 ==================
static bool FileExistsW(const wchar_t* p)
{
    DWORD a = GetFileAttributesW(p);
    return (a != INVALID_FILE_ATTRIBUTES) && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// 从 exe 所在目录开始，最多向上找 N 层，找到 rel（如 L"Assets\\Shaders\\basic_vs.hlsl"）就返回绝对路径
static std::wstring FindUp(const wchar_t* rel, int max_levels = 8)
{
    wchar_t dir[MAX_PATH];
    GetModuleFileNameW(nullptr, dir, MAX_PATH);   // ...\x64\Debug\app.exe
    PathRemoveFileSpecW(dir);                     // ...\x64\Debug

    for (int i = 0; i < max_levels && dir[0]; ++i)
    {
        std::wstring p = dir;
        p += L"\\";
        p += rel;
        if (FileExistsW(p.c_str()))
            return p;

        if (!PathRemoveFileSpecW(dir)) break;     // 往上一层
    }
    return L"";
}
// ====================================================================

static void ShowBlob(const char* title, ID3DBlob* blob) {
    if (!blob) return;
    std::string msg((const char*)blob->GetBufferPointer(),
        (size_t)blob->GetBufferSize());
    MessageBoxA(nullptr, msg.c_str(), title, MB_OK | MB_ICONERROR);
}

bool Renderer::init(HWND hwnd, int width, int height) {
    CHECK_OK(createDeviceAndSwapchain(hwnd, width, height), "createDeviceAndSwapchain FAILED");
    CHECK_OK(createRTVAndDSV(width, height), "createRTVAndDSV FAILED");

    // 统一按 OutDir 的 Assets 层级找资源
    const wchar_t* kObj = L"DarkWoodRoundTable.obj";
    const wchar_t* kObjAltName = L"uploads_files_5775902_DarkWoodRoundTable.obj";


    // OBJ 绝对路径
    std::wstring objPath = FindUp(kObj);
    if (objPath.empty()) objPath = FindUp(kObjAltName);
    if (objPath.empty()) {
        MessageBoxW(nullptr, L"Missing OBJ (DarkWoodRoundTable.obj)", L"Renderer::init", MB_OK | MB_ICONERROR);
        return false;
    }


    CHECK_OK(createShaders(), "createShaders FAILED");
    CHECK_OK(createConstantBuffer(), "createConstantBuffer FAILED");
    CHECK_OK(LoadOBJMesh(objPath, table_), "LoadOBJMesh FAILED");

    // === 加载木材底色贴图 ===
    std::wstring albedo = FindUp(L"wood_table_worn_diff_4k.jpg");
    if (albedo.empty()) albedo = FindUp(L"textures\\wood_table_worn_diff_4k.jpg");
    CHECK_OK(!albedo.empty(), "Missing wood_table_worn_diff_4k.jpg");
    CHECK_OK(LoadTextureWIC(albedo, albedoSRV_), "LoadTextureWIC albedo FAILED");

    // 采样器
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_ANISOTROPIC;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.MaxAnisotropy = 8;
    sd.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
    sd.MinLOD = 0;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    CHECK_HR(device_->CreateSamplerState(&sd, sampler_.GetAddressOf()), "CreateSamplerState");

    return true;
}

bool Renderer::createDeviceAndSwapchain(HWND hwnd, int width, int height) {
    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferDesc.Width = width;
    scd.BufferDesc.Height = height;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.OutputWindow = hwnd;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = 0;
#if defined(_DEBUG)
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    const D3D_FEATURE_LEVEL fls[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL outFL{};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        fls, _countof(fls), D3D11_SDK_VERSION,
        &scd, swapchain_.GetAddressOf(),
        device_.GetAddressOf(), &outFL,
        context_.GetAddressOf()
    );
    if (FAILED(hr)) {
        char buf[128]; sprintf_s(buf, "D3D11CreateDeviceAndSwapChain failed (0x%08X)", (unsigned)hr);
        MessageBoxA(nullptr, buf, "createDeviceAndSwapchain", MB_OK | MB_ICONERROR);
        return false;
    }
    return true;
}

bool Renderer::createRTVAndDSV(int width, int height) {
    // backbuffer -> RTV
    ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT hr = swapchain_->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)backBuffer.GetAddressOf());
    if (FAILED(hr)) return false;

    hr = device_->CreateRenderTargetView(backBuffer.Get(), nullptr, rtv_.GetAddressOf());
    if (FAILED(hr)) return false;

    // depth
    D3D11_TEXTURE2D_DESC dsd{};
    dsd.Width = width;
    dsd.Height = height;
    dsd.MipLevels = 1;
    dsd.ArraySize = 1;
    dsd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsd.SampleDesc.Count = 1;
    dsd.Usage = D3D11_USAGE_DEFAULT;
    dsd.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    hr = device_->CreateTexture2D(&dsd, nullptr, depthTex_.GetAddressOf());
    if (FAILED(hr)) return false;
    hr = device_->CreateDepthStencilView(depthTex_.Get(), nullptr, dsv_.GetAddressOf());
    if (FAILED(hr)) return false;

    // bind + viewport
    ID3D11RenderTargetView* rtvs[] = { rtv_.Get() };
    context_->OMSetRenderTargets(1, rtvs, dsv_.Get());

    viewport_ = {};
    viewport_.Width = (float)width;
    viewport_.Height = (float)height;
    viewport_.MinDepth = 0.0f;
    viewport_.MaxDepth = 1.0f;
    viewport_.TopLeftX = 0.0f;
    viewport_.TopLeftY = 0.0f;
    context_->RSSetViewports(1, &viewport_);
    return true;
}

bool Renderer::createShaders() {
    // 先在 exe 同目录找，再回退到 Assets/Shaders  （注意：行尾不要放反斜杠）
    std::wstring vs_file = FindUp(L"basic_vs.hlsl");
    if (vs_file.empty()) vs_file = FindUp(L"Assets\\Shaders\\basic_vs.hlsl");

    std::wstring ps_file = FindUp(L"basic_ps.hlsl");
    if (ps_file.empty()) ps_file = FindUp(L"Assets\\Shaders\\basic_ps.hlsl");

    // 打印实际使用的 HLSL 路径（便于确认你改的是哪份文件）
    OutputDebugStringW((std::wstring(L"[HLSL] VS = ") + (vs_file.empty() ? L"(empty)" : vs_file) + L"\n").c_str());
    OutputDebugStringW((std::wstring(L"[HLSL] PS = ") + (ps_file.empty() ? L"(empty)" : ps_file) + L"\n").c_str());


    if (vs_file.empty() || ps_file.empty()) {
        MessageBoxW(nullptr, L"shader file not found (basic_vs.hlsl / basic_ps.hlsl)",
            L"createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    UINT compileFlags = D3DCOMPILE_ENABLE_STRICTNESS;
#if _DEBUG
    compileFlags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    const D3D_FEATURE_LEVEL fl = device_->GetFeatureLevel();
    const char* vsTarget =
        fl >= D3D_FEATURE_LEVEL_11_0 ? "vs_5_0" :
        fl >= D3D_FEATURE_LEVEL_10_0 ? "vs_4_0" : "vs_4_0_level_9_3";
    const char* psTarget =
        fl >= D3D_FEATURE_LEVEL_11_0 ? "ps_5_0" :
        fl >= D3D_FEATURE_LEVEL_10_0 ? "ps_4_0" : "ps_4_0_level_9_3";

    ComPtr<ID3DBlob> vsBlob, psBlob, err;

    // ---- 编译 VS：入口 main ----
    HRESULT hr = D3DCompileFromFile(
        vs_file.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "main", vsTarget, compileFlags, 0, &vsBlob, &err);
    if (FAILED(hr)) {
        std::string msg = "VS compile error (entry main)\n";
        if (err) msg.append((const char*)err->GetBufferPointer(), err->GetBufferSize());
        MessageBoxA(nullptr, msg.c_str(), "createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    hr = device_->CreateVertexShader(vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(), nullptr, &vs_);
    if (FAILED(hr)) {
        MessageBoxA(nullptr, "CreateVertexShader failed", "createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    // 顶点仅 POSITION(float3)，需与 VS 输入语义匹配
    D3D11_INPUT_ELEMENT_DESC il[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    hr = device_->CreateInputLayout(il, _countof(il),
        vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(),
        &inputLayout_);
    if (FAILED(hr)) {
        MessageBoxA(nullptr, "CreateInputLayout failed (check VS input & Vertex layout)",
            "createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    // ---- 编译 PS：入口 main ----
    err.Reset();
    hr = D3DCompileFromFile(
        ps_file.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "main", psTarget, compileFlags, 0, &psBlob, &err);
    if (FAILED(hr)) {
        std::string msg = "PS compile error (entry main)\n";
        if (err) msg.append((const char*)err->GetBufferPointer(), err->GetBufferSize());
        MessageBoxA(nullptr, msg.c_str(), "createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    hr = device_->CreatePixelShader(psBlob->GetBufferPointer(),
        psBlob->GetBufferSize(), nullptr, &ps_);
    if (FAILED(hr)) {
        MessageBoxA(nullptr, "CreatePixelShader failed", "createShaders", MB_OK | MB_ICONERROR);
        return false;
    }

    return true;
}



bool Renderer::createConstantBuffer() {
    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(CBTransform);
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    return SUCCEEDED(device_->CreateBuffer(&cbd, nullptr, cb_.GetAddressOf()));
}

void Renderer::resize(int width, int height) {
    if (!swapchain_) return;
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    rtv_.Reset();
    dsv_.Reset();
    depthTex_.Reset();
    swapchain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    createRTVAndDSV(width, height);
}

void Renderer::render(float timeSec, int width, int height) {
    if (!device_ || !context_ || !swapchain_ || !rtv_ || !dsv_) return;
    if (width <= 0 || height <= 0) return;

    const float clear[4] = { 0.06f, 0.08f, 0.12f, 1.0f };
    context_->ClearRenderTargetView(rtv_.Get(), clear);
    context_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    UINT stride = sizeof(Vertex), offset = 0;
    ID3D11Buffer* vb = table_.vb.Get();
    context_->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    context_->IASetIndexBuffer(table_.ib.Get(), DXGI_FORMAT_R32_UINT, 0);
    context_->IASetInputLayout(inputLayout_.Get());
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // ---- 时间步长 ----
    if (prevTime_ < 0.0f) prevTime_ = timeSec;
    float dt = timeSec - prevTime_;
    prevTime_ = timeSec;

    // ================== 输入控制 ==================
    // 物体旋转：↑↓ 控 X；←→ 控 Y
    const float rotSpeed = 1.2f; // 弧度/秒
    if (GetAsyncKeyState(VK_LEFT) & 0x8000) angleY_ -= rotSpeed * dt;
    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) angleY_ += rotSpeed * dt;
    if (GetAsyncKeyState(VK_UP) & 0x8000) angleX_ -= rotSpeed * dt;
    if (GetAsyncKeyState(VK_DOWN) & 0x8000) angleX_ += rotSpeed * dt;

    // 相机移动（保持视线方向恒定）
    static float camY = 0.8f;  // 眼点初始高度
    static float camX = 0.0f;  // 左右平移
    const float moveY = 1.5f;  // W/S 速度（单位/秒）
    const float moveX = 1.5f;  // A/D 速度
    const float eyeZ = -4.0f;  // 与物体的基准距离
    const float eyeMinusAtY = 0.4f; // 眼点与注视点在 Y 轴的固定差（保持俯仰角）

    if (GetAsyncKeyState('W') & 0x8000) camY += moveY * dt;
    if (GetAsyncKeyState('S') & 0x8000) camY -= moveY * dt;
    if (GetAsyncKeyState('A') & 0x8000) camX -= moveX * dt;
    if (GetAsyncKeyState('D') & 0x8000) camX += moveX * dt;

    if (camY < -1.0f) camY = -1.0f;
    if (camY > 3.0f) camY = 3.0f;

    // ================== 矩阵 ==================
    float aspect = (float)width / (float)height;

    // 模型按方向键旋转
    XMMATRIX world =
        XMMatrixScaling(scale_, scale_, scale_) *
        XMMatrixRotationY(angleY_) *
        XMMatrixRotationX(angleX_);

    // 眼点与注视点一起左右/上下平移；保持 eye.y - at.y 恒定 => 俯仰角不变
    XMVECTOR eye = XMVectorSet(camX, camY, eyeZ, 0.0f);
    XMVECTOR at = XMVectorSet(camX, camY - eyeMinusAtY, 0.0f, 0.0f);
    XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

    XMMATRIX view = XMMatrixLookAtLH(eye, at, up);
    XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, aspect, 0.1f, 100.0f);

    CBTransform cb{};
    cb.mvp = XMMatrixTranspose(world * view * proj);
    context_->UpdateSubresource(cb_.Get(), 0, nullptr, &cb, 0, 0);
    ID3D11Buffer* cbs[] = { cb_.Get() };
    context_->VSSetConstantBuffers(0, 1, cbs);

    ID3D11ShaderResourceView* srvs[] = { albedoSRV_.Get() }; // t0
    context_->PSSetShaderResources(0, 1, srvs);
    ID3D11SamplerState* sams[] = { sampler_.Get() };         // s0
    context_->PSSetSamplers(0, 1, sams);

    context_->VSSetShader(vs_.Get(), nullptr, 0);
    context_->PSSetShader(ps_.Get(), nullptr, 0);

    context_->DrawIndexed(table_.indexCount, 0, 0);
    swapchain_->Present(1, 0);
}



bool Renderer::LoadOBJMesh(const std::wstring& pathW, MeshGPU& out) {
    // wstring -> UTF-8
    std::string path;
    {
        int len = WideCharToMultiByte(CP_UTF8, 0, pathW.c_str(), -1, nullptr, 0, nullptr, nullptr);
        if (len <= 0) return false;
        path.resize(len - 1);
        WideCharToMultiByte(CP_UTF8, 0, pathW.c_str(), -1, &path[0], len, nullptr, nullptr);
    }

    tinyobj::ObjReaderConfig config;
    config.triangulate = true;
    tinyobj::ObjReader reader;

    // 让 tinyobj 在 OBJ 同目录里找 .mtl（消掉 material not found 的警告）
    std::string base_dir = path;                     // path 是上面刚转好的 UTF-8 OBJ 路径
    size_t pos = base_dir.find_last_of("/\\");
    if (pos != std::string::npos) base_dir.erase(pos);
    else base_dir.clear();
    config.mtl_search_path = base_dir;               // 关键：指定 .mtl 搜索目录


    if (!reader.ParseFromFile(path, config)) {
        OutputDebugStringA(reader.Error().c_str());
        return false;
    }
    if (!reader.Warning().empty()) {
        OutputDebugStringA(reader.Warning().c_str());
    }

    const auto& attrib = reader.GetAttrib();
    const auto& shapes = reader.GetShapes();

    std::vector<Vertex>   vertices;
    std::vector<uint32_t> indices;

    for (const auto& sh : shapes) {
        size_t index_offset = 0;
        for (size_t f = 0; f < sh.mesh.num_face_vertices.size(); f++) {
            int fv = sh.mesh.num_face_vertices[f]; // 一般=3
            for (int v = 0; v < fv; v++) {
                tinyobj::index_t idx = sh.mesh.indices[index_offset + v];
                Vertex vert{};
                if (idx.vertex_index >= 0) {
                    vert.pos.x = attrib.vertices[3 * idx.vertex_index + 0];
                    vert.pos.y = attrib.vertices[3 * idx.vertex_index + 1];
                    vert.pos.z = attrib.vertices[3 * idx.vertex_index + 2];
                }
                // UV
                if (idx.texcoord_index >= 0 && !attrib.texcoords.empty()) {
                    vert.uv.x = attrib.texcoords[2 * idx.texcoord_index + 0];
                    vert.uv.y = 1.0f - attrib.texcoords[2 * idx.texcoord_index + 1]; // 常见需要翻 V
                }
                else {
                    vert.uv = { 0.0f, 0.0f };
                }

                indices.push_back((uint32_t)vertices.size());
                vertices.push_back(vert);
            }
            index_offset += fv;
        }
    }


    // VB
    D3D11_BUFFER_DESC vbd{};
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbd.ByteWidth = (UINT)(vertices.size() * sizeof(Vertex));
    vbd.Usage = D3D11_USAGE_DEFAULT;
    D3D11_SUBRESOURCE_DATA vinit{ vertices.data(), 0, 0 };
    HRESULT hr = device_->CreateBuffer(&vbd, &vinit, out.vb.GetAddressOf());
    if (FAILED(hr)) return false;

    // IB
    D3D11_BUFFER_DESC ibd{};
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.ByteWidth = (UINT)(indices.size() * sizeof(uint32_t));
    ibd.Usage = D3D11_USAGE_DEFAULT;
    D3D11_SUBRESOURCE_DATA iinit{ indices.data(), 0, 0 };
    hr = device_->CreateBuffer(&ibd, &iinit, out.ib.GetAddressOf());
    if (FAILED(hr)) return false;

    out.indexCount = (UINT)indices.size();
    return true;

}


void Renderer::OnMouseWheel(int delta) {
    // 每一格（120）缩放 10%
    float step = 1.0f + (delta / 120.0f) * 0.10f;
    if (step < 0.1f) step = 0.1f;   // 防御
    scale_ *= step;
    if (scale_ < 0.05f) scale_ = 0.05f;
    if (scale_ > 20.0f) scale_ = 20.0f;
}

void Renderer::OnPinchZoom(float factor) {
    // factor>1 放大，<1 缩小
    if (factor <= 0.0f) return;
    scale_ *= factor;
    if (scale_ < 0.05f) scale_ = 0.05f;
    if (scale_ > 20.0f) scale_ = 20.0f;
}
bool Renderer::LoadTextureWIC(const std::wstring& path,
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& outSRV)
{
    using Microsoft::WRL::ComPtr;

    ComPtr<IWICImagingFactory> fac;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&fac));
    if (FAILED(hr)) return false;

    ComPtr<IWICBitmapDecoder> dec;
    hr = fac->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
        WICDecodeMetadataCacheOnDemand, &dec);
    if (FAILED(hr)) return false;

    ComPtr<IWICBitmapFrameDecode> frame;
    hr = dec->GetFrame(0, &frame);
    if (FAILED(hr)) return false;

    ComPtr<IWICFormatConverter> conv;
    hr = fac->CreateFormatConverter(&conv);
    if (FAILED(hr)) return false;

    hr = conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone, nullptr, 0.0,
        WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) return false;

    UINT w = 0, h = 0;
    conv->GetSize(&w, &h);
    std::vector<uint8_t> pixels(w * h * 4);
    hr = conv->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data());
    if (FAILED(hr)) return false;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = w; td.Height = h;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA srd{ pixels.data(), w * 4, 0 };

    ComPtr<ID3D11Texture2D> tex;
    hr = device_->CreateTexture2D(&td, &srd, &tex);
    if (FAILED(hr)) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = td.Format;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = 1;

    hr = device_->CreateShaderResourceView(tex.Get(), &sd, &outSRV);
    return SUCCEEDED(hr);
}
