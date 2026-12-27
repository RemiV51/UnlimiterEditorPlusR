// TMUnlimiter: is it there, which version is it, and the few things inside it that Editor Plus uses.
// Their addresses are different in every version, so nothing here is a fixed address: all of it is looked up. What the versions
// 2.0.0 to 2.0.9-rc.1 have in common is listed in docs/research.md under "Other TMUnlimiter versions".
#pragma once
#include "game.h"

enum Host { HOST_MISSING, HOST_OLD, HOST_RIGHT };
static DWORD g_hostBase, g_hostEnd;
static char g_hostVersion[40];                                          // as TMUnlimiter shows it, or empty
static DWORD g_rebuild;                                                 // see FindRebuild; 0 = not found
static bool InHost(DWORD a, DWORD size = 4) { TRACE("address=0x%08lX, size=%lu", a, size); return a >= g_hostBase && a < g_hostEnd && size <= g_hostEnd - a; }

// Calls use(start, end) for every section with or without code
template <class F> static void Sections(bool code, F use) {
    TRACE("code=%d, callback=<callable>", code);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_hostBase + At(g_hostBase, 0x3C));
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        DWORD start = g_hostBase + s[i].VirtualAddress, size = s[i].Misc.VirtualSize;
        bool wanted = ((s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) == code;
        if (wanted && size && InHost(start, size) && Readable(start)) use((const char*)start, (const char*)start + size);
    }
}
static const char* Find(const char* p, const char* end, const char* text) {
    TRACE("start=%p, end=%p, text=\"%s\"", p, end, text);
    size_t n = strlen(text);
    for (; (size_t)(end - p) >= n && (p = (const char*)memchr(p, text[0], end - p - n + 1)) != NULL; p++) if (!memcmp(p, text, n)) return p;
    return NULL;
}
// The version stands between `before` and `after`: "TMUnlimiter 2.0.9-rc.1 by Tomek0055"
static bool ReadVersion(const char* before, const char* after) {
    TRACE("before=\"%s\", after=\"%s\"", before, after);
    Sections(false, [&](const char* p, const char* end) {
        for (; !g_hostVersion[0] && (p = Find(p, end, before)) != NULL; p++) {
            const char* v = p + strlen(before); int n = 0;
            while (v + n < end && n < 39 && (isalnum((BYTE)v[n]) || strchr(".-+", v[n]) && v[n])) n++;
            if (!isdigit((BYTE)v[0]) || (size_t)(end - v - n) < strlen(after) || memcmp(v + n, after, strlen(after))) continue;
            memcpy(g_hostVersion, v, n); g_hostVersion[n] = 0;
        }
    });
    return g_hostVersion[0] != 0;
}
// TMUnlimiter's function that puts a block from a saved copy into the track. Undo uses it at three places in the game, each through
// push esi / push edi / call it / add esp,8 / jmp [..]. No other function has three of these.
static void FindRebuild() {
    TRACE("");
    DWORD to[32]; int count[32], n = 0;
    Sections(true, [&](const char* start, const char* end) {
        for (const BYTE* p = (const BYTE*)start; p + 16 <= (const BYTE*)end; p++) {
            if (p[0] != 0x56 || p[1] != 0x57 || p[2] != 0xE8 || p[7] != 0x83 || p[8] != 0xC4 || p[9] != 8 || p[10] != 0xFF || p[11] != 0x25) continue;
            DWORD target = (DWORD)p + 7 + At((DWORD)p, 3); int i = 0;
            if (target < (DWORD)start || target >= (DWORD)end) continue;
            while (i < n && to[i] != target) i++;
            if (i == n) { if (n == 32) continue; to[n] = target; count[n++] = 0; }
            count[i]++;
        }
    });
    int found = 0;
    for (int i = 0; i < n; i++) if (count[i] == 3) { g_rebuild = to[i]; found++; }
    if (found != 1) g_rebuild = 0;
}
static Host ReadHost(DWORD base) {
    TRACE("base=0x%08lX", base);
    static DWORD known; static Host host;
    if (!base) return HOST_MISSING;
    if (base == known) return host;
    known = base; host = HOST_OLD; g_hostVersion[0] = 0; g_rebuild = 0;
    SAFE_TRY {
        g_hostBase = base; g_hostEnd = base + ((IMAGE_NT_HEADERS*)(base + At(base, 0x3C)))->OptionalHeader.SizeOfImage;
        bool two = false;                                               // tracks of TMUnlimiter 2.0, for a version that is written differently
        Sections(false, [&](const char* p, const char* end) { two = two || Find(p, end, "SVersionBackendUnlimiter20@TMUnlimiter@@"); });
        if (ReadVersion("TMUnlimiter ", " by ") || ReadVersion("Version=\"", "\"") ? atoi(g_hostVersion) >= 2 : two) host = HOST_RIGHT;
        if (host == HOST_RIGHT) FindRebuild();
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { Log("TMUnlimiter could not be read"); host = HOST_OLD; }
    Log("TMUnlimiter %s at %08lX to %08lX, rebuild at +%lX", g_hostVersion[0] ? g_hostVersion : "of an unknown version", base, g_hostEnd,
        g_rebuild ? g_rebuild - base : 0);
    if (host == HOST_RIGHT && strcmp(g_hostVersion, UNLIMITER_TESTED))
        Log("NOTE: Editor Plus was only tested with TMUnlimiter " UNLIMITER_TESTED ". With this version it may not work right.");
    return host;
}

// The name of TMUnlimiter's class an object belongs to, from the information the compiler puts before each method table
static bool IsHostClass(DWORD object, const char* name) {
    TRACE("object=0x%08lX, class=\"%s\"", object, name);
    DWORD table = object ? At(object, 0) : 0, info = InHost(table - 4) ? At(table - 4, 0) : 0, type = InHost(info, 16) ? At(info, 12) : 0;
    char full[80]; int n = _snprintf(full, sizeof full, ".?AV%s@TMUnlimiter@@", name);
    return n > 0 && n < (int)sizeof full && InHost(type, 8 + n + 1) && !memcmp((void*)(type + 8), full, n + 1);
}
static bool IsKind(DWORD object, DWORD type) { TRACE("object=0x%08lX, type=0x%08lX", object, type); return ((DWORD(__thiscall*)(DWORD, DWORD))At(At(object, 0), 0x10))(object, type) != 0; }
// What TMUnlimiter attached to an object of the game, by class. The list is the game's own.
static DWORD Attached(DWORD object, DWORD type) {
    TRACE("object=0x%08lX, type=0x%08lX", object, type);
    DWORD list = At(object, 0x0C);
    for (DWORD i = 0; list && i < At(list, 0); i++) { DWORD o = At(At(list, 4), i * 4); if (o && IsKind(o, type)) return o; }
    return 0;
}
static DWORD ExtraOf(DWORD block) { TRACE("block=0x%08lX", block); return Attached(block, 0x3F019000); }                   // rotation, scale, groups; or 0
// The "Current track version" of TMUnlimiter's settings: 0 Vanilla, 1 to 6 older TMUnlimiter versions, 7 TMUnlimiter 2.0
static DWORD TrackVersion(DWORD map) {
    TRACE("map=0x%08lX", map);
    static const DWORD UNKNOWN_VERSION = 99;
    DWORD data = Attached(map, 0x3F001000), rules = data ? At(data, 0x1C) : 0;
    if (!data) return 0;
    if (!rules || !Readable(rules) || !InHost(At(rules, 0), 12) || !InHost(At(At(rules, 0), 8))) return UNKNOWN_VERSION;
    return ((DWORD(__thiscall*)(DWORD))At(At(rules, 0), 8))(rules);
}
