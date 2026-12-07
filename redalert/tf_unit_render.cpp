/*
**	Units drawn live inside ClientG.exe 1.153.745903 (docs/units-drawn-live.md). Every HD sprite the launcher
**	draws is fetched by CNC::TileMapClass::Get_Tile; its call sites are redirected here.
*/
#include "function.h"
#include "tf_unit_render.h"

#if TF_DEV_BUILD
#include "tf_launcher.h"
#include "tf_mesh_gpu.h"
#include "tf_mesh_raster.h"
#include "tf_ts_height.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <d3d11.h>
#include <map>
#include <set>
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
const SIZE_T NAME_INTERN = 0x96D820;   // the name table's lookup-or-add; returns a referenced entry
const SIZE_T NAME_CHARS = 0x6F06F0;    // NameTableRef's characters
const SIZE_T TILE_TEXTURE = 0x1749570; // CNC::TileClass's texture, loaded on first use
const SIZE_T DEVICE_GLOBAL = 0x2005120; // the launcher's ID3D11Device
const DWORD SUMMARY_MS = 5000;
const int TILE_DUMP_WORDS = 8;
const int SCAN_WORDS = 48;
const int FACINGS = 32;
const int SHADOW_X = 4; // the pack scripts' ground-vehicle throw, in canvas pixels
const int SHADOW_Y = 22;
const int MAX_BLOCKS = 2;
const int MAX_PARTS = 4;
const int TILT_MARGIN_DIVISOR = 8; // a tilted pose's rectangle grows by an eighth of the canvas each side

/*
**	A live part's shadow: none, EA's drop shadow thrown by the pack scripts, or its art's own cast shadow.
*/
enum LiveShadow
{
    NO_SHADOW,
    THROWN,
    CAST,
};

/*
**	A run of 32 facing frames drawn live: the first frame, the mesh part, the canvas centre the part is drawn about,
**	whether its pivot is carried round with the heading, and its shadow.
*/
struct LiveBlock
{
    int First;
    int Part;
    float CentreX;
    float CentreY;
    bool Carried;
    LiveShadow Shadow;
};

/*
**	A unit drawn live: its asset name, its sprite canvas and scale, its sprite frame count, whether it tilts on TS ramps
**	(TS's walkers don't), and its blocks (fitted to the shipped frames by scripts/probes/ts_way_3d_bake.py). A tilted
**	shape is its flat shape plus the frame count times the ramp type.
*/
struct LiveUnitType
{
    const char* Name;
    int Canvas;
    float PixelsPerCell;
    int Frames;
    bool Tilts;
    int BlockCount;
    LiveBlock Blocks[MAX_BLOCKS];
};

const LiveUnitType LIVE_UNITS[] = {
    {"TSHVR",
     192,
     96.0f,
     96,
     true,
     2,
     {{0, 0, 95.5f, 106.0f, true, NO_SHADOW}, {32, 1, 95.5f, 106.0f, false, NO_SHADOW}}},
    {"TSAPC",
     384,
     192.0f,
     64,
     true,
     2,
     {{0, 0, 191.0f, 226.35f, true, THROWN}, {32, 1, 191.5f, 194.0f, true, NO_SHADOW}}},
    {"TSTITN", 448, 192.0f, 128, false, 1, {{96, 1, 224.0f, 365.0f, false, NO_SHADOW}}},
    {"TSSONIC",
     448,
     192.0f,
     64,
     true,
     2,
     {{0, 0, 222.5f, 245.976f, true, THROWN}, {32, 1, 222.5f, 246.0f, false, NO_SHADOW}}},
    {"TSMCV", 384, 192.0f, 32, true, 1, {{0, 0, 192.0f, 215.0f, true, THROWN}}},
    {"TSLPST", 384, 192.0f, 32, true, 1, {{0, 0, 191.5f, 233.08f, true, THROWN}}},
    {"TSMEMP", 384, 192.0f, 32, true, 1, {{0, 0, 191.01f, 216.856f, true, THROWN}}},
    {"TSMWAR", 384, 192.0f, 32, true, 1, {{0, 0, 191.65f, 240.719f, true, THROWN}}},
    {"TSHARV", 384, 160.0f, 64, true, 2, {{0, 0, 188.0f, 214.5f, true, CAST}, {32, 1, 188.0f, 214.5f, true, CAST}}},
    {"TS4TNK",
     512,
     192.0f,
     64,
     true,
     2,
     {{0, 0, 255.5f, 276.149f, true, THROWN}, {32, 1, 255.5f, 276.149f, false, NO_SHADOW}}},
};

enum LiveMode
{
    LIVE_OFF,
    LIVE_BOX,
    LIVE_CPU,
    LIVE_GPU,
};

/*
**	A live unit's state in this session.
*/
struct LiveUnit
{
    const LiveUnitType* Type;
    void* Entry;
    TfMesh* Mesh;
    TfGpuPart Gpu[MAX_PARTS];
    bool Failed;
    bool Benched;
};

typedef const void*(__thiscall* GetTileFn)(void* map, void* const* name, unsigned shape, bool report);
typedef void*(__cdecl* NameInternFn)(const MsvcString* name, int flags);
typedef const char*(__thiscall* NameCharsFn)(void* const* name);
typedef void*(__thiscall* TileTextureFn)(const void* tile);

CRITICAL_SECTION Lock;
FILE* Log = NULL;
std::set<void*>* Seen = NULL;
char SwapFrom[32] = "";
char SwapTo[32] = "";
void* SwapFromEntry = NULL;
void* SwapToEntry = NULL;
unsigned Calls = 0;
unsigned Swaps = 0;
std::map<void*, unsigned>* SiteCalls = NULL;
LONGLONG LookupTicks = 0;
LONGLONG HookTicks = 0;
LARGE_INTEGER TickRate;
DWORD SummaryAt = 0;
LiveMode Mode = LIVE_OFF;
std::vector<LiveUnit>* Live = NULL;
bool LiveInterned = false;
std::set<const void*>* LiveTiles = NULL;
bool GpuTried = false;
bool GpuReady = false;
unsigned LivePoses = 0;
double LiveMs = 0;
double LiveMaxMs = 0;
double LiveWaitMs = 0;
void* SrvVtable = NULL;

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
**	Learns the vtable of the device's shader views from a 1x1 texture of our own.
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
**	Finds the shader view inside a launcher texture: its slot's address, searched two levels deep.
*/
void** Find_View_Slot(void* engine_texture)
{
    DWORD* words = (DWORD*)engine_texture;
    for (int i = 0; i < SCAN_WORDS && Readable(&words[i]); ++i) {
        void* p = (void*)words[i];
        if (!Readable(p)) {
            continue;
        }
        if (*(void**)p == SrvVtable) {
            return (void**)&words[i];
        }
        DWORD* inner = (DWORD*)p;
        for (int j = 0; j < SCAN_WORDS && Readable(&inner[j]); ++j) {
            void* q = (void*)inner[j];
            if (Readable(q) && *(void**)q == SrvVtable) {
                return (void**)&inner[j];
            }
        }
    }
    return NULL;
}

/*
**	A shader view of an RGBA8 sRGB texture holding `pixels`, or NULL.
*/
ID3D11ShaderResourceView* Pixels_View(ID3D11Device* device, UINT w, UINT h, const void* pixels)
{
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data = {pixels, w * 4, 0};
    ID3D11Texture2D* texture = NULL;
    ID3D11ShaderResourceView* view = NULL;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture))) {
        return NULL;
    }
    if (FAILED(device->CreateShaderResourceView(texture, NULL, &view))) {
        view = NULL;
    }
    texture->Release();
    return view;
}

/*
**	A file under Documents/CnCRemastered, opened in the given mode.
*/
FILE* Open_Documents_File(const char* name, const char* mode)
{
    const char* up = getenv("USERPROFILE");
    if (up == NULL) {
        return NULL;
    }
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/%s", up, name);
    return fopen(path, mode);
}

/*
**	The name table's entry for a short name, added when it isn't there yet.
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
**	The block a shape falls in, or NULL when the shape stays a sprite.
*/
const LiveBlock* Block_Of(const LiveUnitType& type, unsigned shape)
{
    for (int i = 0; i < type.BlockCount; ++i) {
        const LiveBlock& b = type.Blocks[i];
        if ((int)shape >= b.First && (int)shape < b.First + FACINGS) {
            return &b;
        }
    }
    return NULL;
}

/*
**	The pose a live flat shape is drawn at on a TS ramp type: north turned shape times 11.25 degrees anticlockwise,
**	then tilted to the ramp.
*/
TfMeshPose Shape_Pose(const LiveUnitType& type, const LiveBlock& block, unsigned shape, int ramp)
{
    float heading = (float)((8 + (shape - block.First)) % FACINGS) * 2.0f * 3.14159265f / FACINGS;
    TfMeshPose pose = {heading,
                       block.Carried ? heading : 0.0f,
                       type.Canvas,
                       type.PixelsPerCell,
                       block.CentreX,
                       block.CentreY,
                       block.Shadow == THROWN ? SHADOW_X : 0,
                       block.Shadow == THROWN ? SHADOW_Y : 0,
                       {},
                       block.Shadow == CAST};
    TF_Mesh_Ramp_Tilt(ramp, pose.Tilt);
    return pose;
}

/*
**	The rectangle every tilted pose of a block is drawn in: its 32 frames' crops together, grown by an eighth of the
**	canvas each side and rounded to multiples of 4 (scripts/probes/ts_way_3d_tilt_tiles.py writes the same).
*/
void Tilt_Rect(const LiveUnitType& type, const LiveBlock& block, const TfMesh& mesh, short* rect)
{
    int x0 = type.Canvas, y0 = type.Canvas, x1 = 0, y1 = 0;
    for (int f = 0; f < FACINGS; ++f) {
        const short* c = &mesh.Crops[(block.First + f) * 4];
        x0 = c[0] < x0 ? c[0] : x0;
        y0 = c[1] < y0 ? c[1] : y0;
        x1 = c[2] > x1 ? c[2] : x1;
        y1 = c[3] > y1 ? c[3] : y1;
    }
    int margin = type.Canvas / TILT_MARGIN_DIVISOR;
    x0 = x0 - margin < 0 ? 0 : x0 - margin;
    y0 = y0 - margin < 0 ? 0 : y0 - margin;
    x1 = x1 + margin > type.Canvas ? type.Canvas : x1 + margin;
    y1 = y1 + margin > type.Canvas ? type.Canvas : y1 + margin;
    int pw = (4 - (x1 - x0) % 4) % 4, ph = (4 - (y1 - y0) % 4) % 4;
    if (x1 + pw <= type.Canvas) {
        x1 += pw;
    } else {
        x0 -= pw;
    }
    if (y1 + ph <= type.Canvas) {
        y1 += ph;
    } else {
        y0 -= ph;
    }
    rect[0] = (short)x0;
    rect[1] = (short)y0;
    rect[2] = (short)x1;
    rect[3] = (short)y1;
}

/*
**	Reads a live unit's mesh, its TFM2 before its TFM1, and readies the GPU drawer for it; false, and the unit left as
**	sprites, when either fails.
*/
bool Ready_Unit(LiveUnit& unit, ID3D11Device* device)
{
    if (unit.Mesh != NULL || unit.Failed) {
        return !unit.Failed;
    }
    const LiveUnitType& type = *unit.Type;
    char path[MAX_PATH];
    const char* up = getenv("USERPROFILE");
    TfMesh* mesh = new TfMesh();
    bool ok = false;
    for (int surfaced = 1; !ok && surfaced >= 0; --surfaced) {
        snprintf(path,
                 sizeof(path),
                 "%s/Documents/CnCRemastered/tf_unit_render_meshes/%s.tfm%s",
                 up != NULL ? up : ".",
                 type.Name,
                 surfaced ? "2" : "");
        *mesh = TfMesh();
        ok = TF_Mesh_Load(path, *mesh);
    }
    for (int i = 0; ok && i < type.BlockCount; ++i) {
        const LiveBlock& b = type.Blocks[i];
        ok = b.Part < (int)mesh->Parts.size() && b.Part < MAX_PARTS
             && (int)mesh->Crops.size() >= (b.First + FACINGS) * 4;
        if (ok && !b.Carried) {
            mesh->Parts[b.Part].Pivot[0] = mesh->Parts[b.Part].Pivot[1] = 0.0f;
        }
    }
    if (!ok) {
        fprintf(Log, "live: %s: can't read %s, left as sprites\n", type.Name, path);
        delete mesh;
        unit.Failed = true;
        return false;
    }
    unit.Mesh = mesh;
    fprintf(Log, "live: %s:", type.Name);
    for (size_t i = 0; i < mesh->Parts.size(); ++i) {
        fprintf(Log, " %s %u tris", mesh->Parts[i].Name, (unsigned)mesh->Parts[i].Vertices.size() / 3);
    }
    fprintf(Log, "\n");

    if (Mode == LIVE_GPU) {
        if (!GpuTried) {
            GpuTried = true;
            char why[256] = "";
            GpuReady = TF_Mesh_Gpu_Init(device, why, sizeof(why));
            fprintf(Log, "live: gpu %s %s\n", GpuReady ? "ready" : "failed:", why);
        }
        for (int i = 0; GpuReady && i < type.BlockCount; ++i) {
            int part = type.Blocks[i].Part;
            if (unit.Gpu[part].Vertices == NULL && !TF_Mesh_Gpu_Upload(device, mesh->Parts[part], unit.Gpu[part])) {
                GpuReady = false;
            }
        }
        if (!GpuReady) {
            unit.Failed = true;
            return false;
        }
    }
    return true;
}

/*
**	A new view of the picture for one live flat shape on a ramp type, drawn into `crop` in the current mode;
**	`waited_ms` is the GPU's finish time.
*/
ID3D11ShaderResourceView* Draw_Shape(LiveUnit& unit,
                                     ID3D11Device* device,
                                     const LiveBlock& block,
                                     unsigned shape,
                                     int ramp,
                                     const short* crop,
                                     bool wait,
                                     double* waited_ms)
{
    UINT w = crop[2] - crop[0], h = crop[3] - crop[1];
    TfMeshPose pose = Shape_Pose(*unit.Type, block, shape, ramp);
    const TfMeshPart& part = unit.Mesh->Parts[block.Part];
    if (Mode == LIVE_CPU) {
        std::vector<unsigned char> pixels(w * h * 4);
        TF_Mesh_Draw(part, pose, crop, &pixels[0]);
        return Pixels_View(device, w, h, &pixels[0]);
    }
    return TF_Mesh_Gpu_Draw(device, unit.Gpu[block.Part], part, pose, crop, wait, waited_ms);
}

/*
**	Draws every live shape of a unit once in the current mode and logs the cost; the pictures are thrown away. On the
**	GPU, once waiting for the card after each pose and once as a batch with one wait.
*/
void Bench(LiveUnit& unit, ID3D11Device* device)
{
    const LiveUnitType& type = *unit.Type;
    int poses = type.BlockCount * FACINGS;
    for (int pass = 0; pass < (Mode == LIVE_GPU ? 2 : 1); ++pass) {
        double worst = 0, card = 0;
        LARGE_INTEGER b0, t0, t1;
        QueryPerformanceCounter(&b0);
        t1 = b0;
        int done = 0;
        for (int i = 0; i < type.BlockCount; ++i) {
            const LiveBlock& block = type.Blocks[i];
            for (int f = 0; f < FACINGS; ++f, ++done) {
                double waited = 0;
                bool wait = pass == 0 || done == poses - 1;
                QueryPerformanceCounter(&t0);
                unsigned shape = block.First + f;
                ID3D11ShaderResourceView* view =
                    Draw_Shape(unit, device, block, shape, 0, &unit.Mesh->Crops[shape * 4], wait, &waited);
                QueryPerformanceCounter(&t1);
                double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)TickRate.QuadPart;
                worst = ms > worst ? ms : worst;
                card += waited;
                if (view != NULL) {
                    view->Release();
                }
            }
        }
        double total = 1000.0 * (double)(t1.QuadPart - b0.QuadPart) / (double)TickRate.QuadPart;
        fprintf(Log,
                "bench %s %s%s: %d poses in %.1f ms, mean %.2f ms, worst %.2f ms, waiting for the card %.1f ms\n",
                type.Name,
                Mode == LIVE_CPU ? "cpu" : "gpu",
                Mode == LIVE_GPU ? (pass == 0 ? " (wait every pose)" : " (one batch, one wait)") : "",
                poses,
                total,
                total / poses,
                worst,
                card);
    }
}

/*
**	Points a tile's texture at a picture drawn here for its shape (a box, or the model by CPU or GPU) and logs the
**	time it took.
*/
void Live_Tile(LiveUnit& unit, const void* tile, unsigned tile_shape)
{
    int ramp = (int)tile_shape / unit.Type->Frames;
    unsigned shape = tile_shape % unit.Type->Frames;
    const LiveBlock* block = Block_Of(*unit.Type, shape);
    ID3D11Device* device = *(ID3D11Device**)DEVICE_GLOBAL;
    if (block == NULL || device == NULL || (SrvVtable == NULL && !Learn_Vtables(device))) {
        return;
    }
    if (Mode != LIVE_BOX && !Ready_Unit(unit, device)) {
        return;
    }
    void* engine_texture = ((TileTextureFn)TILE_TEXTURE)(tile);
    void** slot = engine_texture != NULL ? Find_View_Slot(engine_texture) : NULL;
    if (slot == NULL) {
        fprintf(Log, "live: %s shape %u: no view found\n", unit.Type->Name, shape);
        return;
    }
    ID3D11Resource* resource = NULL;
    ((ID3D11ShaderResourceView*)*slot)->GetResource(&resource);
    D3D11_TEXTURE2D_DESC desc = {};
    ((ID3D11Texture2D*)resource)->GetDesc(&desc);
    resource->Release();

    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    ID3D11ShaderResourceView* view = NULL;
    double waited = 0;
    if (Mode == LIVE_BOX) {
        std::vector<DWORD> pixels(desc.Width * desc.Height, 0xFFFF00FF);
        view = Pixels_View(device, desc.Width, desc.Height, &pixels[0]);
    } else if (ramp > 0) {
        short rect[4];
        Tilt_Rect(*unit.Type, *block, *unit.Mesh, rect);
        view = Draw_Shape(unit, device, *block, shape, ramp, rect, false, &waited);
    } else {
        const short* crop = &unit.Mesh->Crops[shape * 4];
        if ((UINT)(crop[2] - crop[0]) != desc.Width || (UINT)(crop[3] - crop[1]) != desc.Height) {
            fprintf(Log,
                    "live: %s shape %u: crop %dx%d isn't the frame's %ux%u, left as sprite\n",
                    unit.Type->Name,
                    shape,
                    crop[2] - crop[0],
                    crop[3] - crop[1],
                    desc.Width,
                    desc.Height);
            return;
        }
        view = Draw_Shape(unit, device, *block, shape, 0, crop, false, &waited);
    }
    QueryPerformanceCounter(&t1);
    if (view == NULL) {
        fprintf(Log, "live: %s shape %u could not be drawn\n", unit.Type->Name, shape);
        return;
    }
    *slot = view;
    double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)TickRate.QuadPart;
    ++LivePoses;
    LiveMs += ms;
    LiveWaitMs += waited;
    LiveMaxMs = ms > LiveMaxMs ? ms : LiveMaxMs;
    fprintf(Log,
            "live: %s shape %u (ramp %d) tile %p texture %p %ux%u (was format %d) in %.2f ms%s\n",
            unit.Type->Name,
            tile_shape,
            ramp,
            tile,
            engine_texture,
            desc.Width,
            desc.Height,
            (int)desc.Format,
            ms,
            Mode == LIVE_GPU ? " (submitted; the card draws it with the frame)" : "");
    if (!unit.Benched && Mode != LIVE_BOX) {
        unit.Benched = true;
        Bench(unit, device);
    }
}

/*
**	Reads the probe's swap order, "FROM TO" (asset names), from tf_unit_render_swap.txt.
*/
void Read_Swap(void)
{
    FILE* f = Open_Documents_File("tf_unit_render_swap.txt", "r");
    if (f == NULL) {
        return;
    }
    if (fscanf(f, "%31s %31s", SwapFrom, SwapTo) != 2) {
        SwapFrom[0] = SwapTo[0] = 0;
    }
    fclose(f);
}

/*
**	Reads the probe's live order, "box|cpu|gpu NAME...", from tf_unit_render_mode.txt; names not in LIVE_UNITS are
**	skipped.
*/
void Read_Mode(void)
{
    FILE* f = Open_Documents_File("tf_unit_render_mode.txt", "r");
    if (f == NULL) {
        return;
    }
    char word[32] = "";
    if (fscanf(f, "%31s", word) == 1) {
        Mode = strcmp(word, "box") == 0   ? LIVE_BOX
               : strcmp(word, "cpu") == 0 ? LIVE_CPU
               : strcmp(word, "gpu") == 0 ? LIVE_GPU
                                          : LIVE_OFF;
    }
    while (Mode != LIVE_OFF && fscanf(f, "%31s", word) == 1) {
        for (const LiveUnitType& type : LIVE_UNITS) {
            if (_stricmp(word, type.Name) == 0) {
                LiveUnit unit = {&type, NULL, NULL, {}, false, false};
                Live->push_back(unit);
            }
        }
    }
    fclose(f);
    if (Live->empty()) {
        Mode = LIVE_OFF;
    }
}

/*
**	Logs a name's first lookup with the tile it found, and counts and lookup time every few seconds.
*/
void Note(void* entry, void* const* name, unsigned shape, const void* tile, bool swapped, void* site)
{
    if (Seen->insert(entry).second) {
        const char* chars = ((NameCharsFn)NAME_CHARS)(name);
        fprintf(Log,
                "first %s entry %p shape %u tile %p from %p%s",
                chars,
                entry,
                shape,
                tile,
                site,
                swapped ? " (swapped)" : "");
        if (tile != NULL) {
            const DWORD* words = (const DWORD*)tile;
            for (int i = 0; i < TILE_DUMP_WORDS; ++i) {
                fprintf(Log, " %08lx", (unsigned long)words[i]);
            }
        }
        fprintf(Log, "\n");
    }
    DWORD now = GetTickCount();
    if (now - SummaryAt >= SUMMARY_MS) {
        double lookup_ms = 1000.0 * (double)LookupTicks / (double)TickRate.QuadPart;
        double hook_ms = 1000.0 * (double)(HookTicks - LookupTicks) / (double)TickRate.QuadPart;
        fprintf(Log,
                "summary %u lookups, %u swapped, %u names in %lu ms; lookup %.1f ms, probe %.1f ms; "
                "live %u poses, mean %.2f ms, max %.2f ms, card %.2f ms\n",
                Calls,
                Swaps,
                (unsigned)Seen->size(),
                (unsigned long)(now - SummaryAt),
                lookup_ms,
                hook_ms,
                LivePoses,
                LivePoses ? LiveMs / LivePoses : 0.0,
                LiveMaxMs,
                LivePoses ? LiveWaitMs / LivePoses : 0.0);
        fprintf(Log, "sites:");
        for (std::map<void*, unsigned>::const_iterator i = SiteCalls->begin(); i != SiteCalls->end(); ++i) {
            fprintf(Log, " %p=%u", i->first, i->second);
        }
        fprintf(Log, "\n");
        SiteCalls->clear();
        fflush(Log);
        Calls = Swaps = 0;
        LookupTicks = HookTicks = 0;
        SummaryAt = now;
    }
}

/*
**	Stands in for Get_Tile at its call sites: the stock lookup, with the swap order's name replaced and live units'
**	tiles pointed at pictures drawn from their models; with neither, it only counts lookups.
*/
const void* __fastcall Get_Tile(void* map, void*, void* const* name, unsigned shape, bool report)
{
    const GetTileFn stock = (GetTileFn)GET_TILE;
    if (Mode == LIVE_OFF && SwapFrom[0] == 0) {
        ++Calls;
        DWORD now = GetTickCount();
        if (Log != NULL && now - SummaryAt >= SUMMARY_MS) {
            fprintf(Log, "summary %u lookups in %lu ms, counted only\n", Calls, (unsigned long)(now - SummaryAt));
            fflush(Log);
            Calls = 0;
            SummaryAt = now;
        }
        return stock(map, name, shape, report);
    }
    LARGE_INTEGER t0, t1, t2;
    QueryPerformanceCounter(&t0);
    void* entry = (name != NULL) ? *name : NULL;
    if (SwapFrom[0] != 0 && SwapFromEntry == NULL) {
        SwapFromEntry = Intern_Name(SwapFrom);
        SwapToEntry = Intern_Name(SwapTo);
        if (Log != NULL) {
            fprintf(Log, "swap entries %p -> %p\n", SwapFromEntry, SwapToEntry);
        }
    }
    bool swap = entry != NULL && entry == SwapFromEntry && SwapToEntry != NULL;
    const void* tile = NULL;
    QueryPerformanceCounter(&t1);
    if (swap) {
        void* swapped_name = SwapToEntry;
        tile = stock(map, &swapped_name, shape, report);
        if (tile == NULL) {
            tile = stock(map, name, shape, report);
            swap = false;
        }
    } else {
        tile = stock(map, name, shape, report);
    }
    QueryPerformanceCounter(&t2);
    if (entry != NULL && Log != NULL) {
        EnterCriticalSection(&Lock);
        if (Mode != LIVE_OFF && !LiveInterned) {
            LiveInterned = true;
            for (LiveUnit& unit : *Live) {
                unit.Entry = Intern_Name(unit.Type->Name);
            }
        }
        if (tile != NULL && Mode != LIVE_OFF) {
            for (LiveUnit& unit : *Live) {
                // A missing shape gets the launcher's shared fallback tile, which must never be repainted.
                if (entry == unit.Entry && LiveTiles->count(tile) == 0 && stock(map, name, shape, false) == tile
                    && LiveTiles->insert(tile).second) {
                    Live_Tile(unit, tile, shape);
                    fflush(Log);
                }
            }
        }
        ++Calls;
        Swaps += swap ? 1 : 0;
        ++(*SiteCalls)[__builtin_return_address(0)];
        Note(entry, name, shape, tile, swap, __builtin_return_address(0));
        LookupTicks += t2.QuadPart - t1.QuadPart;
        LARGE_INTEGER t3;
        QueryPerformanceCounter(&t3);
        HookTicks += t3.QuadPart - t0.QuadPart;
        LeaveCriticalSection(&Lock);
    }
    return tile;
}

/*
**	The live units this process tilts: those the mode file names in cpu or gpu mode, read once.
*/
const std::vector<const LiveUnitType*>& Tilted_Units(void)
{
    static std::vector<const LiveUnitType*> units;
    static bool read = false;
    if (read) {
        return units;
    }
    read = true;
    FILE* f = Open_Documents_File("tf_unit_render_mode.txt", "r");
    if (f == NULL) {
        return units;
    }
    char word[32] = "";
    bool drawn = fscanf(f, "%31s", word) == 1 && (strcmp(word, "cpu") == 0 || strcmp(word, "gpu") == 0);
    while (drawn && fscanf(f, "%31s", word) == 1) {
        for (const LiveUnitType& type : LIVE_UNITS) {
            if (type.Tilts && _stricmp(word, type.Name) == 0) {
                units.push_back(&type);
            }
        }
    }
    fclose(f);
    return units;
}

typedef void(__thiscall* BuildTerrainFn)(void* renderer);
typedef void(__thiscall* AddTileFn)(void* map, int layer, const MsvcString* name, unsigned shape, const int* rect,
                                    int a, int b, int c);

const SIZE_T BUILD_TERRAIN = 0x15119C0; // the renderer's static terrain build, once a map
const SIZE_T BUILD_TERRAIN_CALLS[] = {0x1510852, 0x1516484};
const SIZE_T ADD_TILE = 0x174FBA0; // TileMapClass: looks a tile up by name and shape, adds it to a layer at a rect
const SIZE_T TILE_MAPS[] = {0xB88, 0xC48}; // the renderer's two terrain tile maps, built alike
const int WORLD_PER_PIXEL = 32;            // a cell is 768 launcher units and 24 classic pixels
const int LAYER_KEYED = 0x99;     // a layer's copy of its own-key flag, set at each insert
const int TS_KEY_BASE = 0x7F000000; // above every stand-in's key, which is its frame set's address
const int CELL_WORLD = 768;
const int MAPS_KEEP_STOCK = 4; // tf_ts_bake.txt map bit: leave the view map's stock tiles under the TS ones
const int MAPS_ORDERED = 8;     // tf_ts_bake.txt map bit: each TS tile keeps its own key, in the bin's order

typedef void(__thiscall* DeleteItemFn)(void* item, int free);

/*
**	Deletes the stock items on layer 0 of a tile map whose cell has a TS tile, so the view draws the TS tile alone.
**	Returns how many went.
*/
unsigned Drop_Covered_Stock(void* map, const std::vector<unsigned char>& covered)
{
    unsigned char* layer = *(unsigned char**)((char*)map + 0x18);
    void** begin = *(void***)(layer + 0x7C);
    void** end = *(void***)(layer + 0x80);
    void** kept = begin;
    unsigned dropped = 0;
    for (void** it = begin; it != end; ++it) {
        const int* rect = (const int*)((char*)*it + 0x48);
        int cx = rect[0] / CELL_WORLD, cy = rect[1] / CELL_WORLD;
        bool cell = rect[0] >= 0 && rect[1] >= 0 && rect[2] == CELL_WORLD && rect[3] == CELL_WORLD
                    && rect[0] % CELL_WORLD == 0 && rect[1] % CELL_WORLD == 0 && cx < 256 && cy < 256;
        if (cell && covered[cy * 256 + cx]) {
            ((DeleteItemFn)(**(void***)*it))(*it, 1);
            ++dropped;
        } else {
            *kept++ = *it;
        }
    }
    *(void***)(layer + 0x80) = kept;
    return dropped;
}

/*
**	Marks the cells of tf_ts_cliffs.bin's records (TSK1: a TS tile record plus a cliff group byte), which the server
**	draws by cliff state, so their stock tiles go too.
*/
void Mark_Cliff_Cells(std::vector<unsigned char>& covered)
{
    FILE* cliffs = Open_Documents_File("tf_ts_cliffs.bin", "rb");
    if (cliffs == NULL) {
        return;
    }
    char magic[4];
    unsigned count = 0;
    if (fread(magic, 4, 1, cliffs) == 1 && memcmp(magic, "TSK1", 4) == 0 && fread(&count, 4, 1, cliffs) == 1) {
        unsigned char raw[26];
        for (unsigned i = 0; i < count && fread(raw, sizeof(raw), 1, cliffs) == 1; ++i) {
            covered[raw[1] * 256 + raw[0]] = 1;
        }
    }
    fclose(cliffs);
}

/*
**	The first word of a file in Documents/CnCRemastered, or "" when it has none.
*/
void Read_Word(const char* file, char* word, int size)
{
    word[0] = 0;
    FILE* f = Open_Documents_File(file, "r");
    if (f != NULL) {
        char format[16];
        snprintf(format, sizeof(format), "%%%ds", size - 1);
        if (fscanf(f, format, word) != 1) {
            word[0] = 0;
        }
        fclose(f);
    }
}

/*
**	Bakes the TS tiles of the map the server has loaded into the static terrain after the stock build, in the bin's
**	order above the stand-ins on layer 0, and writes tf_ts_baked.flag naming the scenario so the server stops sending them.
*/
void __fastcall Build_Terrain(void* renderer, void*)
{
    ((BuildTerrainFn)BUILD_TERRAIN)(renderer);
    char on[16], scenario[64];
    Read_Word("tf_ts_bake.txt", on, sizeof(on));
    int maps = 1;
    FILE* choice = Open_Documents_File("tf_ts_bake.txt", "r");
    if (choice != NULL) {
        if (fscanf(choice, "%*s %d", &maps) != 1) {
            maps = 1;
        }
        fclose(choice);
    }
    Read_Word("tf_ts_live_for.txt", scenario, sizeof(scenario));
    FILE* bin = strcmp(on, "on") == 0 && scenario[0] != 0 ? Open_Documents_File("tf_ts_live.bin", "rb") : NULL;
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    unsigned count = 0, baked = 0, dropped = 0;
    char magic[4];
    std::vector<unsigned char> records;
    if (bin != NULL && fread(magic, 4, 1, bin) == 1 && memcmp(magic, "TSL1", 4) == 0 && fread(&count, 4, 1, bin) == 1) {
        records.resize((size_t)count * 25);
        records.resize(fread(records.data(), 25, count, bin) * 25);
    }
    if (!records.empty() && (maps & 1) != 0 && (maps & MAPS_KEEP_STOCK) == 0) {
        std::vector<unsigned char> covered(256 * 256, 0);
        for (size_t at = 0; at < records.size(); at += 25) {
            covered[records[at + 1] * 256 + records[at]] = 1;
        }
        Mark_Cliff_Cells(covered);
        dropped = Drop_Covered_Stock((char*)renderer + TILE_MAPS[0], covered);
    }
    std::map<std::string, int> textures;
    if (!records.empty()) {
        for (unsigned i = 0; i < records.size() / 25; ++i) {
            const unsigned char* raw = &records[i * 25];
            int key = TS_KEY_BASE + (int)i;
            if ((maps & MAPS_ORDERED) == 0) {
                std::string texture((const char*)raw + 10, strnlen((const char*)raw + 10, 12));
                texture += (char)raw[22];
                key = TS_KEY_BASE + textures.emplace(texture, (int)textures.size()).first->second;
            }
            short off_x, off_y;
            unsigned short w, h;
            memcpy(&off_x, raw + 2, 2);
            memcpy(&off_y, raw + 4, 2);
            memcpy(&w, raw + 6, 2);
            memcpy(&h, raw + 8, 2);
            MsvcString name;
            memset(&name, 0, sizeof(name));
            memcpy(name.buf, raw + 10, 11);
            name.size = (unsigned)strlen(name.buf);
            name.capacity = sizeof(name.buf) - 1;
            int rect[4] = {(raw[0] * 24 + off_x - w / 2) * WORLD_PER_PIXEL,
                           (raw[1] * 24 + off_y - h / 2) * WORLD_PER_PIXEL,
                           w * WORLD_PER_PIXEL,
                           h * WORLD_PER_PIXEL};
            for (int m = 0; m < 2; ++m) {
                if ((maps & (1 << m)) == 0) {
                    continue;
                }
                SIZE_T map = TILE_MAPS[m];
                // Without the flag byte the layer keys items by frame set; TS tiles never overlap, so they share one
                // key per texture, above the stand-ins' keys. Layer 1 is never drawn.
                unsigned char* layer = *(unsigned char**)((char*)renderer + map + 0x18);
                unsigned char keyed = layer[0], copy = layer[LAYER_KEYED];
                layer[0] = 1;
                ((AddTileFn)ADD_TILE)((char*)renderer + map, 0, &name, raw[22], rect, key, 0, 0);
                layer[0] = keyed;
                layer[LAYER_KEYED] = copy;
            }
            ++baked;
        }
    }
    if (bin != NULL) {
        fclose(bin);
    }
    QueryPerformanceCounter(&t1);
    FILE* flag = Open_Documents_File("tf_ts_baked.flag", "w");
    if (flag != NULL) {
        fprintf(flag, "%s\n", baked > 0 ? scenario : "");
        fclose(flag);
    }
    if (Log != NULL) {
        fprintf(Log,
                "bake: '%s' maps %d, %u of %u TS tiles, %u stock tiles dropped, in %.1f ms\n",
                scenario,
                maps,
                baked,
                count,
                dropped,
                (t1.QuadPart - t0.QuadPart) * 1000.0 / TickRate.QuadPart);
        fflush(Log);
    }
}

} // namespace

int TF_Tilt_Shape(const ObjectClass* object, int shape, const char* asset)
{
    if (object == NULL || object->What_Am_I() != RTTI_UNIT) {
        return shape;
    }
    if (asset == NULL) {
        asset = object->Class_Of().Graphic_Name();
    }
    for (const LiveUnitType* type : Tilted_Units()) {
        if (_stricmp(asset, type->Name) == 0 && Block_Of(*type, shape) != NULL) {
            int ramp = TF_Height_Ramp_Type(object->Coord);
            return ramp > 0 && ramp < TF_MESH_RAMPS ? shape + type->Frames * ramp : shape;
        }
    }
    return shape;
}

void TF_Tilt_Seat(const ObjectClass* object, int seat_x, int seat_y, int& x, int& y)
{
    const int CELL_PX = 24;
    const float ELEVATION_SIN = 0.52992f, ELEVATION_COS = 0.84805f;
    if ((seat_x == 0 && seat_y == 0) || TF_Tilt_Shape(object, 0, NULL) == 0) {
        return;
    }
    int ramp = TF_Height_Ramp_Type(object->Coord);
    float t[9];
    TF_Mesh_Ramp_Tilt(ramp, t);
    float sx = (float)seat_x / CELL_PX;
    float sy = -(float)seat_y / (ELEVATION_SIN * CELL_PX);
    float tx = t[0] * sx + t[1] * sy, ty = t[3] * sx + t[4] * sy, tz = t[6] * sx + t[7] * sy;
    x += (int)floorf((tx - sx) * CELL_PX + 0.5f);
    y += (int)floorf((-(ELEVATION_COS * tz + ELEVATION_SIN * ty) - (-ELEVATION_SIN * sy)) * CELL_PX + 0.5f);
}

const char* TF_Unit_Render_Install(void)
{
    if (memcmp((const void*)GET_TILE, GET_TILE_STOCK, sizeof(GET_TILE_STOCK)) != 0) {
        return "unit render: unknown launcher build, left alone";
    }
    for (SIZE_T site : GET_TILE_CALLS) {
        if (!TF_Call_Ready(site, GET_TILE)) {
            return "unit render: unknown launcher build, left alone";
        }
    }
    for (SIZE_T site : BUILD_TERRAIN_CALLS) {
        if (!TF_Call_Ready(site, BUILD_TERRAIN)) {
            return "unit render: unknown launcher build, left alone";
        }
    }
    InitializeCriticalSection(&Lock);
    QueryPerformanceFrequency(&TickRate);
    Seen = new std::set<void*>();
    LiveTiles = new std::set<const void*>();
    SiteCalls = new std::map<void*, unsigned>();
    Live = new std::vector<LiveUnit>();
    Log = Open_Documents_File("tf_unit_render.log", "w");
    Read_Swap();
    Read_Mode();
    SummaryAt = GetTickCount();
    if (Log != NULL) {
        fprintf(Log, "unit render probe: swap '%s' -> '%s', live mode %d:", SwapFrom, SwapTo, (int)Mode);
        for (const LiveUnit& unit : *Live) {
            fprintf(Log, " %s", unit.Type->Name);
        }
        fprintf(Log, "\n");
        fflush(Log);
    }
    for (SIZE_T site : GET_TILE_CALLS) {
        if (!TF_Redirect_Call(site, (SIZE_T)&Get_Tile)) {
            return "unit render: could not hook";
        }
    }
    for (SIZE_T site : BUILD_TERRAIN_CALLS) {
        if (!TF_Redirect_Call(site, (SIZE_T)&Build_Terrain)) {
            return "unit render: could not hook";
        }
    }
    return "unit render: probe on";
}

#else

const char* TF_Unit_Render_Install(void)
{
    return "unit render: off";
}

int TF_Tilt_Shape(const ObjectClass*, int shape, const char*)
{
    return shape;
}

void TF_Tilt_Seat(const ObjectClass*, int, int, int&, int&)
{
}

#endif
