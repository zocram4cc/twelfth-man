// Twelfth Man, the PES 2017 DLL for the 4chan Cup: loaded by the game as xinput1_3.dll, no injector needed.
// Every hook compares the original bytes first and stays off on a mismatch.
// Switches live in 4cc.ini beside the DLL and are re-read while the game runs.
#include <windows.h>
#include <d3d9.h>
#include <math.h>
#include <xinput.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint16_t u16;

#include "pad_sprite.h"
#include "settings_layout.h"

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

// ---------------------------------------------------------------- scene sets
// What the two rows in General Settings offer. An event is a list of scenes in the game's own tables; the
// cup decides which trophy, boards and flags those scenes show (0 = the plain ones). Left out: the
// entrances of a friendly (10001-10003, 10005, 10006) and the shootout's own endings (70023, 70024).
enum { Libertadores = 25 };
struct SceneSet {
    const char* name;  // also what 4cc.ini stores
    u32 event;
    int cup;
    bool final;
};
static const SceneSet kEntrances[] = {
    {"Normal", 0, 0, false},
    {"Champions League : Final", 0x10018, 13, true},
    {"Champions League", 0x10014, 13, false},
    {"Champions League : Choreography", 0x10015, 13, false},
    {"Europa League : Final", 0x10019, 20, true},
    {"Europa League", 0x10016, 20, false},
    {"Europa League : Choreography", 0x10017, 20, false},
    {"Super Cup", 0x1001a, 21, true},
    {"Copa Libertadores : Final", 0x10028, Libertadores, true},
    {"Copa Libertadores", 0x10027, Libertadores, false},
    {"Copa Sudamericana : Final", 0x10028, 29, true},
    {"Copa Sudamericana", 0x10027, 29, false},
    {"Recopa Sudamericana", 0x10028, 30, true},
    {"AFC Champions League : Final", 0x10032, 33, true},
    {"AFC Champions League", 0x10030, 33, false},
    {"AFC Champions League : Choreography", 0x10031, 33, false},
    {"Club World Cup : Final", 0x1002f, 0x78, true},
    {"Club World Cup", 0x10007, 0x78, false},
    {"International Cup : Final", 0x1002c, 0x87, true},
    {"International Cup : Final, Home Anthem", 0x1002a, 0x87, true},
    {"International Cup : Final, Away Anthem", 0x1002b, 0x87, true},
    {"International Cup : Final, No Anthem", 0x10029, 0x87, true},
    {"International Cup", 0x10004, 0x87, false},
    {"European Cup : Final", 0x1002c, 0x8b, true},
    {"European Cup", 0x10004, 0x8b, false},
    {"Asian Cup : Final", 0x1002c, 0x8f, true},
    {"Asian Cup", 0x10004, 0x8f, false},
    {"African Cup : Final", 0x1002c, 0x90, true},
    {"African Cup", 0x10004, 0x90, false},
    {"American Cup : Final", 0x1002c, 0x91, true},
    {"American Cup", 0x10004, 0x91, false},
    {"KONAMI Cup : Final", 0x1002f, 0x9b, true},
    {"National Team v Club : Final", 0x1002d, 0x9b, true},
    {"Club v National Team : Final", 0x1002e, 0x9b, true},
    {"Domestic Cup : Final", 0x10012, 0, true},
    {"Domestic Cup : Final, Anthem", 0x10013, 0, true},
    {"S. American Cup : Final", 0x10025, 0, true},
    {"S. American Cup : Final, Anthem", 0x10026, 0, true},
    {"Derby", 0x10007, 0, false},
    {"S. American Derby", 0x1001b, 0, false},
    {"League : Choreography", 0x10008, 0, false},
    {"League : Featured Player", 0x10009, 0, false},
    {"League : Home 1", 0x1000a, 0, false},
    {"League : Home 2", 0x1000b, 0, false},
    {"League : Home 3", 0x1000c, 0, false},
    {"League : Home 4", 0x1000d, 0, false},
    {"League : Away 1", 0x1000e, 0, false},
    {"League : Away 2", 0x1000f, 0, false},
    {"League : Away 3", 0x10010, 0, false},
    {"League : Away 4", 0x10011, 0, false},
    {"S. American League : Featured Player", 0x1001c, 0, false},
    {"S. American League : Home 1", 0x1001d, 0, false},
    {"S. American League : Home 2", 0x1001e, 0, false},
    {"S. American League : Home 3", 0x1001f, 0, false},
    {"S. American League : Home 4", 0x10020, 0, false},
    {"S. American League : Away 1", 0x10021, 0, false},
    {"S. American League : Away 2", 0x10022, 0, false},
    {"S. American League : Away 3", 0x10023, 0, false},
    {"S. American League : Away 4", 0x10024, 0, false},
};
enum : u32 { RunnerUp = 0x70025, ThirdPlace = 0x70027, Relegation = 0x7002a, RetireLegend = 0x7002c, RetireMaster = 0x7002d };
static const SceneSet kEndings[] = {
    {"Normal", 0, 0, false},
    {"Champions League", 0x70011, 13, true},
    {"Europa League", 0x70013, 20, true},
    {"Super Cup", 0x70015, 21, true},
    {"Copa Libertadores", 0x70017, Libertadores, true},
    {"Copa Sudamericana, Recopa", 0x70017, 29, true},  // the game has one made-up trophy for both
    {"AFC Champions League", 0x70019, 33, true},
    {"Club World Cup", 0x7000d, 0x78, true},
    {"International Cup", 0x70003, 0x87, true},
    {"European Cup", 0x7000b, 0x8b, true},
    {"Asian Cup", 0x70009, 0x8f, true},
    {"African Cup", 0x70005, 0x90, true},
    {"American Cup", 0x70007, 0x91, true},
    {"KONAMI Cup", 0x7000f, 0x9b, true},
    {"Cup Win, No Trophy", 0x70001, 0, true},
    {"League Title", 0x7001b, 0, true},
    {"League Title : Second Division", 0x70022, 0, true},
    {"League Title : S. America", 0x7001f, 0, true},
    {"League Title : France", 0x7001c, 0, true},
    {"League Title : France, Second Division", 0x7001d, 0, true},
    {"League Title : Netherlands", 0x7001e, 0, true},
    {"League Title : Brazil", 0x70020, 0, true},
    {"League Title : Chile", 0x70021, 0, true},
    {"Runner-up", RunnerUp, 0, true},
    {"Third Place", ThirdPlace, 0, true},
    {"Promotion", 0x70029, 0, true},
    {"Relegation", Relegation, 0, true},
    {"Last League Match", 0x7002b, 0, true},
    {"Retirement", RetireMaster, 0, true},
    {"Retirement : Legend", RetireLegend, 0, true},
};
static const struct {
    const SceneSet* set;
    int count;
} kSets[] = {{kEntrances, sizeof kEntrances / sizeof *kEntrances}, {kEndings, sizeof kEndings / sizeof *kEndings}};

// Up to v1.2 the file held the cup's number; the first set with that cup is the one it meant.
static int findSet(int row, const char* v) {
    int cup = atoi(v);
    for (int i = 0; i < kSets[row].count; i++)
        if (!lstrcmpiA(v, kSets[row].set[i].name) || (cup && cup == kSets[row].set[i].cup)) return i;
    return 0;
}

// ---------------------------------------------------------------- settings
static struct {
    int farOn, coachOn, onePad, assignPads, audienceOn, cupOn, trace;
    int scenes[2];   // which of kSets plays: [0] at the entrance, [1] after the match; 0 = normal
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
    char set[64];
    GetPrivateProfileStringA("cup_final", "entrance", "", set, sizeof set, g_ini);
    g_cfg.scenes[0] = findSet(0, set);
    GetPrivateProfileStringA("cup_final", "after", "", set, sizeof set, g_ini);
    g_cfg.scenes[1] = findSet(1, set);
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
    logf("config: far=%d/%d coach=%d assign=%d onepad=%d audience=%d scenes=%d (%s; %s) trace=%d", g_cfg.farOn,
         (int)g_cfg.farMin, g_cfg.coachOn, g_cfg.assignPads, g_cfg.onePad, g_cfg.audienceOn, g_cfg.cupOn,
         kEntrances[g_cfg.scenes[0]].name, kEndings[g_cfg.scenes[1]].name, g_cfg.trace);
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

// ---------------------------------------------------------------- chosen scenes
static u8* sceneState() { return ((u8 * (__cdecl*)())0x41091d1)(); }

// The cup, its group and its stage as the scene code reads them, replaced for the life of this object
struct CupSwap {
    u8 *s, stage;
    u32 id, group;
    int cup;
    CupSwap(u8* state, const SceneSet* pick)
        : s(state), stage(s[0x2c11]), id(*(u32*)(s + 0x2c08)), group(*(u32*)(s + 0x2c0c)), cup(pick ? pick->cup : 0) {
        if (cup) set(cup, ((u32(__cdecl*)(u32))0x4063cd6)(cup), pick->final ? 4 : 1);  // the stage
    }
    ~CupSwap() {
        if (cup) set(id, group, stage);
    }
    void set(u32 i, u32 g, u8 st) {
        *(u32*)(s + 0x2c08) = i;
        *(u32*)(s + 0x2c0c) = g;
        s[0x2c11] = st;
    }
};

// The game shows a made-up trophy for the South American cups. It also has cuts and scenes with the real
// Copa Libertadores: the cuts come second in the conditions, the scenes are in no ending's list. A scene
// is a pair (first cut, number of cuts), so its pair is given to the scene that is listed.
static u8* g_endTable;       // the table with the endings, read once at start
static bool g_realTrophy;    // its pairs are exchanged now
static void(__fastcall* o_readScenes)(u8*, int);
static void __fastcall readScenes(u8* self, int edx) {
    o_readScenes(self, edx);
    const char** names = *(const char***)(self + 0x90);
    if (*(u32*)(self + 0x94) - (u32)names <= 0x3d * 4 || lstrcmpA(names[0x2c], "END_TROPHY_01_CUPCLUBSOUTH")) return;
    g_endTable = self;
    g_realTrophy = false;
}
static void realTrophy(bool want) {
    if (!g_endTable || want == g_realTrophy) return;
    u32* pairs = *(u32**)(g_endTable + 0x70);
    if (*(u32*)(g_endTable + 0x74) - (u32)pairs < 0x3d * 4) return;
    static const int listed[] = {0x2c, 0x3b};
    for (int made : listed) {  // END_TROPHY_01_ and _02_CUPCLUBSOUTH; _LIBE follows each
        u32 t = pairs[made];
        pairs[made] = pairs[made + 1];
        pairs[made + 1] = t;
    }
    g_realTrophy = want;
    logf("scene table: %s trophy, pairs %08x %08x", want ? "Copa Libertadores" : "own", pairs[0x2c], pairs[0x3b]);
}

typedef void(__fastcall* Selector)(u8*, int);
static Selector o_selA, o_selB;
static const SceneSet* g_picked;  // the set of the scenes being shown, 0 = the match's own
static u32 g_winner = 2;          // 0 home, 1 away: whose player retires in a chosen ending
static const SceneSet* picked(int row) {
    return g_cfg.cupOn && g_cfg.scenes[row] ? &kSets[row].set[g_cfg.scenes[row]] : 0;
}
static bool hasShootoutEnd(u32 event) { return event <= 0x70019 || event == RunnerUp || event == ThirdPlace; }
static void select(const char* name, Selector orig, u8* self, int edx) {
    u32& event = **(u32**)(self + 4);
    u32 before = event, part = before >> 16;
    g_picked = part == 1 ? picked(0) : part == 7 ? picked(1) : 0;
    CupSwap swap(sceneState(), g_picked);
    if (part == 7) realTrophy(swap.cup == Libertadores);
    // Retirement: the selector takes a random starter of the team at +0x2c24, the user's; here the winners'.
    u32& side = *(u32*)(swap.s + 0x2c24);
    u32 user = side;
    if (g_picked && before == RetireMaster && g_winner < 2) side = g_winner;
    orig(self, edx);
    side = user;
    if (g_picked && part == 1 && *name == 'B' && before <= 0x10001 && event != 0x10033) event = g_picked->event;  // 10033: none
    // Only as RetireMaster does the selector choose a player: RetireLegend wants the one of a career.
    if (g_picked && part == 7 && (before <= 0x70002 || before == RetireMaster))
        event = g_picked->event + (before == 0x70002 && hasShootoutEnd(g_picked->event));
    u32 after = event;
    if (after >> 16 == 3) goalScene();
    if (g_cfg.trace || before != after)
        logf("scene %s: %05x -> %05x (cup %u/%u raw %x%s)", name, before, after, swap.id, swap.group,
             *(u32*)(swap.s + 0x44), g_picked ? ", chosen" : "");
}
// A scene holds one cut per cup, with that cup's trophy, flags and boards. This lists the conditions
// that are true now, and the cut is picked with them; it reads the cup again, after select().
static void(__thiscall* o_conditions)(u8*, u32*, u32, u32, u32);
static void __fastcall conditions(u8* s, int, u32* out, u32 kind, u32 a, u32 b) {
    CupSwap swap(s, g_picked);
    o_conditions(s, out, kind, a, b);
    if (swap.cup == Libertadores && out[1] - out[0] >= 8 && *(u32*)out[0] == 0x212) {
        ((u32*)out[0])[0] = 0x20d;  // the real one first, the made-up one where there is no other
        ((u32*)out[0])[1] = 0x212;
    }
    if (g_cfg.trace && (kind & 0xff00) == 0x200)
        logf("scene cut: cup %d, condition %x", swap.cup, out[0] == out[1] ? 0 : *(u32*)out[0]);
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
    g_winner = winner;
    u32 give = r;
    const SceneSet* pick = picked(1);
    if (!r && won && pick) {
        bool retire = pick->event == RetireLegend || pick->event == RetireMaster;
        give = retire ? RetireMaster : 0x70001 + ((shootout & 0xff) != 0);
        // The team the scenes are about; the game's own guess here depends on who holds a pad.
        *(u32*)(self + 0xce8) = winner ^ (pick->event == RunnerUp || pick->event == Relegation);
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

// ---------------------------------------------------------------- the choice in General Settings
static const struct {
    const char *key, *label, *help;
    u32 icon;  // slot in the page's own icon table
} kRows[] = {{"entrance", "Cutscenes : Entrance", "Choose which competition's entrance scenes to play.", 4},
             {"after", "Cutscenes : Full Time", "Choose which scenes to play when a team wins.", 0}};
enum { kStockRows = 10, kLayoutPacked = 22141 };

struct Str {  // the game's std::string
    char buf[16];
    u32 size, cap, alloc;
    void set(const char* t) {
        memset(this, 0, sizeof *this);
        size = strlen(t);
        cap = size < 16 ? 15 : size;
        if (size < 16) memcpy(buf, t, size);
        else *(const char**)buf = t;
    }
};
struct Help {
    u32 id;
    Str text;
};
static_assert(sizeof(Help) == 32, "help entry");

static bool g_rowsInLayout;
static u8* g_page;            // the page being built
static u8* g_selector[2];     // its two selectors of ours
static int g_shown[2];

// The page has exactly ten rows in its layout file, so the file is replaced while it is still packed.
static void(__fastcall* o_unpack)(u8*, int);
static void __fastcall unpack(u8* file, int edx) {
    const char* name = *(u32*)(file + 0x28) > 15 ? *(const char**)(file + 0x14) : (const char*)(file + 0x14);
    if (*(u32*)(file + 0x24) && strstr(name, "general/matchMenuSettingList.bin")) {
        u8* data = *(u8**)(file + 0x38);
        static const u8 stock[] = {0xff, 0x10, 0x51, 'W', 'E', 'S', 'Y', 'S', 0x6d, 0x56, 0, 0, 0xb0, 0x80, 0, 0};
        g_rowsInLayout = g_cfg.cupOn && data && *(u32*)(file + 0x30) == kLayoutPacked &&
                         !memcmp(data, stock, sizeof stock);
        if (g_rowsInLayout) memcpy(data, kSettingsLayout, sizeof kSettingsLayout);
        logf("general settings: layout of %u bytes, rows %s", *(u32*)(file + 0x30), g_rowsInLayout ? "added" : "not added");
    }
    o_unpack(file, edx);
}
static_assert(sizeof kSettingsLayout <= kLayoutPacked, "layout must fit in the game's buffer");

static u8* part(u8* item, u32 name) {
    return (*(u8*(__thiscall***)(u8*, u32))(item + 0x64))[1](item + 0x64, *(u32*)name);
}

static void addRow(u8* page, int i) {
    g_selector[i] = 0;
    ((void(__thiscall*)(u8*, int, int, int))0x33be98f)(page, 0, 0, kStockRows + i);
    u8* item = ((u8 * (__thiscall*)(u8*, int, int))0x33b7d22)(page, 0, kStockRows + i);
    if (!item) {
        logf("general settings: row %d is missing", kStockRows + i);
        return;
    }
    if (page[0x62] == 1) ((void(__thiscall*)(u8*, int, int, int))0x33c7a5a)(item, 0, 1, 2);
    if (u8* label = part(item, 0x24c6f5c)) {
        Str s;
        s.set(kRows[i].label);
        ((void(__thiscall*)(u8*, Str*, int, int))0x33c664f)(label, &s, 0, 0);
    }
    (*(void(__thiscall***)(u8*, u32, int))item)[0x12](item, ((u32*)0x24c6f90)[kRows[i].icon], 1);
    u8* sel = part(item, 0x24c6f60);
    if (!sel) return;
    for (int n = 0; n < kSets[i].count; n++)
        ((void(__thiscall*)(u8*, const char*))0x33d6fa0)(sel, kSets[i].set[n].name);
    g_shown[i] = g_cfg.scenes[i];
    ((void(__thiscall*)(u8*, int))0x33d6cc5)(sel, g_shown[i]);
    g_selector[i] = sel;
}

static void(__fastcall* o_buildPage)(u8*, int);
static void __fastcall buildPage(u8* page, int edx) {
    g_page = page;
    g_selector[0] = g_selector[1] = 0;
    o_buildPage(page, edx);
    g_page = 0;
}

// The page hands over one help text per row once its own rows are in place.
static void(__fastcall* o_setHelp)(u8*, int, Help**, int);
static void __fastcall setHelp(u8* self, int edx, Help** list, int at) {
    Help all[kStockRows + 2];
    Help* mine[3] = {all, all + kStockRows + 2, all + kStockRows + 2};
    if (self == g_page && g_rowsInLayout && list[1] - list[0] == kStockRows) {
        memcpy(all, list[0], kStockRows * sizeof(Help));
        for (int i = 0; i < 2; i++) {
            addRow(self, i);
            all[kStockRows + i].id = ~0u;
            all[kStockRows + i].text.set(kRows[i].help);
        }
        list = mine;
    }
    o_setHelp(self, edx, list, at);
}

static void(__fastcall* o_applyPage)(u8*, int);
static void __fastcall applyPage(u8* page, int edx) {
    o_applyPage(page, edx);
    if (page[0x80] == 1 || page[0x62] == 1) return;
    for (int i = 0; i < 2; i++) {
        if (!g_selector[i]) continue;
        u32 at = *(u32*)(g_selector[i] + 0x90);
        if ((int)at == g_shown[i] || at >= (u32)kSets[i].count) continue;
        g_cfg.scenes[i] = g_shown[i] = at;
        WritePrivateProfileStringA("cup_final", kRows[i].key, kSets[i].set[at].name, g_ini);
        logf("general settings: %s scenes: %s", kRows[i].key, kSets[i].set[at].name);
    }
}

// ---------------------------------------------------------------- limits
// Read once at start: these tables are made before anything can be switched.
//
// Tables. The game's database is one big object with fixed room for 40 stadiums, 50 balls, 100 boots and
// 100 gloves. Stadiums and balls also have a list of (id, region) for the menus; the stadium list packs
// the id into 6 bits. Only the small functions below touch these tables, so ours stand beside the object.
struct Kind {
    const char* name;
    u32 id;                       // where an entry keeps its id
    u32 count, sequences, list;   // offsets in the database; list 0 = has none
};
static const Kind kKinds[] = {{"stadiums", 4, 0xec294c, 0xec29a0, 0xec29a4},
                              {"balls", 0, 0xec4ac8, 0xec4b30, 0xec4b34},
                              {"boots", 0, 0xec8788, 0xec8854, 0},
                              {"gloves", 0, 0xecb288, 0xecb354, 0}};
enum { Stadium, Ball, Boots, Gloves, Kinds };
struct Table {
    enum { Max = 1000, MaxList = 16000 };
    u8 entry[Max][0x90];  // the largest of the four kinds
    u16 sequence[Max];
    struct { u16 id, region; u32 place; } list[MaxList];
    u32 listed;
};
// One set for every database object: the game has one, copies it aside as plain memory before a match and
// makes a new one after it. The tables hold what was loaded last, so making an object must not clear them.
static Table g_tables[Kinds];
static bool g_makingDb;
static void clearTables() {
    if (!g_makingDb) memset(g_tables, 0, sizeof(g_tables));
}

template <int K> static u8* __fastcall entryAt(u8* db, int, u32 i) {
    return g_tables[K].entry[i < Table::Max ? i : 0];
}
template <int K> static u32 __fastcall sequenceAt(u8* db, int, u32 i) {
    return i < *(u32*)(db + kKinds[K].sequences) && i < Table::Max ? g_tables[K].sequence[i] : 0;
}
template <int K> static void __fastcall setSequence(u8* db, int, u32 i, u32 id) {
    if (i < Table::Max) g_tables[K].sequence[i] = id;
}
template <int K> static u8* __fastcall findEntry(u8* db, int, u32 id) {
    Table* t = &g_tables[K];
    u32 n = *(u32*)(db + kKinds[K].count);
    for (u32 i = 0; i < n && i < Table::Max; i++)
        if (*(u16*)(t->entry[i] + kKinds[K].id) == (id & 0xffff)) return t->entry[i];
    return 0;
}
static void addListed(Table* t, u32 id, u32 region, u32 place) {
    if (t->listed >= Table::MaxList) return;
    t->list[t->listed].id = id;
    t->list[t->listed].region = region;
    t->list[t->listed++].place = place;
}
static void __fastcall addStadium(u8* list, int, u32 id, u32 region, u32 place) {
    addListed(&g_tables[Stadium], id, region, place);
}
static void __fastcall addBall(u8* list, int, u32 id, u32 region) {
    Table* t = &g_tables[Ball];
    addListed(t, id, region, t->listed);
}
// out is a std::vector of ids: everything in a region that exists, by place
template <int K> static void __fastcall listRegion(u8* list, int, u32 region, u32** out) {
    u8* db = list - kKinds[K].list;
    Table* t = &g_tables[K];
    out[1] = out[0];
    for (u32 from = 0;;) {
        u32 next = ~0u;
        for (u32 i = 0; i < t->listed; i++)
            if (t->list[i].region == region && t->list[i].place >= from && t->list[i].place < next)
                next = t->list[i].place;
        if (next == ~0u) return;
        for (u32 i = 0; i < t->listed; i++) {
            u32 id = t->list[i].id;
            if (t->list[i].region == region && t->list[i].place == next && findEntry<K>(db, 0, id))
                ((void(__thiscall*)(u32**, u32*))0x33a4014)(out, &id);
        }
        from = next + 1;
    }
}
static void(__fastcall *o_clearDb)(u8*, int), (__fastcall *o_resetDb)(u8*, int);
static void __fastcall clearDb(u8* db, int edx) {
    o_clearDb(db, edx);
    clearTables();
}
static u8*(__fastcall *o_makeDb)(u8*, int);
static u8* __fastcall makeDb(u8* db, int edx) {
    g_makingDb = true;
    db = o_makeDb(db, edx);
    g_makingDb = false;
    return db;
}
static void __fastcall resetDb(u8* db, int edx) {
    o_resetDb(db, edx);
    clearTables();
}

// Renderer. Handles keep the slot in 15 bits; the game asks for far fewer slots than that.
static int(__cdecl* o_startRenderer)(u32*);
static int __cdecl startRenderer(u32* cfg) {
    logf("limits: renderer slots were: vertex buffers %u, index buffers %u, %u, %u, textures %u", cfg[2], cfg[3],
         cfg[4], cfg[5], cfg[6]);
    for (int i = 2; i <= 6; i++) cfg[i] = 0x7ff0;
    int r = o_startRenderer(cfg);
    logf("limits: renderer started with %u slots each: %d", cfg[2], r);
    return r;
}

// Models. A file may store 32-bit indices (type 2, a mesh can then have more than 65536 vertices) and the
// renderer can use them, but the loader always makes a 16-bit buffer and copies 2 bytes per index into it.
// Making and filling a 32-bit one here is enough: that copy then writes the same bytes to its first half.
__attribute__((regparm(1))) static u32 modelIndices(u8* faces, u32 count, u32, u32) {
    bool wide = faces && *(u32*)(faces + 0xc) == 2;
    u32 r = ((u32(__cdecl*)(u32, u32, void*))0x419dd43)(count, wide, wide ? *(void**)(faces + 0x20) : 0);
    if (wide) logf("limits: mesh with %u 32-bit indices: %s", count, r ? "ok" : "failed");
    static u32 told = 2047;  // the last slot the game has without us
    if (r >> 17 > told) {
        logf("limits: index buffer slot %u in use", r >> 17);
        told = r >> 17 | 0xff;
    }
    return r;
}

static void liftLimits() {
    if (!GetPrivateProfileIntA("limits", "enabled", 0, g_ini)) return;
    static const u8 idx[] = {0x55, 0x89, 0xe5, 0x8b, 0x45, 0x08};
    static const u8 find[] = {0x55, 0x89, 0xe5, 0x51, 0x8b, 0x91, 0x4c, 0x29, 0xec, 0x00};
    static const u8 findB[] = {0x55, 0x89, 0xe5, 0x51, 0x53, 0x66, 0x8b, 0x5d, 0x08};
    static const u8 add[] = {0x55, 0x89, 0xe5, 0x8b, 0x81, 0x00, 0x05, 0x00, 0x00};
    static const u8 addB[] = {0x55, 0x89, 0xe5, 0x8b, 0x81, 0x20, 0x12, 0x00, 0x00};
    static const u8 seh[] = {0x55, 0x89, 0xe5, 0x6a, 0xff};
    static const u8 db[] = {0x55, 0x89, 0xe5, 0x51, 0x53};
    static const u8 make[] = {0x55, 0x89, 0xe5, 0x6a, 0xff, 0x68, 0x8d, 0xdc, 0x4d, 0x04};
    static const u8 place[] = {0x83, 0xe1, 0x7f}, noCut[] = {0x83, 0xe1, 0xff};
    static void* unused;
    static const struct { u32 at; const u8* want; int n; void* hook; void** orig; } hooks[] = {
        {0x381e842, idx, 6, (void*)entryAt<Stadium>, &unused},
        {0x381e862, idx, 6, (void*)sequenceAt<Stadium>, &unused},
        {0x381e882, idx, 6, (void*)setSequence<Stadium>, &unused},
        {0x3822b7f, find, 10, (void*)findEntry<Stadium>, &unused},
        {0x38261df, add, 9, (void*)addStadium, &unused},
        {0x3826349, seh, 5, (void*)listRegion<Stadium>, &unused},
        {0x381e8a2, idx, 6, (void*)entryAt<Ball>, &unused},
        {0x381e8c2, idx, 6, (void*)setSequence<Ball>, &unused},
        {0x3822c05, findB, 9, (void*)findEntry<Ball>, &unused},
        {0x383035b, addB, 9, (void*)addBall, &unused},
        {0x3830808, seh, 5, (void*)listRegion<Ball>, &unused},
        {0x381e8e2, idx, 6, (void*)entryAt<Boots>, &unused},
        {0x381e902, idx, 6, (void*)sequenceAt<Boots>, &unused},
        {0x381e922, idx, 6, (void*)setSequence<Boots>, &unused},
        {0x381e942, idx, 6, (void*)entryAt<Gloves>, &unused},
        {0x381e962, idx, 6, (void*)sequenceAt<Gloves>, &unused},
        {0x381e982, idx, 6, (void*)setSequence<Gloves>, &unused},
        {0x3820a63, db, 5, (void*)clearDb, (void**)&o_clearDb},
        {0x3821142, db, 5, (void*)resetDb, (void**)&o_resetDb},
        {0x3821a50, make, 10, (void*)makeDb, (void**)&o_makeDb},
    };
    // all or nothing: with half of these, two sets of tables would be in use
    bool all = matches(0x3848ba4, place, 3, "limits");
    for (auto& h : hooks) all = matches(h.at, h.want, h.n, "limits") && all;
    if (all) {
        for (auto& h : hooks) detour("table", h.at, h.want, h.n, h.hook, h.orig);
        write(0x3848ba4, noCut, 3);  // the place in a region was cut to 7 bits
    }
    detour("renderer slots", 0x419ad97, idx, 6, (void*)startRenderer, (void**)&o_startRenderer);
    recall("model indices", 0x3e5a467, 0x419dd43, (void*)modelIndices);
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
    liftLimits();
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
    static const u8 cond[] = {0x55, 0x89, 0xe5, 0x53, 0x56};
    static const u8 read[] = {0x55, 0x89, 0xe5, 0x6a, 0xff};
    detour("scene table", 0x411b4df, read, 5, (void*)readScenes, (void**)&o_readScenes);
    detour("scene cuts", 0x410942f, cond, 5, (void*)conditions, (void**)&o_conditions);
    static const u8 apply[] = {0x55, 0x89, 0xe5, 0x83, 0xec, 0x08};
    if (detour("settings help", 0x33c2313, aud, 5, (void*)setHelp, (void**)&o_setHelp) &&
        detour("settings apply", 0x32caf60, apply, 6, (void*)applyPage, (void**)&o_applyPage) &&
        detour("settings page", 0x32cb507, aud, 5, (void*)buildPage, (void**)&o_buildPage))
        detour("settings layout", 0x380e969, aud, 5, (void*)unpack, (void**)&o_unpack);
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
    logf("Twelfth Man in %s", exe);
    if (!GetPrivateProfileIntA("main", "enabled", 1, g_ini)) {
        logf("disabled in 4cc.ini");
        return TRUE;
    }
    loadConfig();
    install();
    CloseHandle(CreateThread(0, 0, watchConfig, 0, 0, 0));
    return TRUE;
}
