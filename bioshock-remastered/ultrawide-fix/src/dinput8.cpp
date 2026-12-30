// BioShock Remastered - ultrawide viewmodel and HUD fix.
//
// Viewmodel: the game projects the first-person hands and weapon separately from the
// world: horizontal tan = tan(ForegroundFOV / 2) / (4/3) * screenAspect.
// Past 16:9 that reveals the open ends of the arm meshes. The aspect ratio
// used for that one projection is capped.
//
// HUD: the Flash (gameswf) HUD is drawn in a centred 16:9 viewport. For the HUD
// movie only, corner widgets are shifted outward and drawn in a full-width
// viewport. Everything else in the HUD keeps the 16:9 viewport, because the HUD
// parks unused text just outside that frame and relies on it being cropped.
// Other movies (menus, hacking, shops) are left alone.
//
// Loads as a dinput8.dll proxy. The executable is only patched in memory.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float g_maxAspect = 16.0f / 9.0f;
static HMODULE g_realDinput;
static char g_dir[MAX_PATH];

static char g_log[1024];

static void Log(const char* text) { strcat_s(g_log, text); }

static void WriteLog()
{
    char path[MAX_PATH + 32];
    sprintf_s(path, "%sUltrawideFix.log", g_dir);
    FILE* f;
    if (fopen_s(&f, path, "w") == 0) { fputs(g_log, f); fclose(f); }
}

// Replaces "fmul dword ptr [ebp-44h]" (multiply by screen aspect) plus a
// redundant store/reload. Uses the game's ebp frame; st(0) is in and out.
static __declspec(naked) void ScaleByCappedAspect()
{
    __asm {
        movss xmm0, dword ptr [ebp - 44h]
        minss xmm0, dword ptr [g_maxAspect]
        push  eax
        movss dword ptr [esp], xmm0
        fmul  dword ptr [esp]
        pop   eax
        ret
    }
}

static BYTE* FindUnique(BYTE* begin, size_t size, const BYTE* pat, const char* mask)
{
    size_t len = strlen(mask);
    BYTE* found = nullptr;
    for (size_t i = 0; i + len <= size; ++i) {
        size_t j = 0;
        while (j < len && (mask[j] == '?' || begin[i + j] == pat[j])) ++j;
        if (j < len) continue;
        if (found) return nullptr;
        found = begin + i;
    }
    return found;
}

static BYTE* g_base;
static BYTE* g_text;
static size_t g_textSize;

static bool WriteCode(BYTE* site, const BYTE* bytes, size_t n)
{
    DWORD old;
    if (!VirtualProtect(site, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(site, bytes, n);
    VirtualProtect(site, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, n);
    return true;
}

// Writes a 5-byte call/jmp to target, padded with nops to n bytes.
static bool WriteBranch(BYTE* site, BYTE opcode, const void* target, size_t n)
{
    BYTE patch[16];
    memset(patch, 0x90, sizeof(patch));
    patch[0] = opcode;
    *(DWORD*)(patch + 1) = (DWORD)target - (DWORD)(site + 5);
    return WriteCode(site, patch, n);
}

// ---------------------------------------------------------------- HUD

// Offsets into the game's gameswf objects.
enum {
    CHAR_PARENT = 0x18, CHAR_NAME = 0x1C, SPRITE_DISPLAY_LIST = 0x88,
    ROOT_SPRITE = 0x0C, ROOT_VIEW_Y = 0x14, ROOT_VIEW_H = 0x1C,
    RENDERER_RHI = 0x04, RENDERER_SCALE_X = 0x74, RENDERER_OFFSET_X = 0x7C,
    RHI_DEVICE = 0x26C, DEVICE_TARGET_W = 0x240,
    VT_DISPLAY = 0x1C, VT_RHI_SET_VIEWPORT = 0x50, VT_RENDERER_DISABLE_MASK = 0x60,
};

template <class T> static T& At(void* p, int offset) { return *(T*)((BYTE*)p + offset); }

typedef float* (__fastcall* WorldMatrixFn)(void* self, void* edx, float* out);

static BYTE** g_renderer;          // address of the game's render handler pointer
static WorldMatrixFn g_worldMatrix; // trampoline to the original
static float g_hudAmount = 1.0f;
static int g_boxX, g_boxW;         // viewport most recently set by begin_display
static void* g_hudRoot;            // root sprite of the HUD being drawn
static float g_hudShift;           // twips from the 16:9 edge to the screen edge

struct HudView { int x, w; float scaleX, offsetX; };
static HudView g_views[2];         // [0] the game's 16:9 view, [1] widened
static int g_viewY, g_viewH;
static int g_view;                 // which of g_views is active

// tu_string: inline text at +1, or 0xFF marker and a heap pointer at +0xC.
static const char* CharName(void* ch)
{
    BYTE* s = (BYTE*)ch + CHAR_NAME;
    const char* text = *s == 0xFF ? *(const char**)(s + 0xC) : (const char*)(s + 1);
    return text ? text : "";
}

static bool HasChild(void* sprite, const char* name)
{
    void* list = At<void*>(sprite, SPRITE_DISPLAY_LIST);
    if (!list) return false;
    void** items = At<void**>(list, 0);
    int count = At<int>(list, 4);
    for (int i = 0; items && i < count; ++i) {
        void* ch = items[i * 2 + 1];
        if (ch && !strcmp(CharName(ch), name)) return true;
    }
    return false;
}

static bool IsHud(void* sprite)
{
    return HasChild(sprite, "healthBar") && HasChild(sprite, "ammoScrollBar") && HasChild(sprite, "rightBox");
}

// -1 = left edge, +1 = right edge, 0 = stays centred.
static int HudSide(const char* name)
{
    static const char* const left[] = { "healthBar", "bioAmmoBar", "hypoScrollBar", "GathererHealth",
                                        "dlcTimerMovie", "flipTimer", "ammoScrollBar", "CurrentAbilityName" };
    for (const char* n : left) if (!strcmp(n, name)) return -1;
    return strcmp(name, "rightBox") ? 0 : 1;
}

// character::get_world_matrix. Recursive through parents, so shifting a widget
// also shifts everything inside it.
static float* __fastcall WorldMatrixHook(void* self, void*, float* out)
{
    float* m = g_worldMatrix(self, nullptr, out);
    void* parent = At<void*>(self, CHAR_PARENT);
    if (parent && parent == g_hudRoot && g_hudShift != 0.0f)
        m[2] += g_hudShift * HudSide(CharName(self));
    return m;
}

// Replaces "push esi; push edi; call [eax+50h]" (SetViewport) in begin_display.
static __declspec(naked) void SetViewportHook()
{
    __asm {
        mov  g_boxX, edi
        mov  edx, [esp + 4]
        mov  g_boxW, edx
        pop  edx
        push esi
        push edi
        push edx
        jmp  dword ptr [eax + 50h]
    }
}

// Records what the first drawn HUD looked like, for troubleshooting.
static void LogHudOnce(int fullW, bool centred)
{
    static bool done;
    if (done) return;
    done = true;
    char msg[128];
    sprintf_s(msg, "HUD: first drawn at x=%d width=%d, screen width=%d, %s.\n", g_boxX, g_boxW, fullW,
              g_boxX <= 0 ? "no side bars, left alone" : centred ? "widened" : "not centred, left alone");
    Log(msg);
    WriteLog();
}

static void SetHudView(int view)
{
    if (view == g_view) return;
    g_view = view;
    BYTE* renderer = *g_renderer;
    // Disabling the (already inactive) mask flushes geometry batched so far, so
    // it is drawn with the view it was meant for.
    typedef void(__fastcall* DisableMaskFn)(void*, void*);
    At<DisableMaskFn>(At<void*>(renderer, 0), VT_RENDERER_DISABLE_MASK)(renderer, nullptr);

    const HudView& v = g_views[view];
    At<float>(renderer, RENDERER_SCALE_X) = v.scaleX;
    At<float>(renderer, RENDERER_OFFSET_X) = v.offsetX;
    typedef void(__fastcall* SetViewportFn)(void*, void*, int, int, int, int, float, float);
    void* rhi = At<void*>(renderer, RENDERER_RHI);
    At<SetViewportFn>(At<void*>(rhi, 0), VT_RHI_SET_VIEWPORT)(rhi, nullptr, v.x, g_viewY, v.w, g_viewH, 0.0f, 0.0f);
}

static void Display(void* character)
{
    typedef void(__fastcall* DisplayFn)(void*, void*);
    At<DisplayFn>(At<void*>(character, 0), VT_DISPLAY)(character, nullptr);
}

// Runs between begin_display and drawing of every movie.
static void __cdecl DisplayRoot(void* movieRoot)
{
    void* sprite = At<void*>(movieRoot, ROOT_SPRITE);
    BYTE* renderer = *g_renderer;

    if (renderer && IsHud(sprite)) {
        g_hudRoot = sprite;
        g_hudShift = 0.0f;
        // The engine has already cropped the movie's own viewport to 16:9, so
        // the screen width has to come from the render target.
        void* rhi = At<void*>(renderer, RENDERER_RHI);
        int fullW = At<int>(At<void*>(rhi, RHI_DEVICE), DEVICE_TARGET_W);
        bool centred = abs(g_boxX * 2 + g_boxW - fullW) <= 4;
        LogHudOnce(fullW, centred);
        int extra = (int)((float)g_boxX * g_hudAmount + 0.5f); // pixels gained per side
        if (g_boxW > 0 && g_boxX > 0 && centred && extra > 0) {
            HudView& box = g_views[0];
            HudView& wide = g_views[1];
            box.x = g_boxX;
            box.w = g_boxW;
            box.scaleX = At<float>(renderer, RENDERER_SCALE_X);
            box.offsetX = At<float>(renderer, RENDERER_OFFSET_X);
            wide.x = g_boxX - extra;
            wide.w = g_boxW + extra * 2;
            float ratio = (float)box.w / (float)wide.w;
            wide.scaleX = box.scaleX * ratio;
            wide.offsetX = box.offsetX * ratio;
            g_viewY = At<int>(movieRoot, ROOT_VIEW_Y);
            g_viewH = At<int>(movieRoot, ROOT_VIEW_H);
            g_view = 0;
            g_hudShift = 2.0f / box.scaleX * (float)extra / (float)box.w;
        }
    }
    else if (sprite == g_hudRoot) g_hudRoot = nullptr;

    Display(sprite);
}

// Runs for every child a sprite draws; picks the view for top-level HUD pieces.
static void __cdecl DisplayChild(void* child)
{
    if (g_hudRoot && g_hudShift != 0.0f && At<void*>(child, CHAR_PARENT) == g_hudRoot) {
        const char* name = CharName(child);
        // The cinematic bars are built wide enough to span the whole screen.
        SetHudView(HudSide(name) != 0 || !strcmp(name, "WidescreenBars"));
    }
    Display(child);
}

// Replaces "mov eax,[esi]; mov ecx,esi; call [eax+1Ch]" in both copies of the child loop.
static __declspec(naked) void DisplayChildHook()
{
    __asm {
        push esi
        call DisplayChild
        add  esp, 4
        ret
    }
}

// Replaces "mov ecx,[esi+0Ch]; mov eax,[ecx]; call [eax+1Ch]" in movie_root::display.
static __declspec(naked) void DisplayRootHook()
{
    __asm {
        push esi
        call DisplayRoot
        add  esp, 4
        ret
    }
}

static void InstallHud()
{
    static const BYTE viewportPat[] = { 0xD9,0x54,0x24,0x04, 0xD9,0x1C,0x24, 0x53,0x52,0x56,0x57, 0xFF,0x50,0x50,
                                        0x5F,0x5E,0x5B, 0x8B,0xE5,0x5D, 0xC2,0x24,0x00 };
    static const BYTE rootPat[] = { 0xFF,0x52,0x20, 0x8B,0x4E,0x0C, 0x8B,0x01, 0xFF,0x50,0x1C,
                                    0x8B,0x0D,0,0,0,0, 0x85,0xC9, 0x74,0x05, 0x8B,0x01, 0xFF,0x50,0x24 };
    static const BYTE matrixPat[] = { 0x55, 0x8B,0xEC, 0x83,0xE4,0xF8, 0x83,0xEC,0x18, 0x33,0xC0, 0x56, 0x8B,0x75,0x08,
                                      0x57, 0x8B,0xF9, 0x89,0x46,0x04, 0x89,0x46,0x08, 0x89,0x46,0x0C, 0x89,0x46,0x14,
                                      0xC7,0x06,0,0,0x80,0x3F, 0xC7,0x46,0x10,0,0,0x80,0x3F, 0x8B,0x4F,0x18, 0x85,0xC9,
                                      0x74,0x31, 0x8B,0x01, 0x8D,0x54,0x24,0x08, 0x52, 0xFF,0x90,0xA4,0,0,0 };
    // mov eax,[esi]; mov ecx,esi; call [eax+1Ch]; movzx eax,[esi+6Ch]; test ax,ax; je; mov ecx,[renderer]
    static const BYTE childPat[] = { 0x8B,0x06, 0x8B,0xCE, 0xFF,0x50,0x1C, 0x0F,0xB7,0x46,0x6C, 0x66,0x85,0xC0,
                                     0x74,0x23, 0x8B,0x0D };
    char exact[64] = {};
    memset(exact, 'x', sizeof(matrixPat));
    BYTE* viewport = FindUnique(g_text, g_textSize, viewportPat, "xxxxxxxxxxxxxxxxxxxxxxx");
    BYTE* root = FindUnique(g_text, g_textSize, rootPat, "xxxxxxxxxxxxx????xxxxxxxxx");
    BYTE* matrix = FindUnique(g_text, g_textSize, matrixPat, exact);
    // The compiler inlined this loop, so it exists twice: in sprite_instance::display and display_list::display.
    BYTE* child[2] = {};
    int children = 0;
    for (size_t i = 0; i + sizeof(childPat) <= g_textSize; ++i) {
        if (memcmp(g_text + i, childPat, sizeof(childPat))) continue;
        if (children < 2) child[children] = g_text + i;
        ++children;
    }
    if (!viewport || !root || !matrix || children != 2) { Log("HUD: pattern not found or ambiguous. Not patched.\n"); return; }

    // Trampoline: first 6 bytes (push ebp; mov ebp,esp; and esp,-8), then jump back.
    BYTE* tramp = (BYTE*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) { Log("HUD: VirtualAlloc failed.\n"); return; }
    memcpy(tramp, matrix, 6);
    WriteBranch(tramp + 6, 0xE9, matrix + 6, 5);
    g_worldMatrix = (WorldMatrixFn)tramp;
    g_renderer = *(BYTE***)(root + 13);

    bool ok = WriteBranch(viewport + 9, 0xE8, &SetViewportHook, 5)
           && WriteBranch(matrix, 0xE9, &WorldMatrixHook, 6)
           && WriteBranch(child[0], 0xE8, &DisplayChildHook, 7)
           && WriteBranch(child[1], 0xE8, &DisplayChildHook, 7)
           && WriteBranch(root + 3, 0xE8, &DisplayRootHook, 8);
    Log(ok ? "HUD: hooks installed.\n" : "HUD: VirtualProtect failed.\n");
}

static void InstallViewmodel()
{
    // fdiv [4/3]; fmul [ebp-44h]; fstp [ebp-1Ch]; fld [ebp-1Ch]; fstp [esp]; call atan
    static const BYTE pat[] = { 0xDC,0x35,0,0,0,0, 0xD8,0x4D,0xBC, 0xD9,0x5D,0xE4,
                                0xD9,0x45,0xE4, 0xD9,0x1C,0x24, 0xE8 };
    BYTE* hit = FindUnique(g_text, g_textSize, pat, "xx????xxxxxxxxxxxxx");
    if (!hit) { Log("Viewmodel: pattern not found or ambiguous. Not patched.\n"); return; }
    if (!WriteBranch(hit + 6, 0xE8, &ScaleByCappedAspect, 9)) { Log("Viewmodel: VirtualProtect failed.\n"); return; }
    char msg[96];
    sprintf_s(msg, "Viewmodel: aspect capped at %.4f.\n", g_maxAspect);
    Log(msg);
}

static float ReadFloat(const char* ini, const char* section, const char* key, float fallback, float lo, float hi)
{
    char value[32];
    GetPrivateProfileStringA(section, key, "", value, sizeof(value), ini);
    float f = value[0] ? (float)atof(value) : fallback;
    return f >= lo && f <= hi ? f : fallback;
}

static void Install(HMODULE game)
{
    char ini[MAX_PATH + 32];
    sprintf_s(ini, "%sUltrawideFix.ini", g_dir);
    g_maxAspect = ReadFloat(ini, "Viewmodel", "MaxAspect", 16.0f / 9.0f, 1.0f, 10.0f);
    g_hudAmount = ReadFloat(ini, "HUD", "Amount", 1.0f, 0.0f, 1.0f);

    g_base = (BYTE*)game;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    IMAGE_SECTION_HEADER* text = IMAGE_FIRST_SECTION(nt);
    g_text = g_base + text->VirtualAddress;
    g_textSize = text->Misc.VirtualSize;

    if (GetPrivateProfileIntA("Viewmodel", "Enabled", 1, ini)) InstallViewmodel(); else Log("Viewmodel: disabled in ini.\n");
    if (GetPrivateProfileIntA("HUD", "Enabled", 1, ini)) InstallHud(); else Log("HUD: disabled in ini.\n");
    WriteLog();
}

extern "C" HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE inst, DWORD ver, const void* iid, void** out, void* outer)
{
    typedef HRESULT(WINAPI* Fn)(HINSTANCE, DWORD, const void*, void**, void*);
    static Fn real;
    if (!real) {
        char path[MAX_PATH + 16];
        UINT n = GetSystemDirectoryA(path, MAX_PATH);
        strcpy_s(path + n, sizeof(path) - n, "\\dinput8.dll");
        g_realDinput = LoadLibraryA(path);
        if (g_realDinput) real = (Fn)GetProcAddress(g_realDinput, "DirectInput8Create");
        if (!real) return E_FAIL;
    }
    return real(inst, ver, iid, out, outer);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        GetModuleFileNameA(self, g_dir, MAX_PATH);
        char* slash = strrchr(g_dir, '\\');
        if (slash) slash[1] = 0;
        Install(GetModuleHandleA(nullptr));
    }
    return TRUE;
}
