// BioShock Remastered - player audio fix.
//
// The game plays sounds the player makes (weapons, footsteps, landing, being
// hit) as positional (3D) sounds at the player, which is also where the listener
// is. Sideways the two differ by rounding errors while standing still, and by a
// few units while moving. FMOD only looks at the direction of that difference,
// not its size, so each sound is panned to a more or less random side.
//
// Most plasmid sounds use the same position but are flagged as 2D, and are
// balanced. This sets the same 2D flag on the other sounds made at the player.
//
// Loads as an msimg32.dll proxy. The executable is only patched in memory.
#include <windows.h>
#include <stdio.h>
#include <string.h>

// ------------------------------------------------------------- Game data

enum {
    CHANNEL_ACTOR = 0x0C, CHANNEL_FLAGS = 0x1C,
    ACTOR_PHYSICS = 0x90, ACTOR_OWNER = 0xAC, ACTOR_LEVEL = 0xF8, ACTOR_LOCATION = 0x1D8,
    LEVEL_LOCAL_CONTROLLER = 0x800, CONTROLLER_PAWN = 0x450,
};
enum : DWORD {
    SOUND_LOOPING = 0x2,
    SOUND_2D = 0x10,
    SOUND_FIXED_POSITION = 0x2000000, // not placed at its actor
};

// The player's eyes are 60 units above the pawn's location.
static const float HELD_DISTANCE = 200.0f;
// How close to the pawn a sound without an owner counts as made by the player.
// Characters cannot get this close sideways, because they collide.
static const float SELF_SIDEWAYS = 10.0f;
static const float SELF_VERTICAL = 120.0f;

template <class T> static T& At(void* p, int offset) { return *(T*)((BYTE*)p + offset); }

static char g_dir[MAX_PATH];

static void Log(const char* text, const char* mode)
{
    char path[MAX_PATH + 32];
    sprintf_s(path, "%sPlayerAudioFix.log", g_dir);
    FILE* f;
    if (fopen_s(&f, path, mode) == 0) { fputs(text, f); fclose(f); }
}

// ------------------------------------------------------------------- Fix

static void* LocalPawn(void* actor)
{
    void* level = At<void*>(actor, ACTOR_LEVEL);
    void* controller = level ? At<void*>(level, LEVEL_LOCAL_CONTROLLER) : nullptr;
    return controller ? At<void*>(controller, CONTROLLER_PAWN) : nullptr;
}

// True for sounds made by the player, something they hold, or at their position.
static bool IsMadeByPlayer(void* actor, DWORD flags)
{
    void* pawn = LocalPawn(actor);
    if (!pawn) return false;
    if (actor == pawn) return true;

    // Projectiles also belong to the player, but are moved by physics.
    if (At<BYTE>(actor, ACTOR_PHYSICS) != 0) return false;

    const float* a = &At<float>(actor, ACTOR_LOCATION);
    const float* b = &At<float>(pawn, ACTOR_LOCATION);
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    float sideways = x * x + y * y;

    void* owner = At<void*>(actor, ACTOR_OWNER);
    if (owner && (owner == pawn || At<void*>(owner, ACTOR_OWNER) == pawn))
        return sideways + z * z < HELD_DISTANCE * HELD_DISTANCE;

    // Some sounds, such as grunts, get a helper object dropped at the player.
    // Loops are left alone: the player can walk away while they are playing.
    return !(flags & SOUND_LOOPING) && sideways < SELF_SIDEWAYS * SELF_SIDEWAYS && z * z < SELF_VERTICAL * SELF_VERTICAL;
}

// Runs for every sound that starts, before its volume and panning are set.
static void __cdecl OnSoundStart(void* channel)
{
    void* actor = At<void*>(channel, CHANNEL_ACTOR);
    DWORD& flags = At<DWORD>(channel, CHANNEL_FLAGS);
    if (!actor || (flags & (SOUND_2D | SOUND_FIXED_POSITION))) return;
    if (!IsMadeByPlayer(actor, flags)) return;
    flags |= SOUND_2D;

    static bool logged;
    if (!logged) {
        logged = true;
        Log("First player sound centred.\n", "a");
    }
}

// Replaces "mov eax,[esi+0Ch]; mov dword ptr [ebp-44h],0". esi is the channel.
static __declspec(naked) void SoundStartHook()
{
    __asm {
        push esi
        call OnSoundStart
        add  esp, 4
        mov  eax, [esi + 0Ch]
        mov  dword ptr [ebp - 44h], 0
        ret
    }
}

static bool Install(HMODULE game)
{
    // From FMODAudioSubsystem::PrivatePlaySound. It reads most of the offsets
    // used above, so a match also confirms those.
    static const BYTE pat[] = {
        0x8B,0x46,0x0C, 0xC7,0x45,0xBC,0,0,0,0, 0xC7,0x45,0xC0,0,0,0,0, 0xC7,0x45,0xC4,0,0,0,0,
        0xD9,0x80,0xD8,0x01,0,0, 0xD9,0x5E,0x10, 0xD9,0x80,0xDC,0x01,0,0, 0xD9,0x5E,0x14,
        0xD9,0x80,0xE0,0x01,0,0, 0x8B,0x45,0x08, 0xD9,0x5E,0x18, 0x8B,0x80,0xF8,0,0,0,
        0x8B,0x80,0x00,0x08,0,0, 0x85,0xC0, 0x74,0x31, 0x8B,0x80,0x50,0x04,0,0 };

    BYTE* base = (BYTE*)game;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_SECTION_HEADER* text = IMAGE_FIRST_SECTION(nt);
    BYTE* code = base + text->VirtualAddress;
    BYTE* site = nullptr;
    for (size_t i = 0; i + sizeof(pat) <= text->Misc.VirtualSize; ++i) {
        if (code[i] != pat[0] || memcmp(code + i, pat, sizeof(pat))) continue;
        if (site) { site = nullptr; break; }
        site = code + i;
    }
    if (!site) { Log("Pattern not found or ambiguous. Not patched.\n", "w"); return false; }

    BYTE patch[10];
    memset(patch, 0x90, sizeof(patch));
    patch[0] = 0xE8;
    *(DWORD*)(patch + 1) = (DWORD)&SoundStartHook - (DWORD)(site + 5);
    DWORD old;
    if (!VirtualProtect(site, sizeof(patch), PAGE_EXECUTE_READWRITE, &old)) {
        Log("VirtualProtect failed. Not patched.\n", "w");
        return false;
    }
    memcpy(site, patch, sizeof(patch));
    VirtualProtect(site, sizeof(patch), old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(patch));
    Log("Hook installed.\n", "w");
    return true;
}

// ----------------------------------------------------------------- Proxy

static FARPROC __cdecl Resolve(const char* name)
{
    static HMODULE real;
    if (!real) {
        char path[MAX_PATH + 16];
        UINT n = GetSystemDirectoryA(path, MAX_PATH);
        strcpy_s(path + n, sizeof(path) - n, "\\msimg32.dll");
        real = LoadLibraryA(path);
    }
    FARPROC fn = real ? GetProcAddress(real, name) : nullptr;
    if (!fn) FatalAppExitA(0, "Player Audio Fix: cannot load the Windows msimg32.dll.");
    return fn;
}

// Passes the call on untouched, whatever its arguments are.
#define FORWARD(name) \
    static const char s_##name[] = #name; \
    extern "C" __declspec(naked) void Proxy_##name() \
    { \
        __asm { push offset s_##name } \
        __asm { call Resolve } \
        __asm { add esp, 4 } \
        __asm { jmp eax } \
    }

FORWARD(AlphaBlend)
FORWARD(DllInitialize)
FORWARD(GradientFill)
FORWARD(TransparentBlt)
FORWARD(vSetDdrawflag)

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
