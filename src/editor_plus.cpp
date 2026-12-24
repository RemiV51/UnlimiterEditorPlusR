// Unlimiter Editor Plus: an add-on for TMUnlimiter's editor. A panel behind the block icons, a button for Terraform mode
// (terrain.h) and one for oversize mode (oversize.h). This file finds TMUnlimiter, hooks the editor and runs the parts.
#include "version.h"
#include "terrain.h"
#include "oversize.h"

static const DWORD CATALOG = 0xB38734;                // method table of the block editor
static const DWORD SLOT_MOUSE = 0xA8, SLOT_PLACE = 0x104, MOUSE_FN = 0x477A50;
static DWORD g_mouseFn;

// Editor Plus uses functions and tables inside TMUnlimiter by address. They are different in every build, and calling the
// wrong place would crash the game. So it only runs with the one build it was made for, and not at all without TMUnlimiter.
#define UNLIMITER L"TMUnlimiter.dll"
enum Host { HOST_MISSING, HOST_OTHER, HOST_RIGHT };
static Host FindHost() {
    static const BYTE BUILD[8] = { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x4C, 0x01, 0x00 };         // builds the interface
    static const BYTE EXTRA[8] = { 0x53, 0x8B, 0xD9, 0x56, 0x57, 0x8B, 0x4B, 0x0C }, VERSION[8] = { 0x8B, 0x49, 0x1C, 0x8B, 0x01, 0xFF, 0x60, 0x08 };
    const DWORD base = (DWORD)GetModuleHandleW(UNLIMITER);
    if (!base) return HOST_MISSING;
    return base == 0x3F000000 && At(base + At(base, 0x3C), 8) == 0x6A459B4C && Readable(0x3F01D160) && !memcmp((void*)0x3F01D160, BUILD, 8)
        && !memcmp((void*)0x3F00EF40, EXTRA, 8) && !memcmp((void*)0x3F0178D0, VERSION, 8) ? HOST_RIGHT : HOST_OTHER;
}
static void SayOff(Host host) {
    Log(host == HOST_MISSING ? "SWITCHED OFF: TMUnlimiter is not loaded. Editor Plus needs TMUnlimiter " UNLIMITER_VERSION "."
                        : "SWITCHED OFF: this is another version of TMUnlimiter. Editor Plus only works with TMUnlimiter " UNLIMITER_VERSION ".");
}
// The "Current track version" of TMUnlimiter's settings: 0 Vanilla, 1 to 6 older TMUnlimiter versions, 7 TMUnlimiter 2.0
static DWORD TrackVersion(DWORD map) {
    typedef DWORD(__thiscall* Get)(DWORD);
    DWORD extra = ((Get)0x3F00EF40)(map);                               // what TMUnlimiter keeps for this track
    return extra ? ((Get)0x3F0178D0)(extra) : 0;
}

static bool Matches(DWORD slot, DWORD expect) {
    slot += g_shift; expect += g_shift;
    if (!Readable(slot)) { Log("slot %08lX not readable", slot); return false; }
    if (At(slot, 0) != expect) { Log("slot %08lX holds %08lX, expected %08lX", slot, At(slot, 0), expect); return false; }
    return true;
}
static bool Swap(DWORD slot, void* fn) {
    slot += g_shift;
    DWORD old;
    if (!VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old)) { Log("cannot write slot %08lX", slot); return false; }
    InterlockedExchange((LONG*)slot, (LONG)fn);
    VirtualProtect((void*)slot, 4, old, &old);
    return true;
}

static void Restore(DWORD slot, void* ours, DWORD original) {               // unless another mod came after us
    if (At(slot + g_shift, 0) == (DWORD)ours) Swap(slot, (void*)original);
}

static int __fastcall PlaceStub(DWORD editor, DWORD, DWORD block) {
    if (g_terraform && block) {
        DWORD zone = ZoneOf(At(At(editor, 0x20), 0x90), block);
        Log("place: block table=%08lX kind=%lu, %s", At(block, 0), At(block, 0x7C), zone ? "terrain" : "not terrain, left to TMUnlimiter");
        if (zone) { Terraform(editor, zone); return 1; }
    }
    return PlaceArea_F()(editor, block);
}

// Called between frames. `editor` was checked by the caller.
static void PanelUpdate(DWORD editor) {
    if (g_panelOff) return;
    __try {
        DWORD ui = At(editor, 0xB8);
        if (!ui || !Readable(ui) || At(ui, 0x34) != editor) return;
        DWORD frame = At(ui, 0x84);
        if (!frame || !Readable(frame) || At(frame, 0) != FRAME + g_shift) return;
        if (!Contains(frame, g_panel)) {
            AddPanel(frame);
#ifdef DEVELOPER
            static bool logged;
            if (!logged) { logged = true; LogFrame(frame); }
#endif
        }
        if (At(frame, 0xFC) & 0x4000) return;                                        // the whole interface is hidden
        Show(g_panel, true); Show(g_hill, true);
        ShowOn(g_hill, g_terraform);
        UpdateOversize(editor, TrackVersion(At(editor, 0x20)));
        UpdateIcons(editor, ui);
        if (g_panelClicked) {
            g_panelClicked = false;
            HWND w = GetForegroundWindow(); POINT p; RECT r;
            if (!GetCursorPos(&p) || !ScreenToClient(w, &p) || !GetClientRect(w, &r) || !r.right || !r.bottom) return;
            int k = CellAt(p.x * SCREEN_W / r.right, p.y * SCREEN_H / r.bottom);
            bool done = k >= 0 && ClickSlot(ui, k);
            Log("panel: click at %ld,%ld of %ldx%ld, cell %d%s", p.x, p.y, r.right, r.bottom, k + 1, done ? " selected" : "");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("panel: FAILED, switched off until the game restarts");
        g_panelOff = true; g_terraform = g_oversize = false;                         // no button left to turn it off with
    }
}

static DWORD g_seen, g_seenTable;                    // the block editor and its method table, from its mouse handler

// Runs from a timer, which the game's message loop calls in the same thread, and from the mouse handler
static void Poll() {
    if (!g_seen) { g_hillClicked = false; return; }
    if (!Readable(g_seen) || At(g_seen, 0) != g_seenTable) {                // the editor was closed
        g_seen = 0; g_hillClicked = g_sizeClicked = g_panelClicked = false;
        if (g_terraform || g_oversize) Log("editor closed: modes off");
        g_terraform = g_oversize = false;
        ForgetBlocks();
        return;
    }
    if (g_hillClicked) {
        g_hillClicked = false; g_terraform = !g_terraform;
        Log("terraform %s", g_terraform ? "on" : "off");
        Sound(g_seen, g_terraform ? SOUND_ON : SOUND_OFF);
    }
}
static void CALLBACK OnTimer(HWND, UINT, UINT_PTR, DWORD) {
    static bool busy;                                                       // loading a block may handle messages
    if (busy) return;
    busy = true;
    Poll();
    if (g_seen) PanelUpdate(g_seen);
    busy = false;
}

static void MouseStub();
static void __cdecl OnMouse(DWORD editor, MouseEvent* event) {
    static bool timer, checked, off;
    if (!checked) {                                                         // all mods are loaded by now
        checked = true;
        Host host = FindHost();
        if (host != HOST_RIGHT) { off = true; SayOff(host); Restore(CATALOG + SLOT_PLACE, PlaceStub, PlaceArea_AT + g_shift); Restore(CATALOG + SLOT_MOUSE, MouseStub, g_mouseFn); }
    }
    if (off) return;
    g_seen = editor; g_seenTable = At(editor, 0);
    if (!timer) {
        timer = true;
        Log(SetTimer(NULL, 0, 15, OnTimer) ? "timer started" : "no timer, no buttons");
    }
    Poll();
    if (g_size && !g_panelOff && !g_oversize) KeepInside(editor, event);      // only where the button to change it exists
}

__declspec(naked) static void MouseStub() {
    __asm { pushfd
            pushad
            push dword ptr [esp + 40]
            push ecx
            call OnMouse
            add esp, 8
            popad
            popfd
            jmp dword ptr [g_mouseFn] }
}

// Writes the place of a crash to the log. The game may also handle some of these itself.
static LONG CALLBACK OnException(EXCEPTION_POINTERS* x) {
    static LONG count;
    if (x->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || InterlockedIncrement(&count) > 5) return EXCEPTION_CONTINUE_SEARCH;
    DWORD at = (DWORD)x->ExceptionRecord->ExceptionAddress, sp = x->ContextRecord->Esp, lo = 0x400000 + g_shift;
    char stack[400] = ""; int n = 0;
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery((void*)sp, &m, sizeof m) && m.State == MEM_COMMIT) {
        DWORD end = (DWORD)m.BaseAddress + m.RegionSize;
        for (DWORD p = sp; p + 4 <= end && p < sp + 0x600 && n < 360; p += 4) {
            DWORD v = *(DWORD*)p;
            if (v >= lo + 0x1000 && v < lo + 0x728000) n += sprintf(stack + n, " %lX", v - g_shift);
            else if (v >= 0x3F001000 && v < 0x3F136000) n += sprintf(stack + n, " %lX", v);
        }
    }
    bool game = at >= lo && at < lo + 0xA69000;
    Log("access violation at %08lX (%s) address %08lX, stack:%s", game ? at - g_shift : at, game ? "game" : "other module",
        (DWORD)x->ExceptionRecord->ExceptionInformation[1], stack);
    return EXCEPTION_CONTINUE_SEARCH;
}

// TMLoader injects DLLs through an import of export number 1 (as Microsoft Detours does).
// Without this export Windows refuses to start the game. TMUnlimiter also exports exactly one function, as number 1.
#pragma comment(linker, "/EXPORT:EditorPlusExport=_EditorPlusExport,@1")
// Nothing calls it in the game. The load test does, in place of a click on the Terraform button.
extern "C" void __cdecl EditorPlusExport() { g_hillClicked = true; }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    DWORD n = GetModuleFileNameW(inst, g_log, MAX_PATH);
    if (!n || n >= MAX_PATH - 4) return TRUE;
    wcscpy(wcsrchr(g_log, L'.'), L".log");
    if (FILE* f = _wfopen(g_log, L"w")) fclose(f);                          // only the last start is of interest
    g_shift = (DWORD)GetModuleHandleW(NULL) - 0x400000;
    g_mouseFn = MOUSE_FN + g_shift;
    Log("Editor Plus " EDITOR_PLUS_VERSION " for TMUnlimiter " UNLIMITER_VERSION ", exe=%p unlimiter=%p", GetModuleHandleW(NULL), GetModuleHandleW(UNLIMITER));
    Host host = FindHost();
    if (host == HOST_OTHER) { SayOff(host); return TRUE; }                       // nothing was changed yet
    bool ok = Matches(CATALOG + SLOT_MOUSE, MOUSE_FN);
    ok = Matches(CATALOG + SLOT_PLACE, PlaceArea_AT) && ok;
    for (auto& e : EXPECTED)
        if (!Readable(e.at + g_shift) || memcmp((void*)(e.at + g_shift), e.code, 8)) { Log("code at %lX differs", e.at); ok = false; }
    if (ok && !PanelGameMatches()) g_panelOff = true;
    if (!ok || !BuildTable()) { Log("game does not match, doing nothing"); return TRUE; }
    AddVectoredExceptionHandler(0, OnException);
    ok = Swap(CATALOG + SLOT_PLACE, PlaceStub) && Swap(CATALOG + SLOT_MOUSE, MouseStub);
    Log(!ok ? "only partly active" : host == HOST_RIGHT ? "ready" : "TMUnlimiter is not loaded yet, looking again when the editor opens");
    return TRUE;
}
