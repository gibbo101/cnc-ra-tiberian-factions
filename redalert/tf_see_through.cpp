/*
**	See-through copies of the launcher's own art, made inside ClientG.exe 1.153.745903 (docs/stealth-see-through.md).
**	A marked asset name gets a copy of its tile whose texture is the original's at half alpha.
*/
#include "function.h"
#include "tf_see_through.h"
#include "tf_launcher.h"

#include <cstdio>
#include <cstring>
#include <d3d11.h>
#include <map>
#include <string>
#include <vector>

namespace {

const SIZE_T GET_TILE = 0x174F4E0; // CNC::TileMapClass::Get_Tile(const NameTableRef&, unsigned, bool)
const SIZE_T GET_TILE_CALLS[] = {0x15191E7,
                                 0x15192A5,
                                 0x15193AA,
                                 0x1519445,
                                 0x1519538,
                                 0x1519708,
                                 0x1519749,
                                 0x15198E7,
                                 0x1519B84,
                                 0x151A50D,
                                 0x151AAA1,
                                 0x174F4AB,
                                 0x174FBDA,
                                 0x174FC3E};
const unsigned char GET_TILE_STOCK[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x30, 0xA1, 0x68, 0x80, 0xF8, 0x01};
const SIZE_T TILE_TEXTURE = 0x1749570; // CNC::TileClass's texture, loaded on first use
const unsigned char TILE_TEXTURE_STOCK[] =
    {0x8B, 0x41, 0x0C, 0x8B, 0x51, 0x14}; // two whole movs, moved as they are
const SIZE_T NAME_INTERN = 0x96D820;
const SIZE_T NAME_CHARS = 0x6F06F0;
const SIZE_T DEVICE_GLOBAL = 0x2005120;
const int TILE_BYTES = 0x1C;
const int TILE_ART_WORDS[] = {2, 3, 5}; // the words the texture function reads: texture set, anim, frame
const DWORD BLOCK_MAGIC[] = {0x0EADBEEF, 0xFEADBEEF}; // ClientG's allocator: magic at p-8, size at p-4
const int SCAN_WORDS = 48;
const DWORD RETRY_MS = 250;    // a texture whose view isn't loaded yet is looked at again after this
const DWORD UNUSED_MS = 30000; // a copy not drawn for this long is released
const DWORD SWEEP_MS = 5000; // also how long a replaced copy is kept before it is freed
const float SEE_THROUGH_ALPHA = 136.0f / 255.0f; // just above the launcher's cutoff: TS's TRANSLUCENT50

typedef const void*(__thiscall* GetTileFn)(void* map, void* const* name, unsigned shape, bool report);
typedef void*(__thiscall* TileTextureFn)(const void* tile);
typedef void*(__cdecl* NameInternFn)(const MsvcString* name, int flags);
typedef const char*(__thiscall* NameCharsFn)(void* const* name);
typedef HRESULT(
    WINAPI*
        CompileFn)(LPCVOID, SIZE_T, LPCSTR, const void*, void*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

const char SHADER[] = "Texture2D Art : register(t0);\n"
                      "float4 VS(uint id : SV_VertexID) : SV_Position {\n"
                      "  float2 uv = float2((id << 1) & 2, id & 2);\n"
                      "  return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1); }\n"
                      "float4 PS(float4 p : SV_Position) : SV_Target {\n"
                      "  float4 c = Art.Load(int3(p.xy, 0));\n"
                      "  return float4(c.rgb, c.a * ALPHA); }\n";

struct NameMark
{
    std::string Chars; // the marked entry's name when it was looked at
    void* Base;        // the unmarked name's entry
};

struct TileCopy
{
    void* Copy;
    void* Base; // the unmarked name entry and shape it was looked up by
    unsigned Shape;
};

struct TextureCopy
{
    void* Object;                     // our copy of the launcher texture, with the view swapped
    void* Inner;                      // our copy of the inner object holding the view, or NULL
    void* Vtable;                     // the launcher texture's, so a different object at its address is caught
    int Outer;                        // the texture's word holding the inner object, or -1
    int Slot;                         // the view's word, in the inner object or in the texture
    ID3D11ShaderResourceView* Source; // the launcher's view, held so its address can't be reused while copied
    ID3D11ShaderResourceView* Half;
    DWORD Used;
};

CRITICAL_SECTION Lock;
std::map<void*, NameMark>* Marks = NULL;        // marked name entry -> the unmarked one
std::map<const void*, TileCopy>* CloneOf = NULL; // launcher tile -> our copy of it
std::map<const void*, bool>* Clones = NULL;     // our tile copies
std::map<void*, TextureCopy>* TextureOf = NULL; // launcher texture -> our see-through copy of it
std::map<void*, DWORD>* NextTry = NULL;         // launcher texture whose view wasn't loaded -> when to look again
std::vector<std::pair<TextureCopy, DWORD> >* Retired = NULL; // replaced copies, freed once no frame can hold them
DWORD LastSweep = 0;
void* SrvVtable = NULL;
ID3DBlob* VsCode = NULL;
ID3DBlob* PsCode = NULL;
ID3D11VertexShader* Vs = NULL;
ID3D11PixelShader* Ps = NULL;
ID3D11RasterizerState* Raster = NULL;
ID3D11DeviceContext* Deferred = NULL;
bool GpuFailed = false;
TileTextureFn StockTexture = NULL; // the moved first instructions, then a jump back into the stock function

/*
**	True when the four bytes at `p` can be read.
*/
bool Readable(const void* p)
{
    MEMORY_BASIC_INFORMATION info;
    if (p == NULL || VirtualQuery(p, &info, sizeof(info)) == 0 || info.State != MEM_COMMIT) {
        return false;
    }
    const DWORD ok = PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY;
    return (info.Protect & ok) != 0 && (info.Protect & PAGE_GUARD) == 0;
}

/*
**	The size of a block from ClientG's allocator or the process heap, or 0 when `p` starts neither.
*/
SIZE_T Block_Size(const void* p)
{
    const DWORD* header = (const DWORD*)p - 2;
    if (p != NULL && Readable(header) && Readable(header + 1)) {
        for (DWORD magic : BLOCK_MAGIC) {
            if (header[0] == magic) {
                return header[1];
            }
        }
    }
    HANDLE heap = GetProcessHeap();
    if (p == NULL || !HeapValidate(heap, 0, p)) {
        return 0;
    }
    SIZE_T size = HeapSize(heap, 0, p);
    return size == (SIZE_T)-1 ? 0 : size;
}

/*
**	A copy of a whole block, on the process heap; NULL when `p` isn't a block or is too small to hold `word`.
*/
void* Copy_Block(const void* p, int word)
{
    SIZE_T size = Block_Size(p);
    if (size < (SIZE_T)(word + 1) * sizeof(void*)) {
        return NULL;
    }
    void* copy = HeapAlloc(GetProcessHeap(), 0, size);
    if (copy != NULL) {
        memcpy(copy, p, size);
    }
    return copy;
}

/*
**	The launcher's name entry for `chars`, with a reference this file keeps.
*/
void* Intern_Name(const char* chars)
{
    MsvcString name;
    memset(&name, 0, sizeof(name));
    strncpy(name.buf, chars, sizeof(name.buf) - 1);
    name.size = (unsigned)strlen(name.buf);
    name.capacity = sizeof(name.buf) - 1;
    return ((NameInternFn)NAME_INTERN)(&name, 0);
}

/*
**	The unmarked entry for a marked name. Cached per entry and checked against the entry's name, so an entry the
**	launcher reuses for another name is looked at again.
*/
void* Base_Entry(void* const* name, const char* chars)
{
    std::map<void*, NameMark>::iterator it = Marks->find(*name);
    if (it != Marks->end() && it->second.Chars == chars) {
        return it->second.Base;
    }
    NameMark mark;
    mark.Chars = chars;
    mark.Base = Intern_Name(chars + 1);
    (*Marks)[*name] = mark;
    return mark.Base;
}

/*
**	Learns a shader view's vtable from a 1x1 texture, so a launcher texture's view can be found by it.
*/
bool Learn_Vtables(ID3D11Device* device)
{
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = desc.Height = 1;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* texture = NULL;
    ID3D11ShaderResourceView* view = NULL;
    if (FAILED(device->CreateTexture2D(&desc, NULL, &texture))) {
        return false;
    }
    if (SUCCEEDED(device->CreateShaderResourceView(texture, NULL, &view))) {
        SrvVtable = *(void**)view;
        view->Release();
    }
    texture->Release();
    return SrvVtable != NULL;
}

/*
**	Finds the shader view inside a launcher texture, in the texture itself or one object down. Fills `outer` (-1
**	when in the texture) and `slot`; false when the texture has no view yet.
*/
bool Find_View(void* texture, int* outer, int* slot)
{
    DWORD* words = (DWORD*)texture;
    for (int i = 0; i < SCAN_WORDS && Readable(&words[i]); ++i) {
        void* p = (void*)words[i];
        if (Readable(p) && *(void**)p == SrvVtable) {
            *outer = -1;
            *slot = i;
            return true;
        }
    }
    for (int i = 0; i < SCAN_WORDS && Readable(&words[i]); ++i) {
        DWORD* inner = (DWORD*)words[i];
        if (!Readable(inner)) {
            continue;
        }
        for (int j = 0; j < SCAN_WORDS && Readable(&inner[j]); ++j) {
            void* q = (void*)inner[j];
            if (Readable(q) && *(void**)q == SrvVtable) {
                *outer = i;
                *slot = j;
                return true;
            }
        }
    }
    return false;
}

/*
**	The view a launcher texture holds now at the place a copy was made from.
*/
void* View_Now(void* texture, TextureCopy const& copy)
{
    void** words = (void**)texture;
    if (copy.Outer < 0) {
        return words[copy.Slot];
    }
    void** inner = (void**)words[copy.Outer];
    return inner != NULL ? inner[copy.Slot] : NULL;
}

/*
**	Makes the shaders and the deferred context the copies are drawn with, once; false when they can't be made.
*/
bool Ready_Gpu(ID3D11Device* device)
{
    if (Deferred != NULL) {
        return true;
    }
    if (GpuFailed || VsCode == NULL || PsCode == NULL) {
        return false;
    }
    D3D11_RASTERIZER_DESC raster = {};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    if (FAILED(device->CreateVertexShader(VsCode->GetBufferPointer(), VsCode->GetBufferSize(), NULL, &Vs))
        || FAILED(device->CreatePixelShader(PsCode->GetBufferPointer(), PsCode->GetBufferSize(), NULL, &Ps))
        || FAILED(device->CreateRasterizerState(&raster, &Raster))
        || FAILED(device->CreateDeferredContext(0, &Deferred))) {
        GpuFailed = true;
        return false;
    }
    return true;
}

/*
**	True for the sRGB formats a launcher view can have, so its copy is drawn in the same space.
*/
bool Is_Srgb(DXGI_FORMAT format)
{
    return format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
           || format == DXGI_FORMAT_BC1_UNORM_SRGB || format == DXGI_FORMAT_BC2_UNORM_SRGB
           || format == DXGI_FORMAT_BC3_UNORM_SRGB || format == DXGI_FORMAT_BC7_UNORM_SRGB;
}

/*
**	A half-alpha copy of `source`, drawn on the launcher's device and submitted, not waited for. NULL on failure.
*/
ID3D11ShaderResourceView* Half_Alpha_View(ID3D11Device* device, ID3D11ShaderResourceView* source)
{
    if (!Ready_Gpu(device)) {
        return NULL;
    }
    ID3D11Resource* resource = NULL;
    source->GetResource(&resource);
    D3D11_TEXTURE2D_DESC from = {};
    ((ID3D11Texture2D*)resource)->GetDesc(&from);
    resource->Release();
    D3D11_SHADER_RESOURCE_VIEW_DESC view_desc = {};
    source->GetDesc(&view_desc);

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = from.Width;
    desc.Height = from.Height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = Is_Srgb(view_desc.Format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D* texture = NULL;
    ID3D11RenderTargetView* target = NULL;
    ID3D11ShaderResourceView* view = NULL;
    if (FAILED(device->CreateTexture2D(&desc, NULL, &texture))) {
        return NULL;
    }
    if (FAILED(device->CreateRenderTargetView(texture, NULL, &target))
        || FAILED(device->CreateShaderResourceView(texture, NULL, &view))) {
        if (target != NULL) {
            target->Release();
        }
        texture->Release();
        return NULL;
    }
    D3D11_VIEWPORT port = {0, 0, (float)desc.Width, (float)desc.Height, 0, 1};
    Deferred->OMSetRenderTargets(1, &target, NULL);
    Deferred->RSSetViewports(1, &port);
    Deferred->RSSetState(Raster);
    Deferred->IASetInputLayout(NULL);
    Deferred->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Deferred->VSSetShader(Vs, NULL, 0);
    Deferred->PSSetShader(Ps, NULL, 0);
    Deferred->PSSetShaderResources(0, 1, &source);
    Deferred->OMSetBlendState(NULL, NULL, 0xFFFFFFFF);
    Deferred->Draw(3, 0);
    ID3D11CommandList* list = NULL;
    if (SUCCEEDED(Deferred->FinishCommandList(FALSE, &list))) {
        ID3D11DeviceContext* immediate = NULL;
        device->GetImmediateContext(&immediate);
        immediate->ExecuteCommandList(list, TRUE);
        immediate->Release();
        list->Release();
    }
    target->Release();
    texture->Release();
    return view;
}

/*
**	Frees a texture copy and lets go of both views.
*/
void Release_Copy(TextureCopy& copy)
{
    HANDLE heap = GetProcessHeap();
    copy.Half->Release();
    copy.Source->Release();
    if (copy.Inner != NULL) {
        HeapFree(heap, 0, copy.Inner);
    }
    HeapFree(heap, 0, copy.Object);
}

/*
**	Makes our copy of a launcher texture whose shader view is the half-alpha copy; false when it can't be made yet.
*/
bool Copy_Texture(void* original, TextureCopy* copy)
{
    ID3D11Device* device = *(ID3D11Device**)DEVICE_GLOBAL;
    if (device == NULL || GpuFailed || VsCode == NULL || PsCode == NULL
        || (SrvVtable == NULL && !Learn_Vtables(device))) {
        return false;
    }
    int outer = -1;
    int slot = 0;
    if (!Find_View(original, &outer, &slot)) {
        return false;
    }
    void** words = (void**)original;
    void* inner = outer < 0 ? NULL : words[outer];
    ID3D11ShaderResourceView* source = (ID3D11ShaderResourceView*)(outer < 0 ? words[slot] : ((void**)inner)[slot]);
    // Trap: a copy smaller than its block lets the launcher write past it into the next block's header.
    copy->Object = Copy_Block(original, outer < 0 ? slot : outer);
    copy->Inner = outer < 0 ? NULL : Copy_Block(inner, slot);
    if (copy->Object == NULL || (outer >= 0 && copy->Inner == NULL)) {
        if (copy->Object != NULL) {
            HeapFree(GetProcessHeap(), 0, copy->Object);
        }
        if (copy->Inner != NULL) {
            HeapFree(GetProcessHeap(), 0, copy->Inner);
        }
        return false;
    }
    ID3D11ShaderResourceView* half = Half_Alpha_View(device, source);
    if (half == NULL) {
        HeapFree(GetProcessHeap(), 0, copy->Object);
        if (copy->Inner != NULL) {
            HeapFree(GetProcessHeap(), 0, copy->Inner);
        }
        return false;
    }
    source->AddRef();
    if (outer < 0) {
        ((void**)copy->Object)[slot] = half;
    } else {
        ((void**)copy->Inner)[slot] = half;
        ((void**)copy->Object)[outer] = copy->Inner;
    }
    copy->Vtable = words[0];
    copy->Outer = outer;
    copy->Slot = slot;
    copy->Source = source;
    copy->Half = half;
    return true;
}

/*
**	Frees the copies no draw has asked for lately and those replaced a sweep ago; runs at most every SWEEP_MS.
*/
void Sweep(DWORD now)
{
    if (now - LastSweep < SWEEP_MS) {
        return;
    }
    LastSweep = now;
    for (size_t i = 0; i < Retired->size();) {
        if (now - (*Retired)[i].second >= SWEEP_MS) {
            Release_Copy((*Retired)[i].first);
            (*Retired)[i] = Retired->back();
            Retired->pop_back();
        } else {
            ++i;
        }
    }
    for (std::map<void*, TextureCopy>::iterator it = TextureOf->begin(); it != TextureOf->end();) {
        if (now - it->second.Used > UNUSED_MS) {
            Release_Copy(it->second);
            it = TextureOf->erase(it);
        } else {
            ++it;
        }
    }
    for (std::map<void*, DWORD>::iterator it = NextTry->begin(); it != NextTry->end();) {
        it = (int)(now - it->second) > (int)UNUSED_MS ? NextTry->erase(it) : ++it;
    }
}

/*
**	Our copy of a launcher tile. A tile met again under the same name and shape updates the copy's art words only,
**	since the launcher keeps its own state in the rest; one at a reused address for other art is copied afresh.
*/
const void* Copy_Tile(const void* tile, void* base, unsigned shape)
{
    std::map<const void*, TileCopy>::iterator it = CloneOf->find(tile);
    if (it != CloneOf->end()) {
        if (it->second.Base != base || it->second.Shape != shape) {
            memcpy(it->second.Copy, tile, TILE_BYTES);
            it->second.Base = base;
            it->second.Shape = shape;
        }
        for (int word : TILE_ART_WORDS) {
            ((DWORD*)it->second.Copy)[word] = ((const DWORD*)tile)[word];
        }
        return it->second.Copy;
    }
    void* copy = Block_Size(tile) == TILE_BYTES ? HeapAlloc(GetProcessHeap(), 0, TILE_BYTES) : NULL;
    if (copy == NULL) {
        return tile;
    }
    memcpy(copy, tile, TILE_BYTES);
    TileCopy entry = {copy, base, shape};
    (*CloneOf)[tile] = entry;
    (*Clones)[copy] = true;
    return copy;
}

/*
**	The tile lookup: a marked name gets our copy of its unmarked name's tile. A missing shape gets the launcher's
**	shared fallback tile, which is never copied.
*/
const void* __fastcall Get_Tile(void* map, void*, void* const* name, unsigned shape, bool report)
{
    const GetTileFn stock = (GetTileFn)GET_TILE;
    const char* chars = (name != NULL && *name != NULL) ? ((NameCharsFn)NAME_CHARS)(name) : NULL;
    if (chars == NULL || chars[0] != TF_SEE_THROUGH_MARK || chars[1] == 0) {
        return stock(map, name, shape, report);
    }
    EnterCriticalSection(&Lock);
    void* base = Base_Entry(name, chars);
    LeaveCriticalSection(&Lock);
    const void* tile = stock(map, &base, shape, report);
    if (tile == NULL || stock(map, &base, shape, false) != tile) {
        return tile;
    }
    EnterCriticalSection(&Lock);
    tile = Copy_Tile(tile, base, shape);
    LeaveCriticalSection(&Lock);
    return tile;
}

/*
**	The tile texture: for one of our tile copies, the see-through copy of the launcher's texture, made on first use
**	and made again when the launcher's texture holds another view.
*/
void* __fastcall Tile_Texture(const void* tile)
{
    void* texture = StockTexture(tile);
    if (texture == NULL) {
        return texture;
    }
    DWORD now = GetTickCount();
    EnterCriticalSection(&Lock);
    Sweep(now);
    if (Clones->count(tile) != 0) {
        std::map<void*, TextureCopy>::iterator it = TextureOf->find(texture);
        if (it != TextureOf->end()
            && (*(void**)texture != it->second.Vtable || View_Now(texture, it->second) != it->second.Source)) {
            // Trap: a frame already drawing may hold the old copy, so it is retired, not freed.
            Retired->push_back(std::make_pair(it->second, now));
            TextureOf->erase(it);
            it = TextureOf->end();
        }
        if (it == TextureOf->end()) {
            std::map<void*, DWORD>::iterator wait = NextTry->find(texture);
            TextureCopy copy;
            if ((wait == NextTry->end() || (int)(now - wait->second) >= 0) && Copy_Texture(texture, &copy)) {
                it = TextureOf->insert(std::make_pair(texture, copy)).first;
                if (wait != NextTry->end()) {
                    NextTry->erase(wait);
                }
            } else if (wait == NextTry->end() || (int)(now - wait->second) >= 0) {
                (*NextTry)[texture] = now + RETRY_MS;
            }
        }
        if (it != TextureOf->end()) {
            it->second.Used = now;
            texture = it->second.Object;
        }
    }
    LeaveCriticalSection(&Lock);
    return texture;
}

/*
**	Compiles the copy shaders with ClientG's d3dcompiler_47; false when it is missing or they don't compile.
*/
bool Compile_Shaders(void)
{
    HMODULE compiler = LoadLibraryA("d3dcompiler_47.dll");
    CompileFn compile = compiler != NULL ? (CompileFn)GetProcAddress(compiler, "D3DCompile") : NULL;
    if (compile == NULL) {
        return false;
    }
    char alpha[32];
    snprintf(alpha, sizeof(alpha), "%.6f", SEE_THROUGH_ALPHA);
    struct
    {
        LPCSTR Name;
        LPCSTR Definition;
    } defines[] = {{"ALPHA", alpha}, {NULL, NULL}};
    ID3DBlob* errors = NULL;
    HRESULT vs =
        compile(SHADER, sizeof(SHADER) - 1, "see_through", defines, NULL, "VS", "vs_4_0", 0, 0, &VsCode, &errors);
    if (errors != NULL) {
        errors->Release();
        errors = NULL;
    }
    HRESULT ps =
        compile(SHADER, sizeof(SHADER) - 1, "see_through", defines, NULL, "PS", "ps_4_0", 0, 0, &PsCode, &errors);
    if (errors != NULL) {
        errors->Release();
    }
    return SUCCEEDED(vs) && SUCCEEDED(ps);
}

} // namespace

const char* TF_See_Through_Install(void)
{
    if (memcmp((const void*)GET_TILE, GET_TILE_STOCK, sizeof(GET_TILE_STOCK)) != 0
        || memcmp((const void*)TILE_TEXTURE, TILE_TEXTURE_STOCK, sizeof(TILE_TEXTURE_STOCK)) != 0) {
        return "see-through: unknown launcher build, left alone";
    }
    for (SIZE_T site : GET_TILE_CALLS) {
        if (!TF_Call_Ready(site, GET_TILE)) {
            return "see-through: unknown launcher build, left alone";
        }
    }
    InitializeCriticalSection(&Lock);
    Marks = new std::map<void*, NameMark>();
    CloneOf = new std::map<const void*, TileCopy>();
    Clones = new std::map<const void*, bool>();
    TextureOf = new std::map<void*, TextureCopy>();
    NextTry = new std::map<void*, DWORD>();
    Retired = new std::vector<std::pair<TextureCopy, DWORD> >();
    bool shaders = Compile_Shaders();

    unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (tramp == NULL) {
        return "see-through: could not hook";
    }
    memcpy(tramp, TILE_TEXTURE_STOCK, sizeof(TILE_TEXTURE_STOCK));
    tramp[6] = 0xE9;
    TF_Put_Rel32(tramp + 7, (SIZE_T)(tramp + 11), TILE_TEXTURE + sizeof(TILE_TEXTURE_STOCK));
    FlushInstructionCache(GetCurrentProcess(), tramp, 16);
    StockTexture = (TileTextureFn)tramp;
    for (SIZE_T site : GET_TILE_CALLS) {
        if (!TF_Redirect_Call(site, (SIZE_T)&Get_Tile)) {
            return "see-through: could not hook every tile lookup, marked art may draw as missing";
        }
    }
    unsigned char jump[6] = {0xE9, 0, 0, 0, 0, 0x90};
    TF_Put_Rel32(jump + 1, TILE_TEXTURE + 5, (SIZE_T)&Tile_Texture);
    if (!TF_Write_Own_Code(TILE_TEXTURE, jump, sizeof(jump))) {
        return "see-through: could not hook";
    }
    return shaders ? "see-through: on" : "see-through: on, no shader compiler (marked art draws solid)";
}
