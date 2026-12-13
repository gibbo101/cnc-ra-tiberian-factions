#include "tf_build.h"
#include "tf_radar_cabal.h"
#include "tf_launcher.h"

#include <windows.h>
#include <d3d11.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

const char* const PATCH_FILE = "\\Data\\TF_CABAL_RADAR.BIN";
const char MAGIC[4] = {'T', 'F', 'C', 'R'};
const unsigned MAX_PATCHES = 16;
const unsigned MAX_TEXTURE_SIDE = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;

struct Patch
{
    unsigned X, Y, W, H;
    unsigned char* Pixels; // RGBA as loaded, in the sheet's order once Match_Order has run
};

unsigned SheetWidth = 0;
unsigned SheetHeight = 0;
unsigned PatchCount = 0;
Patch Patches[MAX_PATCHES];
bool PixelsBgra = false;

const void* volatile TextureVtable = NULL;
ID3D11Texture2D* volatile ScannedSheet = NULL; // published by the scan thread, re-checked before use
volatile LONG ScanBusy = 0;

ID3D11Texture2D* LaidSheet = NULL; // the sheet Shown and Backup belong to
ID3D11Texture2D* Backup = NULL;    // the stock pixels under each patch, stacked
bool Shown = false;
bool Wanted = false;

unsigned Read_U32(const unsigned char* at)
{
    unsigned value;
    memcpy(&value, at, 4);
    return value;
}

/*
**	Reads the patches file once, as cabal_radar_textures.py lays it out; false when it is missing or malformed.
*/
bool Load_Patches(void)
{
    static bool tried = false;
    if (tried) {
        return PatchCount > 0;
    }
    tried = true;
    char path[MAX_PATH];
    TF_Own_Mod_Folder(path, sizeof(path));
    if (path[0] == 0 || strlen(path) + strlen(PATCH_FILE) >= sizeof(path)) {
        return false;
    }
    strcat(path, PATCH_FILE);
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    unsigned char* data = (size > 16) ? (unsigned char*)malloc((size_t)size) : NULL;
    bool read = data != NULL && fread(data, 1, (size_t)size, file) == (size_t)size;
    fclose(file);
    unsigned count = read ? Read_U32(data + 12) : 0;
    unsigned width = read ? Read_U32(data + 4) : 0;
    unsigned height = read ? Read_U32(data + 8) : 0;
    if (!read || memcmp(data, MAGIC, 4) != 0 || count == 0 || count > MAX_PATCHES || width > MAX_TEXTURE_SIDE
        || height > MAX_TEXTURE_SIDE || 16 + 16 * (size_t)count > (size_t)size) {
        free(data);
        return false;
    }
    size_t at = 16 + 16 * (size_t)count;
    unsigned stacked = 0;
    for (unsigned i = 0; i < count; i++) {
        const unsigned char* rect = data + 16 + 16 * i;
        Patch p = {Read_U32(rect), Read_U32(rect + 4), Read_U32(rect + 8), Read_U32(rect + 12), data + at};
        stacked += p.H;
        if (p.W == 0 || p.H == 0 || p.W > width || p.H > height || p.X > width - p.W || p.Y > height - p.H
            || stacked > MAX_TEXTURE_SIDE || at + (size_t)p.W * p.H * 4 > (size_t)size) {
            free(data);
            return false;
        }
        at += (size_t)p.W * p.H * 4;
        Patches[i] = p;
    }
    SheetWidth = width;
    SheetHeight = height;
    PatchCount = count;
    return true;
}

/*
**	Puts the patches' pixels in the sheet's byte order, swapping red and blue when it differs from theirs.
*/
void Match_Order(bool bgra)
{
    if (bgra == PixelsBgra) {
        return;
    }
    for (unsigned i = 0; i < PatchCount; i++) {
        unsigned char* px = Patches[i].Pixels;
        for (size_t n = (size_t)Patches[i].W * Patches[i].H; n > 0; n--, px += 4) {
            unsigned char red = px[0];
            px[0] = px[2];
            px[2] = red;
        }
    }
    PixelsBgra = bgra;
}

/*
**	Makes the texture that holds the stock pixels under the patches, one above the next, in the sheet's format.
*/
bool Make_Backup(ID3D11Device* device, DXGI_FORMAT format)
{
    D3D11_TEXTURE2D_DESC desc = {};
    for (unsigned i = 0; i < PatchCount; i++) {
        desc.Width = Patches[i].W > desc.Width ? Patches[i].W : desc.Width;
        desc.Height += Patches[i].H;
    }
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    return SUCCEEDED(device->CreateTexture2D(&desc, NULL, &Backup)) && Backup != NULL;
}

/*
**	Saves the stock pixels under each patch, then writes the patch over them.
*/
void Lay_Patches(ID3D11DeviceContext* context, ID3D11Texture2D* sheet)
{
    unsigned stacked = 0;
    for (unsigned i = 0; i < PatchCount; i++) {
        const Patch& p = Patches[i];
        D3D11_BOX box = {p.X, p.Y, 0, p.X + p.W, p.Y + p.H, 1};
        context->CopySubresourceRegion(Backup, 0, 0, stacked, 0, sheet, 0, &box);
        stacked += p.H;
        context->UpdateSubresource(sheet, 0, &box, p.Pixels, p.W * 4, 0);
    }
}

/*
**	Puts the saved stock pixels back under every patch.
*/
void Restore_Stock(ID3D11DeviceContext* context, ID3D11Texture2D* sheet)
{
    unsigned stacked = 0;
    for (unsigned i = 0; i < PatchCount; i++) {
        const Patch& p = Patches[i];
        D3D11_BOX box = {0, stacked, 0, p.W, stacked + p.H, 1};
        context->CopySubresourceRegion(sheet, 0, p.X, p.Y, 0, Backup, 0, &box);
        stacked += p.H;
    }
}

/*
**	The vtable every Direct3D texture from this process's d3d11.dll shares, read from a 1x1 texture on a throwaway
**	device; NULL when none can be made.
*/
const void* Texture_Vtable(void)
{
    typedef HRESULT(WINAPI * CreateDeviceFn)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*,
                                             UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    HMODULE d3d = GetModuleHandleA("d3d11.dll");
    CreateDeviceFn create = d3d != NULL ? (CreateDeviceFn)GetProcAddress(d3d, "D3D11CreateDevice") : NULL;
    ID3D11Device* device = NULL;
    if (create == NULL
        || FAILED(create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, NULL))) {
        return NULL;
    }
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = 1;
    desc.Height = 1;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* texture = NULL;
    const void* table = NULL;
    if (SUCCEEDED(device->CreateTexture2D(&desc, NULL, &texture)) && texture != NULL) {
        table = *(const void* const*)texture;
        texture->Release();
    }
    device->Release();
    return table;
}

/*
**	True when `size` bytes at `at` lie in one committed, readable region; asks Windows without touching the memory.
*/
bool Readable(const void* at, size_t size)
{
    const DWORD READ = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE
                       | PAGE_EXECUTE_WRITECOPY;
    MEMORY_BASIC_INFORMATION info;
    if ((SIZE_T)at < 0x10000 || VirtualQuery(at, &info, sizeof(info)) != sizeof(info) || info.State != MEM_COMMIT
        || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 || (info.Protect & READ) == 0) {
        return false;
    }
    return (SIZE_T)at + size <= (SIZE_T)info.BaseAddress + info.RegionSize;
}

/*
**	True when `at` holds a texture laid out as the sheet: its size, one mip, sampled, 8-bit RGBA or BGRA. Direct3D
**	is asked only once the whole object lies in readable memory and starts with the texture vtable.
*/
bool Is_Sheet(ID3D11Texture2D* at, const void* table)
{
    const size_t OBJECT_SPAN = 0x200;
    if (table == NULL || !Readable(at, OBJECT_SPAN) || *(const void* const*)at != table) {
        return false;
    }
    D3D11_TEXTURE2D_DESC desc;
    at->GetDesc(&desc);
    bool rgba = desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM || desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    bool bgra = desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    return desc.Width == SheetWidth && desc.Height == SheetHeight && desc.MipLevels == 1 && desc.ArraySize == 1
           && (desc.BindFlags & D3D11_BIND_SHADER_RESOURCE) != 0 && (rgba || bgra);
}

/*
**	Off the game thread: loads the patches, then publishes the one texture laid out as the sheet in the launcher's
**	private memory, or none when two match. Trap: the bulk reads go through ReadProcessMemory, never direct.
*/
DWORD WINAPI Heap_Scan_Thread(LPVOID)
{
    static unsigned char chunk[0x10000];
    if (TextureVtable == NULL) {
        TextureVtable = Texture_Vtable();
    }
    const void* table = TextureVtable;
    ID3D11Texture2D* found = NULL;
    int matches = 0;
    SIZE_T at = 0x10000;
    MEMORY_BASIC_INFORMATION info;
    bool ready = table != NULL && Load_Patches();
    while (ready && VirtualQuery((LPCVOID)at, &info, sizeof(info)) == sizeof(info)) {
        SIZE_T next = (SIZE_T)info.BaseAddress + info.RegionSize;
        if (info.State == MEM_COMMIT && info.Type == MEM_PRIVATE && (info.Protect & PAGE_READWRITE) != 0
            && (info.Protect & PAGE_GUARD) == 0) {
            for (SIZE_T base = (SIZE_T)info.BaseAddress; base < next; base += sizeof(chunk)) {
                SIZE_T got = 0;
                SIZE_T want = (next - base < sizeof(chunk)) ? next - base : sizeof(chunk);
                if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)base, chunk, want, &got)) {
                    continue;
                }
                for (SIZE_T k = 0; k + 4 <= got; k += 4) {
                    if (*(const void* const*)(chunk + k) == table && Is_Sheet((ID3D11Texture2D*)(base + k), table)) {
                        found = (ID3D11Texture2D*)(base + k);
                        matches++;
                    }
                }
            }
        }
        if (next <= at) {
            break;
        }
        at = next;
    }
    if (matches == 1 && Is_Sheet(found, table)) {
        D3D11_TEXTURE2D_DESC desc;
        found->GetDesc(&desc);
        Match_Order(desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
        InterlockedExchangePointer((PVOID volatile*)&ScannedSheet, found);
    }
    InterlockedExchange(&ScanBusy, 0);
    return 0;
}

/*
**	Starts the heap scan on a worker thread, unless one is running.
*/
void Start_Scan(void)
{
    if (InterlockedCompareExchange(&ScanBusy, 1, 0) != 0) {
        return;
    }
    HANDLE thread = CreateThread(NULL, 0, Heap_Scan_Thread, NULL, 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    } else {
        InterlockedExchange(&ScanBusy, 0);
    }
}

/*
**	Lays CABAL in, or puts the stock frames back, as Wanted says; until the sheet is found, starts the search instead.
**	Any sheet other than the one last laid is taken to hold the stock frames.
*/
void Apply(void)
{
    ID3D11Texture2D* sheet = ScannedSheet;
    if (sheet != NULL && !Is_Sheet(sheet, TextureVtable)) {
        sheet = NULL;
    }
    if (sheet != LaidSheet) {
        if (Backup != NULL) {
            Backup->Release();
            Backup = NULL;
        }
        LaidSheet = NULL;
        Shown = false;
    }
    bool const on = Wanted;
    if (on == Shown) {
        return;
    }
    if (sheet == NULL) {
        ScannedSheet = NULL;
        Start_Scan();
        return;
    }
    sheet->AddRef();
    D3D11_TEXTURE2D_DESC desc;
    sheet->GetDesc(&desc);
    ID3D11Device* device = NULL;
    ID3D11DeviceContext* context = NULL;
    sheet->GetDevice(&device);
    if (device != NULL) {
        if (Backup != NULL || Make_Backup(device, desc.Format)) {
            device->GetImmediateContext(&context);
        }
        device->Release();
    }
    if (context != NULL) {
        if (on) {
            Lay_Patches(context, sheet);
        } else {
            Restore_Stock(context, sheet);
        }
        LaidSheet = sheet;
        Shown = on;
        context->Release();
    }
    sheet->Release();
}

} // namespace

void TF_Radar_Cabal_Want(bool on)
{
    Wanted = on;
    Apply();
}
