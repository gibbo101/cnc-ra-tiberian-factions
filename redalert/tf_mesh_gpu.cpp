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

/*
**	The flat path lights each vertex's colour with the mod's one light. The surfaced path is the HD art's renderer:
**	the light's depth map, the lit atlases at 4x4 per pixel, the outline, the box downsample, then EA's drop shadow
**	or the art's own: its light's shadow on the ground, blurred, over a contact shadow round its footprint.
*/
const char SHADER[] = R"(
cbuffer Pose : register(b0) {
  float4 Rot; float4 Place; float4 Size; float4 Shadow; float4 T0; float4 T1; float4 T2; float4 Light;
  float4 Sun; float4 Beam; float4 Look; float4 Ring; float4 Cast;
};
Texture2D Paint : register(t0);
Texture2D Glow : register(t1);
Texture2D Bevel : register(t2);
Texture2D<float> LightDepth : register(t3);
Texture2D Picture : register(t4);
Texture2D Second : register(t5);
Texture2D Third : register(t6);
SamplerState Linear : register(s0);
static const float3 VIEW = float3(0.0, -0.84805, 0.52992);
static const int MAP = 1024;
static const int SS = 4;
static const float CONTACT_PX = 7.0;
static const float CONTACT_ALPHA = 0.5;
float3 AcrossA() { return normalize(float3(Beam.y, -Beam.x, 0)); }
float3 AcrossB() { return cross(Beam.xyz, AcrossA()); }
struct VI { float3 p : POSITION; float3 n : NORMAL; float4 c : COLOR; };
struct VO { float4 pos : SV_Position; float4 c : COLOR; };
struct LO { float4 pos : SV_Position; float d : TEXCOORD0; };
struct SO { float4 pos : SV_Position; float3 q : TEXCOORD0; float3 s : TEXCOORD1; };
float3 Turn(float3 n) {
  float3 m = float3(n.x * Rot.x - n.y * Rot.y, n.x * Rot.y + n.y * Rot.x, n.z);
  return float3(dot(T0.xyz, m), dot(T1.xyz, m), dot(T2.xyz, m));
}
float3 World(float3 p) {
  return Turn(p) + float3(dot(T0.xyz, Place.xyz), dot(T1.xyz, Place.xyz), dot(T2.xyz, Place.xyz));
}
float4 Screen(float3 q, float throwing) {
  float sx = Size.x + q.x * Place.w + Shadow.x * throwing;
  float sy = Size.y - (0.84805 * q.z + 0.52992 * q.y) * Place.w + Shadow.y * throwing;
  float d = 0.52992 * q.z - 0.84805 * q.y;
  return float4(sx / Size.z * 2 - 1, 1 - sy / Size.w * 2, saturate(0.5 - d * 0.2), 1);
}
VO vs(VI i) {
  float3 n = Turn(i.n);
  VO o;
  o.pos = Screen(World(i.p), Shadow.w);
  float lit = dot(n, float3(-0.451, 0.551, 0.702));
  float fill = dot(n, float3(0, -0.84805, 0.52992));
  float shade = 0.81 * (0.20 + 0.26 * (0.5 + 0.5 * n.z) + 0.62 * max(lit, 0) + 0.15 * max(fill, 0));
  o.c = Shadow.w > 0 ? float4(0, 0, 0, Shadow.z) : float4(saturate(i.c.rgb * shade), 1);
  return o;
}
float4 ps(VO i) : SV_Target { return i.c; }
LO vs_light(VI i) {
  float3 q = World(i.p);
  float half_size = Light.z * MAP / 2;
  float d = dot(q, Beam.xyz);
  LO o;
  o.pos = float4((dot(q, AcrossA()) - Light.x) / half_size, -(dot(q, AcrossB()) - Light.y) / half_size, saturate(0.5 - d * 0.1), 1);
  o.d = d;
  return o;
}
float ps_light(LO i) : SV_Target { return i.d; }
float Shadowed_By(float3 q, float bias) {
  float a = (dot(q, AcrossA()) - Light.x) / Light.z + MAP / 2;
  float b = (dot(q, AcrossB()) - Light.y) / Light.z + MAP / 2;
  float d = dot(q, Beam.xyz) + bias;
  float n = 0;
  [unroll] for (int ob = -1; ob <= 1; ++ob) {
    [unroll] for (int oa = -1; oa <= 1; ++oa) {
      int2 at = int2(floor(a + 0.5 * oa), floor(b + 0.5 * ob));
      if (all(at >= 0) && all(at < MAP) && LightDepth.Load(int3(at, 0)) > d) n += 1;
    }
  }
  return n / 9;
}
float Shadowed(float3 q) { return Shadowed_By(q, Light.w); }
SO vs_surface(VI i, float3 s : TEXCOORD) {
  SO o;
  o.q = World(i.p);
  o.pos = Screen(o.q, 0);
  o.s = s;
  return o;
}
float4 ps_surface(SO i) : SV_Target {
  float4 paint = Paint.Sample(Linear, i.s.xy);
  float4 glow = Glow.Sample(Linear, i.s.xy);
  float4 bevel = Bevel.Sample(Linear, i.s.xy);
  float3 alb = paint.rgb * 255;
  float bump = paint.a * 2 - 1;
  float occ = bevel.a;
  float3 n = normalize(Turn(bevel.rgb * 2 - 1));
  float sh = Shadowed(i.q);
  float sky = Beam.w * (0.5 + 0.5 * n.z) * (1 - occ);
  float amb = Sun.w * (1 - 0.55 * occ);
  float ao = 0.84 + 0.16 * saturate(i.s.z / 12);
  float shade = (amb + sky + Look.x * max(dot(n, Sun.xyz), 0) * (1 - Ring.w * sh)) * ao;
  float fill = saturate(dot(n, VIEW)) * (1 - saturate(n.z)) * (1 - 0.85 * saturate(occ));
  float3 col = alb * shade + glow.rgb * 255 + alb * (Look.y * fill);
  col *= clamp(1 + 0.3 * bump, 0.55, 1.35);
  float glint = saturate(dot(n, normalize(Sun.xyz + VIEW)));
  col += Look.z * pow(glint, Look.w) * (1 - 0.9 * sh) * glow.a * 255 * float3(1, 0.92, 0.78);
  return float4(col / 255, 1);
}
float4 vs_full(uint id : SV_VertexID) : SV_Position {
  float2 t = float2((id << 1) & 2, id & 2);
  return float4(t * float2(2, -2) + float2(-1, 1), 0, 1);
}
float ps_edge(float4 pos : SV_Position) : SV_Target {
  int2 at = int2(pos.xy);
  int ring = (int)Ring.z;
  float h = ring + 1;
  for (int dx = -ring; dx <= ring; ++dx) {
    if (Picture.Load(int3(at.x + dx, at.y, 0)).a > 0.5) h = min(h, abs(dx));
  }
  return (ring + 1 - h) / 16;
}
float4 Gather(int2 at, float ground) {
  at *= SS;
  int radius = (int)Ring.z;
  float4 sum = 0;
  for (int y = 0; y < SS; ++y) {
    for (int x = 0; x < SS; ++x) {
      int2 s = at + int2(x, y);
      float4 c = Picture.Load(int3(s, 0));
      if (c.a > 0.5) {
        sum += float4(c.rgb, 1);
      } else {
        bool ring = false;
        for (int dy = -radius; dy <= radius; ++dy) {
          ring = ring || (radius + 1 - round(Second.Load(int3(s.x, s.y + dy, 0)).r * 16) + abs(dy) <= radius);
        }
        float a = ring ? max(ground, 0.55) : ground;
        sum += float4(ring ? 28.0 / 255 * a : 0, ring ? 28.0 / 255 * a : 0, ring ? 28.0 / 255 * a : 0, a);
      }
    }
  }
  return sum / (SS * SS);
}
float4 ps_finish(float4 pos : SV_Position) : SV_Target { return Gather(int2(pos.xy), 0); }
float4 ps_finish_cast(float4 pos : SV_Position) : SV_Target {
  float4 f = Gather(int2(pos.xy), Third.Load(int3(int2(pos.xy), 0)).r);
  return f.a > 0 ? float4(f.rgb / f.a, f.a) : float4(0, 0, 0, 0);
}
float Gauss(int k) { return exp(-k * k / 18.0) / 7.50888; }
float ps_spread(float4 pos : SV_Position) : SV_Target {
  int2 at = int2(pos.xy) - int2(Shadow.xy);
  float s = 0;
  for (int k = -9; k <= 9; ++k) {
    if (Picture.Load(int3(at.x - k, at.y, 0)).a > 0.5 / 255) s += Gauss(k);
  }
  return s;
}
float4 ps_settle(float4 pos : SV_Position) : SV_Target {
  int2 at = int2(pos.xy);
  float s = 0;
  if (Shadow.z > 0) {
    for (int k = -9; k <= 9; ++k) s += Gauss(k) * Second.Load(int3(at.x, at.y - k, 0)).r;
  }
  s *= Shadow.z;
  float4 f = Picture.Load(int3(at, 0));
  float a = f.a + s * (1 - f.a);
  return a > 0 ? float4(f.rgb / a, a) : float4(0, 0, 0, 0);
}
VO vs_foot(VI i) {
  VO o;
  o.pos = Screen(World(i.p), 0);
  o.c = 1;
  return o;
}
float4 ps_foot(VO i) : SV_Target { return 1; }
float3 Ground(float2 at) {
  float c = (Size.y - at.y) / Place.w;
  float3 a = float3((at.x - Size.x) / Place.w, 0.52992 * c, 0.84805 * c);
  float3 v = float3(0, -0.84805, 0.52992);
  float3 n = Turn(float3(0, 0, 1));
  return a + v * dot(n, World(float3(0, 0, 0)) - a) / dot(n, v);
}
float ps_ground(float4 pos : SV_Position) : SV_Target {
  float2 at = floor(pos.xy);
  float s = 0;
  for (int y = 0; y < SS; ++y) {
    for (int x = 0; x < SS; ++x) s += Shadowed_By(Ground(at + (float2(x, y) + 0.5) / SS), Cast.y);
  }
  return s / (SS * SS);
}
float Gauss_Cast(int k) { return exp(-k * k / 4.5) / 3.75994; }
float4 ps_across(float4 pos : SV_Position) : SV_Target {
  int2 at = int2(pos.xy);
  float s = 0;
  float d = 99;
  for (int k = -7; k <= 7; ++k) {
    if (abs(k) <= 5) s += Gauss_Cast(k) * Second.Load(int3(at.x + k, at.y, 0)).r;
    if (Picture.Load(int3(at.x + k, at.y, 0)).r > 0.5) d = min(d, abs(k));
  }
  return float4(s, d, 0, 0);
}
float ps_cast(float4 pos : SV_Position) : SV_Target {
  int2 at = int2(pos.xy);
  float s = 0;
  float d2 = 1e4;
  for (int k = max(-7, -at.y); k <= min(7, (int)Size.w - 1 - at.y); ++k) {
    float2 across = Second.Load(int3(at.x, at.y + k, 0)).rg;
    if (abs(k) <= 5) s += Gauss_Cast(k) * across.x;
    d2 = min(d2, across.y * across.y + k * k);
  }
  return max(s * Cast.z, pow(saturate(1 - sqrt(d2) / CONTACT_PX), 1.5) * CONTACT_ALPHA);
}
)";

const int LIGHT_MAP = 1024;
const int SS = 4;
const int CONSTANTS = 52;
const float CAST_BIAS = 0.8f; // harvrender.py's ground shadow test, in the art's pixels
const float CAST_ALPHA = 0.70f;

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

/*
**	A render target kept between draws, grown when a draw needs more room.
*/
struct Scratch
{
    ID3D11Texture2D* Texture;
    ID3D11RenderTargetView* Target;
    ID3D11DepthStencilView* Depth;
    ID3D11ShaderResourceView* View;
    UINT W, H;
};

enum Pass
{
    PASS_LIGHT,
    PASS_SURFACE,
    PASS_EDGE,
    PASS_FINISH,
    PASS_SPREAD,
    PASS_SETTLE,
    PASS_FOOT,
    PASS_GROUND,
    PASS_ACROSS,
    PASS_CAST,
    PASS_FINISH_CAST,
    PASSES
};

const char* const PASS_VS[PASSES] = {"vs_light",
                                     "vs_surface",
                                     "vs_full",
                                     "vs_full",
                                     "vs_full",
                                     "vs_full",
                                     "vs_foot",
                                     "vs_full",
                                     "vs_full",
                                     "vs_full",
                                     "vs_full"};
const char* const PASS_PS[PASSES] = {"ps_light",
                                     "ps_surface",
                                     "ps_edge",
                                     "ps_finish",
                                     "ps_spread",
                                     "ps_settle",
                                     "ps_foot",
                                     "ps_ground",
                                     "ps_across",
                                     "ps_cast",
                                     "ps_finish_cast"};

ID3D11VertexShader* Vs = NULL;
ID3D11PixelShader* Ps = NULL;
ID3D11InputLayout* Layout = NULL;
ID3D11InputLayout* SurfaceLayout = NULL;
ID3D11VertexShader* PassVs[PASSES] = {};
ID3D11PixelShader* PassPs[PASSES] = {};
ID3D11Buffer* Constants = NULL;
ID3D11RasterizerState* Raster = NULL;
ID3D11RasterizerState* PlainRaster = NULL;
ID3D11DepthStencilState* Depth = NULL;
ID3D11DepthStencilState* NoDepth = NULL;
ID3D11SamplerState* Linear = NULL;
ID3D11DeviceContext* Deferred = NULL;
UINT Samples = 1;
Scratch LightMap = {}, LightDepthMap = {}, Picture = {}, PictureDepth = {}, Edge = {}, Frame = {}, Spread = {},
        Foot = {}, Across = {};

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

template <class T> void Release(T*& p)
{
    if (p != NULL) {
        p->Release();
        p = NULL;
    }
}

/*
**	Makes `s` at least w x h: a colour target with a shader view, or a depth target; false when it can't.
*/
bool Fit(ID3D11Device* device, Scratch& s, UINT w, UINT h, DXGI_FORMAT format, bool depth)
{
    if (s.Texture != NULL && s.W >= w && s.H >= h) {
        return true;
    }
    w = s.W > w ? s.W : w;
    h = s.H > h ? s.H : h;
    Release(s.Target);
    Release(s.Depth);
    Release(s.View);
    Release(s.Texture);
    s.Texture = Make_Texture(
        device, w, h, format, 1, depth ? D3D11_BIND_DEPTH_STENCIL : D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
    bool ok = s.Texture != NULL
              && (depth ? SUCCEEDED(device->CreateDepthStencilView(s.Texture, NULL, &s.Depth))
                        : SUCCEEDED(device->CreateRenderTargetView(s.Texture, NULL, &s.Target))
                              && SUCCEEDED(device->CreateShaderResourceView(s.Texture, NULL, &s.View)));
    s.W = ok ? w : 0;
    s.H = ok ? h : 0;
    if (!ok) {
        Release(s.Target);
        Release(s.Depth);
        Release(s.View);
        Release(s.Texture);
    }
    return ok;
}

/*
**	The pose's constants: heading, placed pivot and scale, crop, shadow throw, tilt rows, the light map's frame, a
**	TFM2 part's look and its cast shadow.
*/
void Pose_Constants(const TfMeshPart& part, const TfMeshPose& pose, const short* crop, float constants[CONSTANTS])
{
    UINT w = crop[2] - crop[0], h = crop[3] - crop[1];
    float c = cosf(pose.Heading), s = sinf(pose.Heading);
    float pc = cosf(pose.PivotHeading), ps = sinf(pose.PivotHeading);
    float place[3] = {part.Pivot[0] * pc - part.Pivot[1] * ps, part.Pivot[0] * ps + part.Pivot[1] * pc, part.Pivot[2]};
    float values[16] = {c,
                        s,
                        0,
                        0,
                        place[0],
                        place[1],
                        place[2],
                        pose.PixelsPerCell,
                        pose.CentreX - crop[0],
                        pose.CentreY - crop[1],
                        (float)w,
                        (float)h,
                        (float)pose.ShadowX,
                        (float)pose.ShadowY,
                        TF_MESH_SHADOW_ALPHA / 255.0f,
                        0};
    memset(constants, 0, CONSTANTS * sizeof(float));
    memcpy(constants, values, sizeof(values));
    float centre[3];
    for (int row = 0; row < 3; ++row) {
        centre[row] = 0;
        for (int col = 0; col < 3; ++col) {
            constants[16 + row * 4 + col] = pose.Tilt[row * 3 + col];
            centre[row] += pose.Tilt[row * 3 + col] * place[col];
        }
    }
    if (part.Surface.empty()) {
        return;
    }
    const float* beam = &part.Look[4];
    float across = sqrtf(beam[0] * beam[0] + beam[1] * beam[1]);
    float a[3] = {beam[1] / across, -beam[0] / across, 0};
    float b[3] = {beam[1] * a[2] - beam[2] * a[1], beam[2] * a[0] - beam[0] * a[2], beam[0] * a[1] - beam[1] * a[0]};
    constants[28] = centre[0] * a[0] + centre[1] * a[1] + centre[2] * a[2];
    constants[29] = centre[0] * b[0] + centre[1] * b[1] + centre[2] * b[2];
    constants[30] = part.Look[12];
    constants[31] = part.Look[13];
    memcpy(&constants[32], part.Look, sizeof(part.Look));
    if (pose.Cast && !part.Footprint.empty()) {
        constants[48] = 1;
        constants[49] = CAST_BIAS / pose.PixelsPerCell;
        constants[50] = CAST_ALPHA;
    }
}

bool Set_Constants(const float constants[CONSTANTS])
{
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(Deferred->Map(Constants, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        return false;
    }
    memcpy(mapped.pData, constants, CONSTANTS * sizeof(float));
    Deferred->Unmap(Constants, 0);
    return true;
}

/*
**	Sets one full-screen pass drawing into `target` over w x h, reading `first` and `second`.
*/
void Full_Pass(Pass pass, ID3D11RenderTargetView* target, UINT w, UINT h, Scratch* first, Scratch* second)
{
    ID3D11ShaderResourceView* none[2] = {NULL, NULL};
    Deferred->PSSetShaderResources(4, 2, none);
    Deferred->OMSetRenderTargets(1, &target, NULL);
    D3D11_VIEWPORT viewport = {0, 0, (float)w, (float)h, 0, 1};
    Deferred->RSSetViewports(1, &viewport);
    Deferred->VSSetShader(PassVs[pass], NULL, 0);
    Deferred->PSSetShader(PassPs[pass], NULL, 0);
    ID3D11ShaderResourceView* views[2] = {first != NULL ? first->View : NULL, second != NULL ? second->View : NULL};
    Deferred->PSSetShaderResources(4, 2, views);
    Deferred->Draw(3, 0);
}

/*
**	Records a TFM2 part's draw into `result`, w x h: its light map, its lit surface at SS x SS per pixel, the outline,
**	the downsample and the drop or cast shadow; false when a scratch target can't be made.
*/
bool Record_Surfaced(ID3D11Device* device,
                     const TfGpuPart& gpu,
                     const float constants[CONSTANTS],
                     UINT w,
                     UINT h,
                     ID3D11RenderTargetView* result)
{
    UINT sw = w * SS, sh = h * SS;
    if (!Fit(device, LightMap, LIGHT_MAP, LIGHT_MAP, DXGI_FORMAT_R32_FLOAT, false)
        || !Fit(device, LightDepthMap, LIGHT_MAP, LIGHT_MAP, DXGI_FORMAT_D32_FLOAT, true)
        || !Fit(device, Picture, sw, sh, DXGI_FORMAT_R16G16B16A16_FLOAT, false)
        || !Fit(device, PictureDepth, sw, sh, DXGI_FORMAT_D32_FLOAT, true)
        || !Fit(device, Edge, sw, sh, DXGI_FORMAT_R8_UNORM, false)
        || !Fit(device, Frame, w, h, DXGI_FORMAT_R16G16B16A16_FLOAT, false)
        || !Fit(device, Spread, w, h, DXGI_FORMAT_R16_FLOAT, false)) {
        return false;
    }
    bool cast = constants[48] > 0 && gpu.Footprint != NULL;
    if (cast
        && (!Fit(device, Foot, w, h, DXGI_FORMAT_R8_UNORM, false)
            || !Fit(device, Across, w, h, DXGI_FORMAT_R16G16_FLOAT, false))) {
        return false;
    }
    const float empty[4] = {0, 0, 0, 0};
    const float far_away[4] = {-1e30f, 0, 0, 0};
    Deferred->ClearRenderTargetView(LightMap.Target, far_away);
    Deferred->ClearDepthStencilView(LightDepthMap.Depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
    Deferred->ClearRenderTargetView(Picture.Target, empty);
    Deferred->ClearDepthStencilView(PictureDepth.Depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
    Deferred->ClearRenderTargetView(Edge.Target, empty);
    Deferred->ClearRenderTargetView(Frame.Target, empty);
    Deferred->ClearRenderTargetView(Spread.Target, empty);
    Deferred->ClearRenderTargetView(result, empty);
    Deferred->OMSetBlendState(NULL, NULL, 0xFFFFFFFF);
    Deferred->RSSetState(PlainRaster);
    Deferred->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Deferred->VSSetConstantBuffers(0, 1, &Constants);
    Deferred->PSSetConstantBuffers(0, 1, &Constants);
    Deferred->PSSetSamplers(0, 1, &Linear);
    if (!Set_Constants(constants)) {
        return false;
    }

    D3D11_VIEWPORT light = {0, 0, (float)LIGHT_MAP, (float)LIGHT_MAP, 0, 1};
    UINT stride = sizeof(TfMeshVertex), offset = 0;
    Deferred->OMSetRenderTargets(1, &LightMap.Target, LightDepthMap.Depth);
    Deferred->OMSetDepthStencilState(Depth, 0);
    Deferred->RSSetViewports(1, &light);
    Deferred->IASetInputLayout(Layout);
    Deferred->IASetVertexBuffers(0, 1, &gpu.Vertices, &stride, &offset);
    Deferred->VSSetShader(PassVs[PASS_LIGHT], NULL, 0);
    Deferred->PSSetShader(PassPs[PASS_LIGHT], NULL, 0);
    Deferred->Draw(gpu.Count, 0);

    D3D11_VIEWPORT big = {0, 0, (float)sw, (float)sh, 0, 1};
    ID3D11Buffer* streams[2] = {gpu.Vertices, gpu.Surface};
    UINT strides[2] = {sizeof(TfMeshVertex), 12}, offsets[2] = {0, 0};
    Deferred->OMSetRenderTargets(1, &Picture.Target, PictureDepth.Depth);
    Deferred->RSSetViewports(1, &big);
    Deferred->IASetInputLayout(SurfaceLayout);
    Deferred->IASetVertexBuffers(0, 2, streams, strides, offsets);
    Deferred->VSSetShader(PassVs[PASS_SURFACE], NULL, 0);
    Deferred->PSSetShader(PassPs[PASS_SURFACE], NULL, 0);
    ID3D11ShaderResourceView* surface[4] = {gpu.Atlases[0], gpu.Atlases[1], gpu.Atlases[2], LightMap.View};
    Deferred->PSSetShaderResources(0, 4, surface);
    Deferred->Draw(gpu.Count, 0);

    Deferred->OMSetDepthStencilState(NoDepth, 0);
    Deferred->IASetInputLayout(NULL);
    Full_Pass(PASS_EDGE, Edge.Target, sw, sh, &Picture, NULL);
    if (cast) {
        Deferred->ClearRenderTargetView(Foot.Target, empty);
        Deferred->ClearRenderTargetView(Across.Target, empty);
        D3D11_VIEWPORT small = {0, 0, (float)w, (float)h, 0, 1};
        Deferred->OMSetRenderTargets(1, &Foot.Target, NULL);
        Deferred->RSSetViewports(1, &small);
        Deferred->IASetInputLayout(Layout);
        Deferred->IASetVertexBuffers(0, 1, &gpu.Footprint, &stride, &offset);
        Deferred->VSSetShader(PassVs[PASS_FOOT], NULL, 0);
        Deferred->PSSetShader(PassPs[PASS_FOOT], NULL, 0);
        Deferred->Draw(gpu.FootprintCount, 0);
        Deferred->IASetInputLayout(NULL);
        Full_Pass(PASS_GROUND, Spread.Target, w, h, NULL, NULL);
        Full_Pass(PASS_ACROSS, Across.Target, w, h, &Foot, &Spread);
        Full_Pass(PASS_CAST, Foot.Target, w, h, NULL, &Across);
        Deferred->OMSetRenderTargets(1, &result, NULL);
        Deferred->PSSetShaderResources(6, 1, &Foot.View);
        Full_Pass(PASS_FINISH_CAST, result, w, h, &Picture, &Edge);
        ID3D11ShaderResourceView* none = NULL;
        Deferred->PSSetShaderResources(6, 1, &none);
        return true;
    }
    Full_Pass(PASS_FINISH, Frame.Target, w, h, &Picture, &Edge);
    if (constants[12] != 0 || constants[13] != 0) {
        Full_Pass(PASS_SPREAD, Spread.Target, w, h, &Frame, NULL);
    } else {
        float none[CONSTANTS];
        memcpy(none, constants, sizeof(none));
        none[14] = 0;
        if (!Set_Constants(none)) {
            return false;
        }
    }
    Full_Pass(PASS_SETTLE, result, w, h, &Frame, &Spread);
    return true;
}

/*
**	Records a TFM1 part's draw into `target` (multisampled): its offset black silhouette, then its lit colours.
*/
bool Record_Flat(const TfGpuPart& gpu, float constants[CONSTANTS], UINT w, UINT h, ID3D11RenderTargetView* target,
                 ID3D11DepthStencilView* depth)
{
    const float clear[4] = {0, 0, 0, 0};
    D3D11_VIEWPORT viewport = {0, 0, (float)w, (float)h, 0, 1};
    UINT stride = sizeof(TfMeshVertex), offset = 0;
    Deferred->ClearRenderTargetView(target, clear);
    Deferred->ClearDepthStencilView(depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
    Deferred->OMSetRenderTargets(1, &target, depth);
    Deferred->OMSetBlendState(NULL, NULL, 0xFFFFFFFF);
    Deferred->RSSetState(Raster);
    Deferred->RSSetViewports(1, &viewport);
    Deferred->IASetInputLayout(Layout);
    Deferred->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Deferred->IASetVertexBuffers(0, 1, &gpu.Vertices, &stride, &offset);
    Deferred->VSSetShader(Vs, NULL, 0);
    Deferred->VSSetConstantBuffers(0, 1, &Constants);
    Deferred->PSSetShader(Ps, NULL, 0);
    bool shadow = constants[12] != 0 || constants[13] != 0;
    for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
        constants[15] = pass == 0 ? 1.0f : 0.0f;
        if (!Set_Constants(constants)) {
            return false;
        }
        Deferred->OMSetDepthStencilState(pass == 0 ? NoDepth : Depth, 0);
        Deferred->Draw(gpu.Count, 0);
    }
    return true;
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
        Release(vs);
        return false;
    }
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    bool ok = SUCCEEDED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), NULL, &Vs))
              && SUCCEEDED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), NULL, &Ps))
              && SUCCEEDED(device->CreateInputLayout(layout, 3, vs->GetBufferPointer(), vs->GetBufferSize(), &Layout));
    vs->Release();
    ps->Release();
    for (int i = 0; ok && i < PASSES; ++i) {
        ID3DBlob* pv = Compile(compile, PASS_VS[i], "vs_4_0", why, size);
        ID3DBlob* pp = pv != NULL ? Compile(compile, PASS_PS[i], "ps_4_0", why, size) : NULL;
        ok = pp != NULL
             && SUCCEEDED(device->CreateVertexShader(pv->GetBufferPointer(), pv->GetBufferSize(), NULL, &PassVs[i]))
             && SUCCEEDED(device->CreatePixelShader(pp->GetBufferPointer(), pp->GetBufferSize(), NULL, &PassPs[i]));
        if (ok && i == PASS_SURFACE) {
            ok = SUCCEEDED(
                device->CreateInputLayout(layout, 4, pv->GetBufferPointer(), pv->GetBufferSize(), &SurfaceLayout));
        }
        Release(pv);
        Release(pp);
        if (!ok) {
            return false;
        }
    }

    D3D11_BUFFER_DESC cb = {};
    cb.ByteWidth = CONSTANTS * sizeof(float);
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    rs.MultisampleEnable = TRUE;
    D3D11_RASTERIZER_DESC plain = rs;
    plain.MultisampleEnable = FALSE;
    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    ds.DepthFunc = D3D11_COMPARISON_LESS;
    D3D11_DEPTH_STENCIL_DESC off = {};
    off.DepthEnable = FALSE;
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    ok = ok && SUCCEEDED(device->CreateDepthStencilState(&off, &NoDepth))
         && SUCCEEDED(device->CreateBuffer(&cb, NULL, &Constants))
         && SUCCEEDED(device->CreateRasterizerState(&rs, &Raster))
         && SUCCEEDED(device->CreateRasterizerState(&plain, &PlainRaster))
         && SUCCEEDED(device->CreateDepthStencilState(&ds, &Depth))
         && SUCCEEDED(device->CreateSamplerState(&sd, &Linear))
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
    out.Vertices = out.Surface = out.Footprint = NULL;
    out.FootprintCount = 0;
    memset(out.Atlases, 0, sizeof(out.Atlases));
    bool ok = SUCCEEDED(device->CreateBuffer(&desc, &data, &out.Vertices));
    if (!ok || part.Surface.empty()) {
        return ok;
    }
    if (!part.Footprint.empty()) {
        D3D11_BUFFER_DESC fd = desc;
        fd.ByteWidth = (UINT)(part.Footprint.size() * sizeof(TfMeshVertex));
        D3D11_SUBRESOURCE_DATA foot = {&part.Footprint[0], 0, 0};
        ok = SUCCEEDED(device->CreateBuffer(&fd, &foot, &out.Footprint));
        out.FootprintCount = ok ? (UINT)part.Footprint.size() : 0;
    }
    desc.ByteWidth = (UINT)(part.Surface.size() * sizeof(float));
    D3D11_SUBRESOURCE_DATA surface = {&part.Surface[0], 0, 0};
    ok = SUCCEEDED(device->CreateBuffer(&desc, &surface, &out.Surface));
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = part.TextureW;
    td.Height = part.TextureH;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    size_t bytes = (size_t)part.TextureW * part.TextureH * 4;
    for (int i = 0; ok && i < TF_MESH_ATLASES; ++i) {
        D3D11_SUBRESOURCE_DATA pixels = {&part.Atlases[i * bytes], part.TextureW * 4, 0};
        ID3D11Texture2D* texture = NULL;
        ok = SUCCEEDED(device->CreateTexture2D(&td, &pixels, &texture))
             && SUCCEEDED(device->CreateShaderResourceView(texture, NULL, &out.Atlases[i]));
        Release(texture);
    }
    return ok;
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
    bool surfaced = gpu.Surface != NULL;
    ID3D11Texture2D* target =
        surfaced ? NULL : Make_Texture(device, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, Samples, D3D11_BIND_RENDER_TARGET);
    ID3D11Texture2D* depth =
        surfaced ? NULL : Make_Texture(device, w, h, DXGI_FORMAT_D32_FLOAT, Samples, D3D11_BIND_DEPTH_STENCIL);
    ID3D11Texture2D* result =
        Make_Texture(device,
                     w,
                     h,
                     DXGI_FORMAT_R8G8B8A8_TYPELESS,
                     1,
                     surfaced ? D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET : D3D11_BIND_SHADER_RESOURCE);
    ID3D11RenderTargetView* rtv = NULL;
    ID3D11DepthStencilView* dsv = NULL;
    ID3D11ShaderResourceView* srv = NULL;
    D3D11_SHADER_RESOURCE_VIEW_DESC view = {};
    view.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = 1;
    D3D11_RENDER_TARGET_VIEW_DESC into = {};
    into.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    into.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    bool ok = result != NULL && SUCCEEDED(device->CreateShaderResourceView(result, &view, &srv));
    if (surfaced) {
        ok = ok && SUCCEEDED(device->CreateRenderTargetView(result, &into, &rtv));
    } else {
        ok = ok && target != NULL && depth != NULL && SUCCEEDED(device->CreateRenderTargetView(target, NULL, &rtv))
             && SUCCEEDED(device->CreateDepthStencilView(depth, NULL, &dsv));
    }

    float constants[CONSTANTS];
    if (ok) {
        Pose_Constants(part, pose, crop, constants);
        ok = surfaced ? Record_Surfaced(device, gpu, constants, w, h, rtv)
                      : Record_Flat(gpu, constants, w, h, rtv, dsv);
        if (ok && !surfaced) {
            if (Samples > 1) {
                Deferred->ResolveSubresource(result, 0, target, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
            } else {
                Deferred->CopyResource(result, target);
            }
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
    Release(rtv);
    Release(dsv);
    Release(target);
    Release(depth);
    Release(result);
    if (!ok) {
        Release(srv);
    }
    return srv;
}
