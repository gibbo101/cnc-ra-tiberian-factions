/*
**	Compressed sprite art inside ClientG.exe 1.153.745903 (docs/sprite-memory.md). The pack holds BC7 blocks for
**	the frames of the mod's ZIPs; a frame whose CRC still matches is never unzipped, and its texture is BC7.
*/
#include "function.h"
#include "tf_compressed_art.h"
#include "tf_bc7.h"
#include "tf_launcher.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <d3d11.h>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

const SIZE_T CREATE_DEVICE_SLOT = 0x1BEB02C; // ClientG's import of D3D11CreateDevice
const SIZE_T DEVICE_GLOBAL = 0x2005120;
const int CREATE_TEXTURE_2D = 5;
const int CREATE_SRV = 7;

const SIZE_T MOUNT_TGA_CALL = 0xB4130B; // the mount loop's unzip of a .tga member
const SIZE_T MOUNT_META_CALL = 0xB413CA;
const SIZE_T UNZ_READ = 0xC70E90;
const int MOUNT_MEMBER = -0x814;   // the member's name, in the mount's frame
const int MOUNT_ZIP_PATH = -0x410; // the ZIP's path as the launcher's file system names it
const int MOUNT_CRC = -0x9BC;      // the member's CRC, from unzGetCurrentFileInfo
const int ENTRY_SIZE = 0x20;

const SIZE_T TGA_CALL_A = 0xFC6FC4; // the TGA dispatcher's calls of the uncompressed loader
const SIZE_T TGA_CALL_B = 0xFC70CD;
const SIZE_T TGA_UNCOMPRESSED = 0xFC74C0;
const int TGA_STREAM_NAME = 0x2C / 4;
const int IMAGE_WIDTH = 0x18;
const int IMAGE_HEIGHT = 0x1C;
const int IMAGE_BPP = 0x20;
const int IMAGE_PIXELS = 0x28;
const SIZE_T GAME_ALLOC = 0x950A10;
const SIZE_T GAME_FREE = 0x950A40;

const char PACK_MAGIC[4] = {'T', 'F', 'B', '7'};
const unsigned PACK_VERSION = 1;
const unsigned TGA_HEADER_SIZE = 18;
const unsigned char STUB_MARK[4] = {'T', 'F', 'B', '7'}; // in the stub header's origin fields, which loaders ignore

typedef HRESULT(WINAPI* CreateDeviceFn)(IDXGIAdapter*,
                                        D3D_DRIVER_TYPE,
                                        HMODULE,
                                        UINT,
                                        const D3D_FEATURE_LEVEL*,
                                        UINT,
                                        UINT,
                                        ID3D11Device**,
                                        D3D_FEATURE_LEVEL*,
                                        ID3D11DeviceContext**);
typedef HRESULT(STDMETHODCALLTYPE* CreateTextureFn)(ID3D11Device*,
                                                    const D3D11_TEXTURE2D_DESC*,
                                                    const D3D11_SUBRESOURCE_DATA*,
                                                    ID3D11Texture2D**);
typedef HRESULT(STDMETHODCALLTYPE* CreateSrvFn)(ID3D11Device*,
                                                ID3D11Resource*,
                                                const D3D11_SHADER_RESOURCE_VIEW_DESC*,
                                                ID3D11ShaderResourceView**);
typedef int(__cdecl* UnzReadFn)(void* zip, void* buf, unsigned len, int zero);
typedef char(__thiscall* TgaLoadFn)(void* image, void* stream, const unsigned char* header, int to_rgba, int header_only);
typedef const char*(__thiscall* StreamNameFn)(void* stream);
typedef void*(__cdecl* AllocFn)(size_t size);
typedef void(__cdecl* FreeFn)(void* p);

struct PackFrame
{
    unsigned Width;
    unsigned Height;
    unsigned Offset;
    unsigned Size;
    unsigned Crc;
    unsigned TgaSize;
    bool HasCrop;
    int Crop[4];
};

/*
**	The mount loop's state on one thread: the ZIP it is reading, the frames it stubbed and the .meta files it read
**	before their frame.
*/
struct MountState
{
    std::string Zip;
    std::set<std::string> Stubbed;
    std::set<std::string> MetaFirst;
};

/*
**	A stub frame waiting for its texture, kept by its blank pixels: the frame it stands for and the thread that
**	loaded it.
*/
struct PendingFrame
{
    const PackFrame* Frame;
    DWORD Thread;
};

CRITICAL_SECTION Lock;
HANDLE Pack = INVALID_HANDLE_VALUE;
unsigned PackData = 0;
std::map<std::string, PackFrame>* PackFrames = NULL;
std::map<DWORD, MountState>* Mounts = NULL;
std::map<const void*, PendingFrame>* Pending = NULL;
bool Installed = false;
bool DeviceTakesBc7 = false;

CreateDeviceFn StockCreateDevice = NULL;
CreateTextureFn StockCreateTexture = NULL;
CreateSrvFn StockCreateSrv = NULL;

/*
**	A frame's key as the pack stores it: its path under SRGB, upper case, backslashes, no leading backslash.
*/
std::string Frame_Key(const char* folder, const char* member)
{
    std::string key;
    const char* p = folder;
    for (const char* s = folder; *s != '\0'; s++) {
        if (_strnicmp(s, "SRGB\\", 5) == 0) {
            p = s + 5;
        }
    }
    for (; *p != '\0'; p++) {
        key += (char)toupper((unsigned char)(*p == '/' ? '\\' : *p));
    }
    if (key.size() > 4 && key.compare(key.size() - 4, 4, ".ZIP") == 0) {
        key.erase(key.size() - 4);
    }
    if (member != NULL) {
        key += '\\';
        for (const char* m = member; *m != '\0'; m++) {
            key += (char)toupper((unsigned char)(*m == '/' ? '\\' : *m));
        }
    }
    size_t lead = key.find_first_not_of('\\');
    return lead == std::string::npos ? std::string() : key.substr(lead);
}

/*
**	Opens Data/TFBC7.PAK beside this DLL and reads its index, keeping only frames whose blocks lie inside the file;
**	false leaves the launcher's loading as it is.
*/
bool Load_Pack(void)
{
    char path[MAX_PATH];
    HMODULE self = NULL;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)&Load_Pack,
                            &self)
        || GetModuleFileNameA(self, path, sizeof(path)) == 0) {
        return false;
    }
    char* slash = strrchr(path, '\\');
    if (slash == NULL || (size_t)(slash - path) + sizeof("\\TFBC7.PAK") > sizeof(path)) {
        return false;
    }
    strcpy(slash, "\\TFBC7.PAK");
    Pack = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (Pack == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER size = {};
    unsigned header[4];
    DWORD got = 0;
    if (!GetFileSizeEx(Pack, &size) || size.HighPart != 0 || !ReadFile(Pack, header, sizeof(header), &got, NULL)
        || got != sizeof(header) || memcmp(header, PACK_MAGIC, sizeof(PACK_MAGIC)) != 0 || header[1] != PACK_VERSION
        || header[2] == 0 || header[3] < sizeof(header) + header[2] || header[3] > size.LowPart) {
        CloseHandle(Pack);
        Pack = INVALID_HANDLE_VALUE;
        return false;
    }
    std::vector<char> index(header[2] + 1);
    if (!ReadFile(Pack, index.data(), header[2], &got, NULL) || got != header[2]) {
        CloseHandle(Pack);
        Pack = INVALID_HANDLE_VALUE;
        return false;
    }
    index[header[2]] = '\0';
    PackData = header[3];
    unsigned data_size = size.LowPart - PackData;
    PackFrames = new std::map<std::string, PackFrame>();
    char* line = index.data();
    while (line != NULL && *line != '\0') {
        char* next = strchr(line, '\n');
        if (next != NULL) {
            *next++ = '\0';
        }
        char key[MAX_PATH];
        PackFrame f = {};
        int fields = sscanf(line,
                            "%259s %u %u %u %u %x %u %d %d %d %d",
                            key,
                            &f.Width,
                            &f.Height,
                            &f.Offset,
                            &f.Size,
                            &f.Crc,
                            &f.TgaSize,
                            &f.Crop[0],
                            &f.Crop[1],
                            &f.Crop[2],
                            &f.Crop[3]);
        if ((fields == 7 || fields == 11) && f.Width % 4 == 0 && f.Height % 4 == 0 && f.Width <= 0xFFFF
            && f.Height <= 0xFFFF && f.Size == (f.Width / 4) * (f.Height / 4) * 16 && f.Offset <= data_size
            && f.Size <= data_size - f.Offset) {
            f.HasCrop = fields == 11;
            (*PackFrames)[key] = f;
        }
        line = next;
    }
    return !PackFrames->empty();
}

/*
**	Reads one frame's blocks from the pack; any thread.
*/
bool Read_Blocks(const PackFrame* frame, std::vector<unsigned char>& blocks)
{
    blocks.resize(frame->Size);
    OVERLAPPED at = {};
    at.Offset = PackData + frame->Offset;
    DWORD got = 0;
    EnterCriticalSection(&Lock);
    bool ok = ReadFile(Pack, blocks.data(), frame->Size, &got, &at) && got == frame->Size;
    LeaveCriticalSection(&Lock);
    return ok;
}

/*
**	Replaces a frame's .meta, in the launcher's read buffer, with its crop widened to the padded frame the pack
**	holds; it keeps its length.
*/
void Rewrite_Meta(const PackFrame* frame, unsigned char* meta, unsigned size)
{
    std::string text((const char*)meta, size);
    size_t at = text.find("\"size\"");
    size_t open = at == std::string::npos ? std::string::npos : text.find('[', at);
    int width = 0, height = 0;
    if (open == std::string::npos || sscanf(text.c_str() + open, "[%d , %d", &width, &height) != 2) {
        return;
    }
    char fresh[160];
    int n = snprintf(fresh,
                     sizeof(fresh),
                     "{\"size\":[%d,%d],\"crop\":[%d,%d,%d,%d]}",
                     width,
                     height,
                     frame->Crop[0],
                     frame->Crop[1],
                     frame->Crop[2],
                     frame->Crop[3]);
    if (n > 0 && (unsigned)n <= size) {
        memcpy(meta, fresh, n);
        memset(meta + n, ' ', size - n);
    }
}

/*
**	This thread's mount state, reset when the mount moves to another ZIP; call holding Lock.
*/
MountState& Mount_State(const char* zip_path)
{
    MountState& state = (*Mounts)[GetCurrentThreadId()];
    if (state.Zip != zip_path) {
        state.Zip = zip_path;
        state.Stubbed.clear();
        state.MetaFirst.clear();
    }
    return state;
}

} // namespace

/*
**	The mount loop's unzip of one member. A .tga the pack holds with the same CRC and size becomes a marked
**	18-byte header, and its .meta gets the padded crop; everything else unzips as the launcher does.
*/
extern "C" int __cdecl TF_Compressed_Art_Mount_Read(void* zip,
                                                    unsigned char* buf,
                                                    unsigned len,
                                                    int zero,
                                                    unsigned char* mount_ebp,
                                                    unsigned char* entry)
{
    if (!Installed || !DeviceTakesBc7) {
        return ((UnzReadFn)UNZ_READ)(zip, buf, len, zero);
    }
    const char* member = (const char*)(mount_ebp + MOUNT_MEMBER);
    const char* zip_path = (const char*)(mount_ebp + MOUNT_ZIP_PATH);
    size_t name_len = strlen(member);
    bool tga = name_len > 4 && _stricmp(member + name_len - 4, ".tga") == 0;
    bool meta = name_len > 5 && _stricmp(member + name_len - 5, ".meta") == 0;
    if (!tga && !meta) {
        return ((UnzReadFn)UNZ_READ)(zip, buf, len, zero);
    }
    std::string key = Frame_Key(zip_path, member);
    if (meta) {
        key.replace(key.size() - 5, 5, ".TGA");
    }
    std::map<std::string, PackFrame>::const_iterator found = PackFrames->find(key);
    const PackFrame* f = found == PackFrames->end() ? NULL : &found->second;

    if (meta) {
        int got = ((UnzReadFn)UNZ_READ)(zip, buf, len, zero);
        if (got == (int)len && f != NULL && f->HasCrop) {
            EnterCriticalSection(&Lock);
            MountState& state = Mount_State(zip_path);
            if (state.Stubbed.count(key) != 0) {
                Rewrite_Meta(f, buf, len);
            } else {
                state.MetaFirst.insert(key);
            }
            LeaveCriticalSection(&Lock);
        }
        return got;
    }

    unsigned crc = *(const unsigned*)(mount_ebp + MOUNT_CRC);
    EnterCriticalSection(&Lock);
    MountState& state = Mount_State(zip_path);
    bool stub = f != NULL && f->Crc == crc && f->TgaSize == len && len >= TGA_HEADER_SIZE
                && !(f->HasCrop && state.MetaFirst.count(key) != 0);
    if (stub) {
        state.Stubbed.insert(key);
    }
    LeaveCriticalSection(&Lock);
    if (!stub) {
        return ((UnzReadFn)UNZ_READ)(zip, buf, len, zero);
    }

    unsigned char header[TGA_HEADER_SIZE] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0x28};
    memcpy(header + 8, STUB_MARK, sizeof(STUB_MARK));
    header[12] = (unsigned char)(f->Width & 0xFF);
    header[13] = (unsigned char)(f->Width >> 8);
    header[14] = (unsigned char)(f->Height & 0xFF);
    header[15] = (unsigned char)(f->Height >> 8);
    memcpy(buf, header, sizeof(header));
    *(unsigned*)(entry + ENTRY_SIZE) = TGA_HEADER_SIZE;
    return TGA_HEADER_SIZE;
}

namespace {

/*
**	The uncompressed TGA loader. A stub frame loads header-only with blank pixels, and the texture made from
**	those pixels takes the pack's blocks.
*/
char __fastcall Tga_Load(void* image, void*, void* stream, const unsigned char* header, int to_rgba, int header_only)
{
    TgaLoadFn stock = (TgaLoadFn)TGA_UNCOMPRESSED;
    if (header_only || !Installed || header == NULL || memcmp(header + 8, STUB_MARK, sizeof(STUB_MARK)) != 0) {
        return stock(image, stream, header, to_rgba, header_only);
    }
    const char* name = ((StreamNameFn)(*(void***)stream)[TGA_STREAM_NAME])(stream);
    std::map<std::string, PackFrame>::const_iterator found = PackFrames->find(Frame_Key(name != NULL ? name : "", NULL));
    char ok = stock(image, stream, header, to_rgba, 1);
    unsigned char* img = (unsigned char*)image;
    if (!ok || found == PackFrames->end() || *(unsigned*)(img + IMAGE_WIDTH) != found->second.Width
        || *(unsigned*)(img + IMAGE_HEIGHT) != found->second.Height) {
        return 0;
    }
    size_t bytes = (size_t)found->second.Width * found->second.Height * *(unsigned*)(img + IMAGE_BPP);
    void** pixels = (void**)(img + IMAGE_PIXELS);
    if (*pixels != NULL) {
        ((FreeFn)GAME_FREE)(*pixels);
    }
    *pixels = ((AllocFn)GAME_ALLOC)(bytes);
    if (*pixels == NULL) {
        return 0;
    }
    memset(*pixels, 0, bytes);
    PendingFrame waiting = {&found->second, GetCurrentThreadId()};
    EnterCriticalSection(&Lock);
    (*Pending)[*pixels] = waiting;
    LeaveCriticalSection(&Lock);
    return 1;
}

/*
**	The stub frame a new texture is made from: matched by its pixels, else the latest one loaded on this thread
**	at the texture's size; removed from the waiting list.
*/
const PackFrame* Take_Pending(const D3D11_TEXTURE2D_DESC* desc, const void* pixels)
{
    const PackFrame* f = NULL;
    EnterCriticalSection(&Lock);
    std::map<const void*, PendingFrame>::iterator it = Pending->find(pixels);
    if (it == Pending->end()) {
        DWORD thread = GetCurrentThreadId();
        for (it = Pending->begin(); it != Pending->end(); ++it) {
            if (it->second.Thread == thread && it->second.Frame->Width == desc->Width
                && it->second.Frame->Height == desc->Height) {
                break;
            }
        }
    }
    if (it != Pending->end()) {
        f = it->second.Frame;
        Pending->erase(it);
    }
    LeaveCriticalSection(&Lock);
    return f;
}

/*
**	The device's CreateTexture2D. A texture made from a stub frame's pixels is made BC7 from the pack, or from
**	the blocks decoded here when the device refuses BC7 or the description isn't the launcher's usual.
*/
HRESULT STDMETHODCALLTYPE Create_Texture(ID3D11Device* device,
                                         const D3D11_TEXTURE2D_DESC* desc,
                                         const D3D11_SUBRESOURCE_DATA* init,
                                         ID3D11Texture2D** out)
{
    const PackFrame* f = desc != NULL && init != NULL ? Take_Pending(desc, init->pSysMem) : NULL;
    std::vector<unsigned char> blocks;
    if (f == NULL || desc->Width != f->Width || desc->Height != f->Height || !Read_Blocks(f, blocks)) {
        return StockCreateTexture(device, desc, init, out);
    }
    if (desc->Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB && desc->MipLevels == 1 && desc->ArraySize == 1) {
        D3D11_TEXTURE2D_DESC bc7 = *desc;
        bc7.Format = DXGI_FORMAT_BC7_UNORM_SRGB;
        D3D11_SUBRESOURCE_DATA data = {blocks.data(), (f->Width / 4) * 16, 0};
        HRESULT hr = StockCreateTexture(device, &bc7, &data, out);
        if (SUCCEEDED(hr)) {
            return hr;
        }
    }
    std::vector<unsigned char> rgba((size_t)f->Width * f->Height * 4);
    TF_BC7_Decode(blocks.data(), f->Width, f->Height, rgba.data(), f->Width * 4);
    D3D11_SUBRESOURCE_DATA pixels = *init;
    pixels.pSysMem = rgba.data();
    pixels.SysMemPitch = f->Width * 4;
    return StockCreateTexture(device, desc, &pixels, out);
}

/*
**	The device's CreateShaderResourceView: the launcher names RGBA8 for every sprite, so a BC7 texture's view
**	takes the texture's own format.
*/
HRESULT STDMETHODCALLTYPE Create_Srv(ID3D11Device* device,
                                     ID3D11Resource* resource,
                                     const D3D11_SHADER_RESOURCE_VIEW_DESC* desc,
                                     ID3D11ShaderResourceView** out)
{
    if (desc == NULL || resource == NULL || desc->Format != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
        || desc->ViewDimension != D3D11_SRV_DIMENSION_TEXTURE2D) {
        return StockCreateSrv(device, resource, desc, out);
    }
    D3D11_RESOURCE_DIMENSION kind = D3D11_RESOURCE_DIMENSION_UNKNOWN;
    resource->GetType(&kind);
    if (kind != D3D11_RESOURCE_DIMENSION_TEXTURE2D) {
        return StockCreateSrv(device, resource, desc, out);
    }
    D3D11_TEXTURE2D_DESC texture;
    ((ID3D11Texture2D*)resource)->GetDesc(&texture);
    if (texture.Format != DXGI_FORMAT_BC7_UNORM_SRGB) {
        return StockCreateSrv(device, resource, desc, out);
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC fixed = *desc;
    fixed.Format = DXGI_FORMAT_BC7_UNORM_SRGB;
    return StockCreateSrv(device, resource, &fixed, out);
}

/*
**	True when the device makes a small BC7 texture and its view; asked before any ZIP is mounted.
*/
bool Device_Takes_Bc7(ID3D11Device* device)
{
    unsigned char block[16] = {0x40};
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = 4;
    desc.Height = 4;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_BC7_UNORM_SRGB;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data = {block, 16, 0};
    ID3D11Texture2D* texture = NULL;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture)) || texture == NULL) {
        return false;
    }
    ID3D11ShaderResourceView* view = NULL;
    D3D11_SHADER_RESOURCE_VIEW_DESC view_desc = {};
    view_desc.Format = DXGI_FORMAT_BC7_UNORM_SRGB;
    view_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    view_desc.Texture2D.MipLevels = 1;
    bool ok = SUCCEEDED(device->CreateShaderResourceView(texture, &view_desc, &view)) && view != NULL;
    if (view != NULL) {
        view->Release();
    }
    texture->Release();
    return ok;
}

/*
**	Hooks the device class's texture and view calls once, after checking the device takes BC7.
*/
void Hook_Device(ID3D11Device* device)
{
    EnterCriticalSection(&Lock);
    if (device == NULL || StockCreateTexture != NULL || !Device_Takes_Bc7(device)) {
        LeaveCriticalSection(&Lock);
        return;
    }
    void** vtable = *(void***)device;
    StockCreateTexture = (CreateTextureFn)vtable[CREATE_TEXTURE_2D];
    StockCreateSrv = (CreateSrvFn)vtable[CREATE_SRV];
    CreateTextureFn texture = &Create_Texture;
    CreateSrvFn view = &Create_Srv;
    DeviceTakesBc7 =
        TF_Write_Own_Code((SIZE_T)&vtable[CREATE_TEXTURE_2D], (const unsigned char*)&texture, sizeof(texture))
        && TF_Write_Own_Code((SIZE_T)&vtable[CREATE_SRV], (const unsigned char*)&view, sizeof(view));
    LeaveCriticalSection(&Lock);
}

/*
**	ClientG's D3D11CreateDevice: hooks each device it makes.
*/
HRESULT WINAPI Create_Device(IDXGIAdapter* adapter,
                             D3D_DRIVER_TYPE type,
                             HMODULE software,
                             UINT flags,
                             const D3D_FEATURE_LEVEL* levels,
                             UINT count,
                             UINT sdk,
                             ID3D11Device** device,
                             D3D_FEATURE_LEVEL* level,
                             ID3D11DeviceContext** context)
{
    HRESULT hr = StockCreateDevice(adapter, type, software, flags, levels, count, sdk, device, level, context);
    if (SUCCEEDED(hr) && device != NULL) {
        Hook_Device(*device);
    }
    return hr;
}

} // namespace

/*
**	Called in place of the mount loop's unzip: passes its four cdecl arguments plus the mount's frame (ebp) and
**	the file entry (esi). Trap: must leave esi, edi, ebx and ebp untouched.
*/
extern "C" void TF_Compressed_Art_Mount_Stub(void);
asm(".text\n"
    ".globl _TF_Compressed_Art_Mount_Stub\n"
    "_TF_Compressed_Art_Mount_Stub:\n"
    "    push %esi\n"
    "    push %ebp\n"
    "    push 0x18(%esp)\n"
    "    push 0x18(%esp)\n"
    "    push 0x18(%esp)\n"
    "    push 0x18(%esp)\n"
    "    call _TF_Compressed_Art_Mount_Read\n"
    "    add $24, %esp\n"
    "    ret\n");

const char* TF_Compressed_Art_Install(void)
{
    HMODULE d3d11 = GetModuleHandleA("d3d11.dll");
    FARPROC create = d3d11 != NULL ? GetProcAddress(d3d11, "D3D11CreateDevice") : NULL;
    if (create == NULL || *(FARPROC*)CREATE_DEVICE_SLOT != create || !TF_Call_Ready(MOUNT_TGA_CALL, UNZ_READ)
        || !TF_Call_Ready(MOUNT_META_CALL, UNZ_READ) || !TF_Call_Ready(TGA_CALL_A, TGA_UNCOMPRESSED)
        || !TF_Call_Ready(TGA_CALL_B, TGA_UNCOMPRESSED)) {
        return "compressed art: unknown launcher build, left alone";
    }
    if (!Load_Pack()) {
        return "compressed art: no pack";
    }
    InitializeCriticalSection(&Lock);
    Mounts = new std::map<DWORD, MountState>();
    Pending = new std::map<const void*, PendingFrame>();
    StockCreateDevice = (CreateDeviceFn)create;
    CreateDeviceFn hooked = &Create_Device;
    if (!TF_Redirect_Call(TGA_CALL_A, (SIZE_T)&Tga_Load) || !TF_Redirect_Call(TGA_CALL_B, (SIZE_T)&Tga_Load)
        || !TF_Write_Own_Code(CREATE_DEVICE_SLOT, (const unsigned char*)&hooked, sizeof(hooked))
        || !TF_Redirect_Call(MOUNT_META_CALL, (SIZE_T)&TF_Compressed_Art_Mount_Stub)
        || !TF_Redirect_Call(MOUNT_TGA_CALL, (SIZE_T)&TF_Compressed_Art_Mount_Stub)) {
        return "compressed art: could not hook";
    }
    Installed = true;
    Hook_Device(*(ID3D11Device**)DEVICE_GLOBAL);
    return "compressed art: on";
}
