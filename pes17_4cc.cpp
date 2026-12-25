// PES 2017 4CC DLL: loaded by the game as xinput1_3.dll, no injector needed.
// Every hook compares the original bytes first and stays off on a mismatch.
// Switches live in 4cc.ini beside the DLL and are re-read while the game runs.
#include <windows.h>
#include <d3d9.h>
#include <math.h>
#include <xinput.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint32_t u32;

#include "pad_sprite.h"

static char g_ini[MAX_PATH], g_logPath[MAX_PATH];
static CRITICAL_SECTION g_lock;

static void logf(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    if (n < 0 || n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\r';
    buf[n++] = '\n';
    EnterCriticalSection(&g_lock);
    HANDLE f = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                           OPEN_ALWAYS, 0, 0);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD w;
        WriteFile(f, buf, n, &w, 0);
        CloseHandle(f);
    }
    LeaveCriticalSection(&g_lock);
}

// ---------------------------------------------------------------- settings
static struct {
    int farOn, coachOn, onePad, assignPads, audienceOn, cupOn, cupId, trace;
    float farMin;
    int camOn;       // debug only: bit 0 position, bit 1 target, bit 2 lens, bit 3 log the block
    float cam[7];
    int icon, iconOpacity;
    int watch;       // debug only
    char todo[32];   // debug only
} g_cfg;

static void loadConfig() {
    auto num = [](const char* s, const char* k, int d) { return (int)GetPrivateProfileIntA(s, k, d, g_ini); };
    g_cfg.farOn = num("camera", "enabled", 0);
    g_cfg.farMin = (float)num("camera", "min_far", 2000);
    g_cfg.coachOn = num("coach", "enabled", 0);
    g_cfg.assignPads = num("coach", "assign_pads", 0);
    g_cfg.onePad = num("onepad", "enabled", 0);
    g_cfg.icon = num("onepad", "indicator", 1);
    g_cfg.iconOpacity = num("onepad", "opacity", 60);
    g_cfg.audienceOn = num("audience", "enabled", 0);
    g_cfg.cupOn = num("cup_final", "enabled", 0);
    g_cfg.cupId = num("cup_final", "cup", 0);
    g_cfg.trace = num("debug", "trace", 0);
    g_cfg.watch = num("debug", "watch", 0);
    GetPrivateProfileStringA("debug", "do", "", g_cfg.todo, sizeof g_cfg.todo, g_ini);
    g_cfg.camOn = num("debug", "camera", 0);
    static const char* const keys[] = {"x", "y", "z", "tx", "ty", "tz", "lens"};
    for (int i = 0; i < 7; i++) {
        char v[32];
        GetPrivateProfileStringA("debug", keys[i], "0", v, sizeof v, g_ini);
        g_cfg.cam[i] = (float)atof(v);
    }
    logf("config: far=%d/%d coach=%d assign=%d onepad=%d audience=%d cup=%d/%d trace=%d", g_cfg.farOn,
         (int)g_cfg.farMin, g_cfg.coachOn, g_cfg.assignPads, g_cfg.onePad, g_cfg.audienceOn,
         g_cfg.cupOn, g_cfg.cupId, g_cfg.trace);
}

static DWORD WINAPI watchConfig(void*) {
    FILETIME last = {};
    for (;; Sleep(500)) {
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (GetFileAttributesExA(g_ini, GetFileExInfoStandard, &a) &&
            CompareFileTime(&a.ftLastWriteTime, &last)) {
            last = a.ftLastWriteTime;
            loadConfig();
        }
    }
}

// ---------------------------------------------------------------- hooking
static bool matches(u32 at, const u8* want, int n, const char* name) {
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery((void*)at, &m, sizeof m) && m.State == MEM_COMMIT && !memcmp((void*)at, want, n))
        return true;
    logf("%s: bytes at %08x differ, feature stays off", name, at);
    return false;
}

static void write(u32 at, const void* src, int n) {
    DWORD old;
    VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)at, src, n);
    VirtualProtect((void*)at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
}

static void rel32(u8* p, u8 op, u32 at, const void* to) {
    p[0] = op;
    *(u32*)(p + 1) = (u32)to - at - 5;
}

// `want` is the whole-instruction prologue moved to the trampoline: no relative operands in it.
static bool detour(const char* name, u32 at, const u8* want, int n, void* hook, void** orig) {
    if (!matches(at, want, n, name)) return false;
    u8* t = (u8*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(t, want, n);
    rel32(t + n, 0xe9, (u32)(t + n), (void*)(at + n));
    *orig = t;
    u8 j[16];
    memset(j, 0x90, sizeof j);
    rel32(j, 0xe9, at, hook);
    write(at, j, n);
    logf("%s: hooked %08x", name, at);
    return true;
}

static bool recall(const char* name, u32 at, u32 target, void* hook) {
    u8 want[5], j[5];
    rel32(want, 0xe8, at, (void*)target);
    if (!matches(at, want, 5, name)) return false;
    rel32(j, 0xe8, at, hook);
    write(at, j, 5);
    logf("%s: hooked call %08x", name, at);
    return true;
}

// ---------------------------------------------------------------- goal replays
// Only the team that scored can answer "Replay Control". From the goal scene until the match camera
// is back for a second, one pad mode gives the pad to both teams; no tactics can be open by then.
static volatile LONG g_goalReplay;
static volatile DWORD g_goalAt, g_awayAt;  // goal scene picked, last frame of any other camera
static void goalScene() {
    g_goalAt = g_awayAt = GetTickCount();
    g_goalReplay = 1;
}
static void goalCamera(float far_) {
    if (!g_goalReplay) return;
    DWORD now = GetTickCount();
    if (far_ != 250) g_awayAt = now;
    else if (now - g_awayAt > (g_awayAt == g_goalAt ? 10000 : 1000)) {
        g_goalReplay = 0;
        if (g_cfg.trace) logf("goal replay over after %u ms", now - g_goalAt);
    }
}

// ---------------------------------------------------------------- draw distance
static void __cdecl setFar(u8* cam, float value) {
    static float seen[16];
    static int nseen;
    int i = 0;
    while (i < nseen && seen[i] != value) i++;
    if (i == nseen && nseen < 16) {
        seen[nseen++] = value;
        logf("camera far %d.%02d", (int)value, (int)(value * 100) % 100);
    }
    goalCamera(value);
    *(float*)(cam + 0x2c) = g_cfg.farOn && value < g_cfg.farMin ? g_cfg.farMin : value;
}

// Debug only. [debug] do=<n>:<action> runs the action once, on the game's thread, whenever the
// text changes: goal_home, goal_away (the game's own goal counter) or end_period (match clock).
// Everything after that - whistle, extra time, shootout, scenes - is the game's own doing.
static u8* g_teamStats;  // home; the away block follows 0x28e30 later
static void*(__fastcall* o_teamStats)(u8*, int);
static void* __fastcall teamStats(u8* owner, int edx) {
    g_teamStats = owner + 0x317fc;
    return o_teamStats(owner, edx);
}
static u8* matchState() {
    u8* root = *(u8**)0x25a9e68;
    return root ? *(u8**)(root + 0x124) : 0;
}
// Every frame the clock state (+0 period, +8 clock) is copied out of a rolling history. While a
// jump is asked for, each copy that carries the running clock gets the wanted time instead, until
// the game itself moves on to the next period.
static float g_clockTo;
static u32 g_clockPeriod;
static void(__fastcall* o_copyClock)(u8*, int, u8*);
static void __fastcall copyClock(u8* to, int edx, u8* from) {
    o_copyClock(to, edx, from);
    if (g_clockTo <= 0) return;
    if (*(u32*)to > g_clockPeriod) {
        logf("debug: clock jump done, period %u", *(u32*)to);
        g_clockTo = 0;
    } else if (*(u32*)to == g_clockPeriod && *(float*)(to + 8) > 0) {
        *(float*)(to + 8) = g_clockTo;
    }
}
static void debugMatch() {
    static char done[32];
    static DWORD next;
    u8* m = matchState();
    if (!m) return;
    if (g_cfg.watch && (int)(GetTickCount() - next) >= 0) {
        next = GetTickCount() + 1000;
        char t[480];
        int n = 0;
        for (int i = 0; i < 24; i++) n += snprintf(t + n, sizeof t - n, " %x", *(u32*)(m + 0x1168 + i * 4));
        logf("match state:%s", t);
        if (g_teamStats)
            for (int k = 0; k < 2; k++) {
                u32* g = (u32*)(g_teamStats + k * 0x28e30 + 0x1f4);
                logf("goals %s: %u %u %u %u %u %u %u %u %u", k ? "away" : "home", g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7], g[8]);
            }
    }
    if (!strcmp(done, g_cfg.todo)) return;
    strcpy(done, g_cfg.todo);
    const char* act = strchr(done, ':');
    if (!act) return;
    float clock = *(float*)(m + 0x1170);  // match seconds * 60
    // Periods in play are 1 and 3 (45 minutes), 5 and 7 (extra time, 15); the clock restarts in each.
    u32 period = *(u32*)(m + 0x1168);
    int length = period <= 3 ? 45 : 15, minute = (int)(clock / 3600), third = minute < 44 ? minute / 15 : 2;
    u32 slice = period <= 1 ? third : period <= 3 ? 3 + third : period <= 5 ? 6 : 7;
    logf("debug: %s at minute %d, period %u", act + 1, minute, period);
    if (!strcmp(act, ":end_period")) {
        g_clockPeriod = period;
        g_clockTo = length * 3600.f + 60;
    } else if (g_teamStats && (!strcmp(act, ":goal_home") || !strcmp(act, ":goal_away"))) {
        // Slices: six of 15 minutes, then the halves of extra time.
        ((void(__thiscall*)(u8*, u32))0x2f7c89b)(g_teamStats + (act[6] == 'a') * 0x28e30, slice);
    }
}

// Runs right after the game fills its camera block for the frame. The block's fields are at
// +0x00 look-at point, +0x10 position, +0x40 lens (radians), +0x44 near, +0x48 far.
static void* __cdecl cameraFilled() {
    float* b = (float*)0x26c2fd0;
    debugMatch();
    if (g_cfg.camOn & 8) {
        static DWORD next;
        if ((int)(GetTickCount() - next) >= 0) {
            next = GetTickCount() + 2000;
            char t[400];
            int n = 0;
            for (int i = 0; i < 20; i++) n += snprintf(t + n, sizeof t - n, " %.3f", b[i]);
            logf("camera block:%s", t);
        }
    }
    if (g_cfg.camOn & 1) memcpy(b + 4, g_cfg.cam, 12);
    if (g_cfg.camOn & 2) memcpy(b, g_cfg.cam + 3, 12);
    if (g_cfg.camOn & 4) b[16] = g_cfg.cam[6];
    return ((void*(__cdecl*)())0x3808865)();
}

// ---------------------------------------------------------------- coach mode
static u8* matchData() {
    u8* root = ((u8 * (__cdecl*)())0x381c0e5)();
    return *(u8**)(root + 0x34);
}

static void(__fastcall* o_barInit)(u8*, int);
static void __fastcall barInit(u8* bar, int edx) {
    u8* sides = matchData() + 0x58741;
    bool offline = !bar[0xcc];
    if (offline) {
        int home = 0, away = 0;
        for (int i = 0; i < 24; i++) {
            home += sides[i] == 1;
            away += sides[i] == 2;
        }
        logf("match bar: sides %d %d %d %d", sides[0], sides[1], sides[2], sides[3]);
        if (g_cfg.assignPads && (home != 1 || away != 1)) {
            memset(sides, 0, 24);
            sides[0] = 1;
            sides[1] = 2;
            logf("match bar: pads 1 and 2 assigned to home and away");
        }
    }
    o_barInit(bar, edx);
    u32 allowed = *(u32*)(bar + 0x14c);
    if (offline && g_cfg.coachOn) *(u32*)(bar + 0x148) |= allowed & 3;
    logf("match bar: allowed %x state %x pads %d %d", allowed, *(u32*)(bar + 0x148), bar[0x150], bar[0x151]);
}

// ---------------------------------------------------------------- audience
struct AudienceIn {
    u32 stadium, f4, weather, fc, season, f14, f18, crowd, rest[6];
};
static void*(__cdecl* o_audience)(u8*, AudienceIn*);
static void* __cdecl audience(u8* out, AudienceIn* in) {
    void* r = o_audience(out, in);
    const char* path = *(u32*)(out + 4 + 0x14) >= 16 ? *(char**)(out + 4) : (char*)(out + 4);
    logf("audience: stadium %u weather %u season %u crowd %u -> %s", in->stadium, in->weather,
         in->season, in->crowd, path);
    if (!g_cfg.audienceOn) return r;
    // The rain folder only has audi_normal.xml, so rain needs its own keys.
    char key[24], name[64], full[MAX_PATH];
    const char* rain = strstr(path, "/rain/") ? "_rain" : "";
    wsprintfA(key, "st%03u%s", in->stadium, rain);
    GetPrivateProfileStringA("audience", key, "", name, sizeof name, g_ini);
    wsprintfA(key, "default%s", rain);
    if (!name[0]) GetPrivateProfileStringA("audience", key, "", name, sizeof name, g_ini);
    const char* slash = strrchr(path, '/');
    if (!name[0] || !slash) return r;
    int n = snprintf(full, sizeof full, "%.*s%s", (int)(slash - path + 1), path, name);
    if (n <= 0 || n >= (int)sizeof full) return r;
    ((void*(__thiscall*)(void*, const char*, u32))0x2bcc2b9)(out + 4, full, n);
    logf("audience: replaced with %s", full);
    return r;
}

// ---------------------------------------------------------------- cup final scenes
static u8* sceneState() { return ((u8 * (__cdecl*)())0x41091d1)(); }

typedef void(__fastcall* Selector)(u8*, int);
static Selector o_selA, o_selB;
static void select(const char* name, Selector orig, u8* self, int edx) {
    u8* s = sceneState();
    u32 id = *(u32*)(s + 0x2c08), group = *(u32*)(s + 0x2c0c);
    u32 before = **(u32**)(self + 4);
    bool swap = g_cfg.cupOn && g_cfg.cupId > 0;
    if (swap) {
        *(u32*)(s + 0x2c08) = g_cfg.cupId;
        *(u32*)(s + 0x2c0c) = ((u32(__cdecl*)(u32))0x4063cd6)(g_cfg.cupId);
    }
    orig(self, edx);
    if (swap) {
        *(u32*)(s + 0x2c08) = id;
        *(u32*)(s + 0x2c0c) = group;
    }
    u32 after = **(u32**)(self + 4);
    if (after >> 16 == 3) goalScene();
    if (g_cfg.trace || before != after)
        logf("scene %s: %05x -> %05x (cup %u/%u raw %x%s)", name, before, after, id, group,
             *(u32*)(s + 0x44), swap ? ", swapped" : "");
}
static void __fastcall selA(u8* self, int edx) { select("A", o_selA, self, edx); }
static void __fastcall selB(u8* self, int edx) { select("B", o_selB, self, edx); }

// The game asks this at full time (90 minutes or extra time) and again after a shootout: is there
// a special end scene? It answers 0x70001 / 0x70002 when a real final was won, 0 in exhibition.
static u32(__fastcall* o_endScene)(u8*, int, u32, u32);
// After a shootout the caller has just picked the plain ending: 0x70023 home won, 0x70024 away won.
// It holds it in ebx. The score does not count the last kick yet, so this is the only sure winner.
extern "C" {
u32 g_plainEnd __asm__("g_plainEnd");
u32 g_endSceneAt __asm__("g_endSceneAt") = 0x2c7e144;
}
__attribute__((naked)) static void shootoutEnd() {
    __asm__("movl %ebx, g_plainEnd\n\tjmp *g_endSceneAt");
}
static u32 __fastcall endScene(u8* self, int edx, u32 a, u32 shootout) {
    u32 r = o_endScene(self, edx, a, shootout);
    u32 result = *(u32*)(self + 0xcec);  // 0 home won, 1 away won, 2 level; set before the full-time call
    u32 winner = shootout & 0xff ? g_plainEnd - 0x70023 : result;
    bool won = winner < 2;
    u32 give = r;
    if (!r && won && g_cfg.cupOn && g_cfg.cupId > 0) {
        give = 0x70001 + ((shootout & 0xff) != 0);
        *(u32*)(self + 0xce8) = winner;  // the game's own guess here depends on who holds a pad
        *(u32*)(self + 0xcf0 + winner * 4) |= 1;  // as the game marks a trophy shown
    }
    logf("end scene: shootout %u result %u winner %u, game says %05x, using %05x", shootout & 0xff, result,
         winner, r, give);
    return give;
}

static void(__fastcall* o_setCup)(u8*, int, u32);
static void __fastcall setCup(u8* s, int edx, u32 id) {
    logf("cup id set to %u", id);
    o_setCup(s, edx, id);
}
static void(__fastcall* o_setRaw)(u8*, int, u32);
static void __fastcall setRaw(u8* s, int edx, u32 raw) {
    o_setRaw(s, edx, raw);
    logf("cup raw id %x -> %u/%u", raw, *(u32*)(s + 0x2c08), *(u32*)(s + 0x2c0c));
}

// ---------------------------------------------------------------- XInput and one pad
static DWORD(WINAPI* x_get)(DWORD, XINPUT_STATE*);
static DWORD(WINAPI* x_set)(DWORD, XINPUT_VIBRATION*);
static DWORD(WINAPI* x_caps)(DWORD, DWORD, XINPUT_CAPABILITIES*);
static volatile LONG g_active, g_seq;

// Our keys only count while the game is the window in front.
static bool keyDown(int vk) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId() && (GetAsyncKeyState(vk) & 0x8000);
}

static void realXInput() {
    static LONG once;
    if (InterlockedExchange(&once, 1)) {
        while (!x_caps) Sleep(1);
        return;
    }
    char p[MAX_PATH];
    GetSystemDirectoryA(p, sizeof p);
    strcat(p, "\\xinput1_3.dll");
    HMODULE m = LoadLibraryA(p);
    if (!m) m = LoadLibraryA("xinput1_4.dll");
    if (!m) m = LoadLibraryA("xinput9_1_0.dll");
    logf("real XInput: %s", m ? "loaded" : "NOT FOUND, no controllers");
    auto none = [](DWORD, DWORD, XINPUT_CAPABILITIES*) WINAPI -> DWORD { return ERROR_DEVICE_NOT_CONNECTED; };
    if (m) {
        x_get = (decltype(x_get))GetProcAddress(m, "XInputGetState");
        x_set = (decltype(x_set))GetProcAddress(m, "XInputSetState");
    }
    auto caps = m ? (decltype(x_caps))GetProcAddress(m, "XInputGetCapabilities") : 0;
    InterlockedExchangePointer((void**)&x_caps, (void*)(caps ? caps : (decltype(x_caps))none));
}

// Only when exactly one pad is plugged in as controller 1; two real pads are left alone.
static bool faking() {
    static DWORD next;
    static bool on, said;
    if ((int)(GetTickCount() - next) >= 0) {
        XINPUT_STATE s;
        next = GetTickCount() + 1000;
        on = g_cfg.onePad && x_get && !x_get(0, &s) && x_get(1, &s);
        if (on != said) logf("one pad mode %s", (said = on) ? "on" : "off");
    }
    return on;
}

extern "C" DWORD WINAPI p_XInputGetState(DWORD i, XINPUT_STATE* out) {
    realXInput();
    if (!x_get) return ERROR_DEVICE_NOT_CONNECTED;
    if (i > 1 || !faking()) return x_get(i, out);
    XINPUT_STATE s;
    DWORD r = x_get(0, &s);
    if (r) return r;
    const WORD combo = XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_RIGHT_SHOULDER;
    static volatile LONG held;
    bool padCombo = (s.Gamepad.wButtons & combo) == combo;
    LONG now = padCombo || keyDown(VK_F9);
    if (InterlockedExchange(&held, now) != now && now) {
        InterlockedXor(&g_active, 1);
        logf("one pad: now controlling team %ld", g_active + 1);
    }
    if (padCombo) s.Gamepad.wButtons &= ~combo;
    if ((LONG)i != g_active && !g_goalReplay) memset(&s.Gamepad, 0, sizeof s.Gamepad);
    s.dwPacketNumber = InterlockedIncrement(&g_seq);
    *out = s;
    return ERROR_SUCCESS;
}
extern "C" DWORD WINAPI p_XInputSetState(DWORD i, XINPUT_VIBRATION* v) {
    realXInput();
    if (!x_set) return ERROR_DEVICE_NOT_CONNECTED;
    if (i == 1 && faking()) return ERROR_SUCCESS;
    return x_set(i, v);
}
extern "C" DWORD WINAPI p_XInputGetCapabilities(DWORD i, DWORD f, XINPUT_CAPABILITIES* c) {
    realXInput();
    return x_caps(i == 1 && faking() ? 0 : i, f, c);
}

// ---------------------------------------------------------------- one pad indicator
// The game's controller image with a blue H on its left (home) or a red A on its right (away).
enum { ICON_W = 144, ICON_H = 48, PAD_X = 37 };
static IDirect3DTexture9* g_icon[2];

static float segment(float x, float y, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - ax - t * dx, y - ay - t * dy);
}
static bool inLetter(float x, float y, int away) {
    const float r = 2.6f;
    if (!away) return segment(x, y, 10, 11, 10, 37) < r || segment(x, y, 26, 11, 26, 37) < r || segment(x, y, 10, 24, 26, 24) < r;
    return segment(x, y, 125, 11, 115, 37) < r || segment(x, y, 125, 11, 135, 37) < r || segment(x, y, 118.5f, 29, 131.5f, 29) < r;
}
static IDirect3DTexture9* makeIcon(IDirect3DDevice9* d, int away) {
    IDirect3DTexture9* t = 0;
    D3DLOCKED_RECT r;
    if (FAILED(d->CreateTexture(ICON_W, ICON_H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, 0))) return 0;
    if (FAILED(t->LockRect(0, &r, 0, 0))) {
        t->Release();
        return 0;
    }
    for (int y = 0; y < ICON_H; y++)
        for (int x = 0; x < ICON_W; x++) {
            int letter = 0;
            for (int s = 0; s < 16; s++) letter += inLetter(x + (s % 4 + .5f) / 4, y + (s / 4 + .5f) / 4, away);
            u32 c = (u32)(letter * 255 / 16) << 24 | (away ? 0xe5352b : 0x2f7bf0);
            if (x >= PAD_X && x < PAD_X + PAD_W && y < PAD_H) c = PAD_SPRITE[y * PAD_W + x - PAD_X];
            ((u32*)((u8*)r.pBits + y * r.Pitch))[x] = c;
        }
    t->UnlockRect(0);
    return t;
}

// ponytail: the state block is made per frame, so a device Reset never finds one alive.
static void drawIcon(IDirect3DDevice9* d) {
    int away = g_active;
    if (!g_icon[away] && !(g_icon[away] = makeIcon(d, away))) return;
    IDirect3DStateBlock9* saved = 0;
    IDirect3DSurface9 *back = 0, *target = 0, *depth = 0;
    D3DSURFACE_DESC bb;
    if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return;
    back->GetDesc(&bb);
    if (SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL, &saved)) && SUCCEEDED(d->BeginScene())) {
        d->GetRenderTarget(0, &target);
        d->GetDepthStencilSurface(&depth);
        d->SetRenderTarget(0, back);
        d->SetDepthStencilSurface(0);
        float k = bb.Height / 1080.f, w = ICON_W * k, h = ICON_H * k;
        float x0 = floorf(bb.Width - w - 16 * k) - .5f, y0 = floorf(14 * k) - .5f;
        int op = g_cfg.iconOpacity < 5 ? 5 : g_cfg.iconOpacity > 100 ? 100 : g_cfg.iconOpacity;
        D3DCOLOR c = D3DCOLOR_ARGB(op * 255 / 100, 255, 255, 255);
        struct { float x, y, z, rhw; D3DCOLOR c; float u, v; } q[4] = {
            {x0, y0, 0, 1, c, 0, 0}, {x0 + w, y0, 0, 1, c, 1, 0}, {x0, y0 + h, 0, 1, c, 0, 1}, {x0 + w, y0 + h, 0, 1, c, 1, 1}};
        d->SetVertexShader(0);
        d->SetPixelShader(0);
        d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        d->SetTexture(0, g_icon[away]);
        static const DWORD rs[][2] = {
            {D3DRS_ZENABLE, 0}, {D3DRS_ZWRITEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, 1}, {D3DRS_SEPARATEALPHABLENDENABLE, 0},
            {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
            {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID},
            {D3DRS_STENCILENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_FOGENABLE, 0}, {D3DRS_LIGHTING, 0},
            {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_CLIPPLANEENABLE, 0}};
        for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
        static const DWORD ts[][2] = {{D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE},
            {D3DTSS_COLORARG2, D3DTA_DIFFUSE}, {D3DTSS_ALPHAOP, D3DTOP_MODULATE}, {D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
            {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE}, {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, 0}};
        for (auto& s : ts) d->SetTextureStageState(0, (D3DTEXTURESTAGESTATETYPE)s[0], s[1]);
        d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
        d->EndScene();
        d->SetRenderTarget(0, target);
        d->SetDepthStencilSurface(depth);
        saved->Apply();
    }
    if (saved) saved->Release();
    if (target) target->Release();
    if (depth) depth->Release();
    back->Release();
}

typedef HRESULT(WINAPI* PresentFn)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static PresentFn o_present;
static HRESULT WINAPI present(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND h, const RGNDATA* c) {
    static bool hidden, was;
    bool key = g_cfg.onePad && keyDown(VK_F8);
    if (key && !was) hidden = !hidden;
    was = key;
    if (g_cfg.icon && !hidden && g_cfg.onePad && faking()) drawIcon(d);
    return o_present(d, a, b, h, c);
}
static void* swapSlot(void** slot, void* fn) {
    void* old = *slot;
    write((u32)slot, &fn, sizeof fn);
    return old;
}
typedef HRESULT(WINAPI* CreateFn)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
static CreateFn o_create;
static HRESULT WINAPI createDevice(IDirect3D9* d3d, UINT a, D3DDEVTYPE t, HWND w, DWORD f, D3DPRESENT_PARAMETERS* p,
                                   IDirect3DDevice9** out) {
    HRESULT hr = o_create(d3d, a, t, w, f, p, out);
    if (SUCCEEDED(hr) && !o_present) o_present = (PresentFn)swapSlot(*(void***)*out + 17, (void*)present);
    return hr;
}
static void** importSlot(const char* dll, const char* name) {
    u8* base = (u8*)GetModuleHandleA(0);
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto d = (IMAGE_IMPORT_DESCRIPTOR*)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; d++) {
        if (lstrcmpiA((char*)base + d->Name, dll) || !d->OriginalFirstThunk) continue;
        auto look = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk);
        for (int i = 0; look[i].u1.AddressOfData; i++)
            if (!IMAGE_SNAP_BY_ORDINAL(look[i].u1.Ordinal) &&
                !strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base + look[i].u1.AddressOfData))->Name, name))
                return (void**)(base + d->FirstThunk) + i;
    }
    return 0;
}
static IDirect3D9*(WINAPI* o_direct3d)(UINT);
static IDirect3D9* WINAPI direct3DCreate(UINT sdk) {
    IDirect3D9* d = o_direct3d(sdk);
    if (d && !o_create) o_create = (CreateFn)swapSlot(*(void***)d + 16, (void*)createDevice);
    return d;
}

// ---------------------------------------------------------------- start
static void install() {
    static const u8 b6[] = {0x55, 0x89, 0xe5, 0x83, 0xec, 0x08};
    static const u8 aud[] = {0x55, 0x89, 0xe5, 0x6a, 0xff};
    static const u8 sA[] = {0x55, 0x89, 0xe5, 0x83, 0xec, 0x2c};
    static const u8 sB[] = {0x55, 0x89, 0xe5, 0x83, 0xec, 0x20};
    static const u8 wr[] = {0x55, 0x89, 0xe5, 0x8b, 0x45, 0x08};
    static const u8 end[] = {0x55, 0x89, 0xe5, 0x6a, 0xff};
    static const u8 stats[] = {0x8d, 0x81, 0xfc, 0x17, 0x03, 0x00};
    detour("end scene", 0x2c7e144, end, 5, (void*)endScene, (void**)&o_endScene);
    static const u8 copy[] = {0x55, 0x89, 0xe5, 0x51, 0x53};
    detour("match clock", 0x2c264b2, copy, 5, (void*)copyClock, (void**)&o_copyClock);
    recall("shootout winner", 0x2c983d2, 0x2c7e144, (void*)shootoutEnd);
    detour("team stats", 0x30863e5, stats, 6, (void*)teamStats, (void**)&o_teamStats);
    recall("camera", 0x40ceb9b, 0x3d04ba0, (void*)setFar);
    recall("debug camera", 0x40ceb47, 0x3808865, (void*)cameraFilled);
    detour("coach", 0x31dd7df, b6, 6, (void*)barInit, (void**)&o_barInit);
    detour("audience", 0x40d032f, aud, 5, (void*)audience, (void**)&o_audience);
    detour("scene A", 0x41275a6, sA, 6, (void*)selA, (void**)&o_selA);
    detour("scene B", 0x44389ce, sB, 6, (void*)selB, (void**)&o_selB);
    detour("cup id", 0x4107a92, wr, 6, (void*)setCup, (void**)&o_setCup);
    detour("cup raw", 0x4108003, wr, 6, (void*)setRaw, (void**)&o_setRaw);
    if (void** slot = importSlot("d3d9.dll", "Direct3DCreate9"))
        o_direct3d = (decltype(o_direct3d))swapSlot(slot, (void*)direct3DCreate);
    else
        logf("indicator: Direct3DCreate9 import not found, no icon");
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, void*) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    InitializeCriticalSection(&g_lock);
    GetModuleFileNameA(self, g_ini, sizeof g_ini);
    char* s = strrchr(g_ini, '\\');
    strcpy(s ? s + 1 : g_ini, "4cc.ini");
    strcpy(g_logPath, g_ini);
    strcpy(strrchr(g_logPath, '.'), ".log");
    DeleteFileA(g_logPath);
    char exe[MAX_PATH];
    GetModuleFileNameA(0, exe, sizeof exe);
    logf("4cc dll in %s", exe);
    if (!GetPrivateProfileIntA("main", "enabled", 1, g_ini)) {
        logf("disabled in 4cc.ini");
        return TRUE;
    }
    loadConfig();
    install();
    CloseHandle(CreateThread(0, 0, watchConfig, 0, 0, 0));
    return TRUE;
}
