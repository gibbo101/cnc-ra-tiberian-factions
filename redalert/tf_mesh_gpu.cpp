/*
**	The GPU drawer for unit models drawn live (docs/units-drawn-live.md): the same camera, light and supersampling as
**	tf_mesh_raster.cpp, as D3D11 shaders compiled at start-up, drawn on a deferred context.
*/
#include "tf_mesh_gpu.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <d3dcompiler.h>

namespace {

const char SHADER[] = "cbuffer Pose : register(b0) { float4 Rot; float4 Place; float4 Size; float4 Shadow; float4 T0; float4 T1; float4 T2; };\n"
                      "struct VI { float3 p : POSITION; float3 n : NORMAL; float4 c : COLOR; };\n"
                      "struct VO { float4 pos : SV_Position; float4 c : COLOR; };\n"
                      "VO vs(VI i) {\n"
                      "  float x = i.p.x * Rot.x - i.p.y * Rot.y + Place.x;\n"
                      "  float y = i.p.x * Rot.y + i.p.y * Rot.x + Place.y;\n"
                      "  float z = i.p.z + Place.z;\n"
                      "  float3 m = float3(i.n.x * Rot.x - i.n.y * Rot.y, i.n.x * Rot.y + i.n.y * Rot.x, i.n.z);\n"
                      "  float3 q = float3(x, y, z);\n"
                      "  x = dot(T0.xyz, q); y = dot(T1.xyz, q); z = dot(T2.xyz, q);\n"
                      "  float3 n = float3(dot(T0.xyz, m), dot(T1.xyz, m), dot(T2.xyz, m));\n"
                      "  float sx = Size.x + x * Place.w + Shadow.x * Shadow.w;\n"
                      "  float sy = Size.y - (0.84805 * z + 0.52992 * y) * Place.w + Shadow.y * Shadow.w;\n"
                      "  float d = 0.52992 * z - 0.84805 * y;\n"
                      "  VO o;\n"
                      "  o.pos = float4(sx / Size.z * 2 - 1, 1 - sy / Size.w * 2, saturate(0.5 - d * 0.2), 1);\n"
                      "  float lit = dot(n, float3(-0.451, 0.551, 0.702));\n"
                      "  float fill = dot(n, float3(0, -0.84805, 0.52992));\n"
                      "  float shade = 0.81 * (0.20 + 0.26 * (0.5 + 0.5 * n.z) + 0.62 * max(lit, 0) + 0.15 * max(fill, 0));\n"
                      "  o.c = Shadow.w > 0 ? float4(0, 0, 0, Shadow.z) : float4(saturate(i.c.rgb * shade), 1);\n"
                      "  return o;\n"
                      "}\n"
                      "float4 ps(VO i) : SV_Target { return i.c; }\n";

typedef HRESULT(WINAPI* CompileFn)(LPCVOID,
                                   SIZE_T,
                                   LPCSTR,
                                   const D3D_SHADER_MACRO*,
                                   ID3DInclude*,
                                   LPCSTR,
                                   LPCSTR,
                                   UINT,
                                   UINT,
                                   ID3DBlob**,
                                   ID3DBlob**);

ID3D11VertexShader* Vs = NULL;
ID3D11PixelShader* Ps = NULL;
ID3D11InputLayout* Layout = NULL;
ID3D11Buffer* Constants = NULL;
ID3D11RasterizerState* Raster = NULL;
ID3D11DepthStencilState* Depth = NULL;
ID3D11DepthStencilState* NoDepth = NULL;
ID3D11DeviceContext* Deferred = NULL;
UINT Samples = 1;

/*
**	Compiles one entry point of SHADER; NULL, with the compiler's message in `why`, when it fails.
*/
ID3DBlob* Compile(CompileFn compile, const char* entry, const char* target, char* why, size_t size)
{
    ID3DBlob* code = NULL;
    ID3DBlob* errors = NULL;
    HRESULT hr = compile(SHADER, sizeof(SHADER) - 1, "tf_mesh", NULL, NULL, entry, target, 0, 0, &code, &errors);
    if (FAILED(hr)) {
        snprintf(why,
                 size,
                 "%s: %s",
                 entry,
                 errors != NULL ? (const char*)errors->GetBufferPointer() : "D3DCompile failed");
        code = NULL;
    }
    if (errors != NULL) {
        errors->Release();
    }
    return code;
}

/*
**	A 2D texture of the crop's size, or NULL.
*/
ID3D11Texture2D*
Make_Texture(ID3D11Device* device, UINT w, UINT h, DXGI_FORMAT format, UINT samples, UINT bind)
{
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = samples;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = bind;
    ID3D11Texture2D* texture = NULL;
    return SUCCEEDED(device->CreateTexture2D(&desc, NULL, &texture)) ? texture : NULL;
}

} // namespace

bool TF_Mesh_Gpu_Init(ID3D11Device* device, char* why, size_t size)
{
    HMODULE lib = LoadLibraryA("d3dcompiler_47.dll");
    CompileFn compile = lib != NULL ? (CompileFn)GetProcAddress(lib, "D3DCompile") : NULL;
    if (compile == NULL) {
        snprintf(why, size, "no d3dcompiler_47.dll");
        return false;
    }
    ID3DBlob* vs = Compile(compile, "vs", "vs_4_0", why, size);
    ID3DBlob* ps = vs != NULL ? Compile(compile, "ps", "ps_4_0", why, size) : NULL;
    if (ps == NULL) {
        return false;
    }
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    bool ok = SUCCEEDED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), NULL, &Vs))
              && SUCCEEDED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), NULL, &Ps))
              && SUCCEEDED(device->CreateInputLayout(layout, 3, vs->GetBufferPointer(), vs->GetBufferSize(), &Layout));
    vs->Release();
    ps->Release();

    D3D11_BUFFER_DESC cb = {};
    cb.ByteWidth = 112;
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    rs.MultisampleEnable = TRUE;
    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    ds.DepthFunc = D3D11_COMPARISON_LESS;
    D3D11_DEPTH_STENCIL_DESC off = {};
    off.DepthEnable = FALSE;
    ok = ok && SUCCEEDED(device->CreateDepthStencilState(&off, &NoDepth))
         && SUCCEEDED(device->CreateBuffer(&cb, NULL, &Constants))
         && SUCCEEDED(device->CreateRasterizerState(&rs, &Raster))
         && SUCCEEDED(device->CreateDepthStencilState(&ds, &Depth))
         && SUCCEEDED(device->CreateDeferredContext(0, &Deferred));
    UINT quality = 0;
    Samples = SUCCEEDED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &quality)) && quality > 0
                  ? 4
                  : 1;
    if (!ok) {
        snprintf(why, size, "could not make the shaders, states or deferred context");
    }
    return ok;
}

bool TF_Mesh_Gpu_Upload(ID3D11Device* device, const TfMeshPart& part, TfGpuPart& out)
{
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = (UINT)(part.Vertices.size() * sizeof(TfMeshVertex));
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data = {&part.Vertices[0], 0, 0};
    out.Count = (UINT)part.Vertices.size();
    out.Vertices = NULL;
    return SUCCEEDED(device->CreateBuffer(&desc, &data, &out.Vertices));
}

ID3D11ShaderResourceView* TF_Mesh_Gpu_Draw(ID3D11Device* device,
                                           const TfGpuPart& gpu,
                                           const TfMeshPart& part,
                                           const TfMeshPose& pose,
                                           const short* crop,
                                           bool wait,
                                           double* waited_ms)
{
    UINT w = crop[2] - crop[0], h = crop[3] - crop[1];
    ID3D11Texture2D* target = Make_Texture(device, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, Samples, D3D11_BIND_RENDER_TARGET);
    ID3D11Texture2D* depth = Make_Texture(device, w, h, DXGI_FORMAT_D32_FLOAT, Samples, D3D11_BIND_DEPTH_STENCIL);
    ID3D11Texture2D* result =
        Make_Texture(device, w, h, DXGI_FORMAT_R8G8B8A8_TYPELESS, 1, D3D11_BIND_SHADER_RESOURCE);
    ID3D11RenderTargetView* rtv = NULL;
    ID3D11DepthStencilView* dsv = NULL;
    ID3D11ShaderResourceView* srv = NULL;
    D3D11_SHADER_RESOURCE_VIEW_DESC view = {};
    view.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = 1;
    bool ok = target != NULL && depth != NULL && result != NULL
              && SUCCEEDED(device->CreateRenderTargetView(target, NULL, &rtv))
              && SUCCEEDED(device->CreateDepthStencilView(depth, NULL, &dsv))
              && SUCCEEDED(device->CreateShaderResourceView(result, &view, &srv));

    float constants[28] = {};
    if (ok) {
        float c = cosf(pose.Heading), s = sinf(pose.Heading);
        float pc = cosf(pose.PivotHeading), ps = sinf(pose.PivotHeading);
        float values[16] = {c,
                            s,
                            0,
                            0,
                            part.Pivot[0] * pc - part.Pivot[1] * ps,
                            part.Pivot[0] * ps + part.Pivot[1] * pc,
                            part.Pivot[2],
                            pose.PixelsPerCell,
                            pose.CentreX - crop[0],
                            pose.CentreY - crop[1],
                            (float)w,
                            (float)h,
                            (float)pose.ShadowX,
                            (float)pose.ShadowY,
                            TF_MESH_SHADOW_ALPHA / 255.0f,
                            0};
        memcpy(constants, values, sizeof(values));
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                constants[16 + row * 4 + col] = pose.Tilt[row * 3 + col];
            }
        }
    }
    if (ok) {
        const float clear[4] = {0, 0, 0, 0};
        D3D11_VIEWPORT viewport = {0, 0, (float)w, (float)h, 0, 1};
        UINT stride = sizeof(TfMeshVertex), offset = 0;
        Deferred->ClearRenderTargetView(rtv, clear);
        Deferred->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
        Deferred->OMSetRenderTargets(1, &rtv, dsv);
        Deferred->OMSetBlendState(NULL, NULL, 0xFFFFFFFF);
        Deferred->RSSetState(Raster);
        Deferred->RSSetViewports(1, &viewport);
        Deferred->IASetInputLayout(Layout);
        Deferred->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        Deferred->IASetVertexBuffers(0, 1, &gpu.Vertices, &stride, &offset);
        Deferred->VSSetShader(Vs, NULL, 0);
        Deferred->VSSetConstantBuffers(0, 1, &Constants);
        Deferred->PSSetShader(Ps, NULL, 0);
        bool shadow = pose.ShadowX != 0 || pose.ShadowY != 0;
        for (int pass = shadow ? 0 : 1; ok && pass < 2; ++pass) {
            constants[15] = pass == 0 ? 1.0f : 0.0f;
            D3D11_MAPPED_SUBRESOURCE mapped;
            ok = SUCCEEDED(Deferred->Map(Constants, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped));
            if (ok) {
                memcpy(mapped.pData, constants, sizeof(constants));
                Deferred->Unmap(Constants, 0);
                Deferred->OMSetDepthStencilState(pass == 0 ? NoDepth : Depth, 0);
                Deferred->Draw(gpu.Count, 0);
            }
        }
        if (Samples > 1) {
            Deferred->ResolveSubresource(result, 0, target, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
        } else {
            Deferred->CopyResource(result, target);
        }
        ID3D11CommandList* list = NULL;
        bool recorded = SUCCEEDED(Deferred->FinishCommandList(FALSE, &list));
        if (recorded && !ok) {
            list->Release();
        }
        ok = ok && recorded;
        if (ok) {
            ID3D11DeviceContext* immediate = NULL;
            device->GetImmediateContext(&immediate);
            immediate->ExecuteCommandList(list, TRUE);
            list->Release();
            if (wait) {
                LARGE_INTEGER rate, t0, t1;
                QueryPerformanceFrequency(&rate);
                QueryPerformanceCounter(&t0);
                D3D11_QUERY_DESC qd = {D3D11_QUERY_EVENT, 0};
                ID3D11Query* done = NULL;
                if (SUCCEEDED(device->CreateQuery(&qd, &done))) {
                    immediate->End(done);
                    BOOL finished = FALSE;
                    while (immediate->GetData(done, &finished, sizeof(finished), 0) != S_OK) {
                        Sleep(0);
                    }
                    done->Release();
                }
                QueryPerformanceCounter(&t1);
                *waited_ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)rate.QuadPart;
            }
            immediate->Release();
        }
    }
    if (rtv != NULL) {
        rtv->Release();
    }
    if (dsv != NULL) {
        dsv->Release();
    }
    if (target != NULL) {
        target->Release();
    }
    if (depth != NULL) {
        depth->Release();
    }
    if (result != NULL) {
        result->Release();
    }
    if (!ok && srv != NULL) {
        srv->Release();
        srv = NULL;
    }
    return srv;
}
