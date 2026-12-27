// Unlimiter Editor Plus: an add-on for TMUnlimiter's editor. A panel behind the block icons, a button for Terraform mode (terrain.h),
// one for oversize mode (oversize.h) and one for copy mode (copy.h). This file finds TMUnlimiter, hooks the editor and runs the parts.
#include "version.h"
#include "terrain.h"
#include "oversize.h"
#include "copy.h"

static const DWORD CATALOG = 0xB38734;                // method table of the block editor
static const DWORD SLOT_MOUSE = 0xA8, SLOT_PLACE = 0x104, MOUSE_FN = 0x477A50;
static DWORD g_mouseFn;
#ifdef MINGW_W32
extern "C" {
DWORD g_mouseFnAsm = 0;
}
#endif

// Editor Plus needs TMUnlimiter 2.0 or newer. With an older one, or without it, nothing in the game is changed.
#define UNLIMITER L"TMUnlimiter.dll"
static Host FindHost() { TRACE(""); return ReadHost((DWORD)GetModuleHandleW(UNLIMITER)); }
static void SayOff(Host host) {
    TRACE("host=%d", host);
    if (host == HOST_MISSING) Log("SWITCHED OFF: TMUnlimiter is not loaded. Editor Plus needs TMUnlimiter 2.0 or newer.");
    else Log("SWITCHED OFF: TMUnlimiter %s is too old. Editor Plus needs TMUnlimiter 2.0 or newer.", g_hostVersion);
}

static bool Matches(DWORD slot, DWORD expect) {
    TRACE("slot=0x%08lX, expect=0x%08lX", slot, expect);
    slot += g_shift; expect += g_shift;
    if (!Readable(slot)) { Log("slot %08lX not readable", slot); return false; }
    if (At(slot, 0) != expect) { Log("slot %08lX holds %08lX, expected %08lX", slot, At(slot, 0), expect); return false; }
    return true;
}
static bool Swap(DWORD slot, DWORD fn) {
    TRACE("slot=0x%08lX, fn=0x%08lX", slot, fn);
    slot += g_shift;
    DWORD old;
    if (!VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old)) { Log("cannot write slot %08lX", slot); return false; }
    InterlockedExchange((LONG*)slot, (LONG)fn);
    VirtualProtect((void*)slot, 4, old, &old);
    return true;
}

static void Restore(DWORD slot, DWORD ours, DWORD original) {               // unless another mod came after us
    TRACE("slot=0x%08lX, ours=0x%08lX, original=0x%08lX", slot, ours, original);
    if (At(slot + g_shift, 0) == ours) Swap(slot, original);
}

static int __fastcall PlaceStub(DWORD editor, DWORD unused, DWORD block) {
    TRACE("editor=0x%08lX, unused=0x%08lX, block=0x%08lX", editor, unused, block);
    if (g_terraform && block) {
        DWORD zone = ZoneOf(Collection(MapOf(editor)), block);
        if (zone) { Terraform(editor, zone); return 1; }
    }
    return PlaceArea_F()(editor, block);
}

// The panel was clicked beside the icons: selects the block of that cell
static void ClickBeside(DWORD ui) {
    TRACE("ui=0x%08lX", ui);
    HWND w = GetForegroundWindow(); POINT p; RECT r;
    if (!GetCursorPos(&p) || !ScreenToClient(w, &p) || !GetClientRect(w, &r) || !r.right || !r.bottom) return;
    int k = CellAt(p.x * SCREEN_W / r.right, p.y * SCREEN_H / r.bottom);
    if (k >= 0) ClickSlot(ui, k);
}

// Called between frames. `editor` was checked by the caller.
static void PanelUpdate(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    g_uiShown = false;
    if (g_panelOff) return;
    SAFE_TRY {
        DWORD ui = At(editor, 0xB8);
        if (!ui || !Readable(ui) || At(ui, 0x34) != editor) return;
        DWORD frame = At(ui, 0x84);
        if (!frame || !Readable(frame) || At(frame, 0) != FRAME + g_shift) return;
        if (!Contains(frame, g_panel)) {
            AddPanel(frame);
            AddCopyPanel(frame);
#ifdef DEVELOPER
            static bool logged;
            if (!logged) { logged = true; LogFrame(frame); }
#endif
        }
        if (At(frame, 0xFC) & 0x4000) return;                                        // the whole interface is hidden
        g_uiShown = true;
        Show(g_panel, true); Show(g_hill, true);
        ShowOn(g_hill, g_terraform);
        Show(g_copyButton, !g_copyOff); ShowOn(g_copyButton, g_copy);
        UpdateOversize(editor, TrackVersion(MapOf(editor)));
        UpdateIcons(editor, ui);
        if (g_panelClicked) { g_panelClicked = false; ClickBeside(ui); }
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        Log("panel: FAILED, switched off until the game restarts");
        g_panelOff = true; g_terraform = g_oversize = false; SetCopy(editor, false, true);     // no button left to turn it off with
    }
}

static DWORD g_seen, g_seenTable;                    // the block editor and its method table, from its mouse handler

// Runs from a timer, which the game's message loop calls in the same thread, and from the mouse handler
static void Poll() {
    TRACE("");
    if (!g_seen) { g_hillClicked = false; return; }
    if (!Readable(g_seen) || At(g_seen, 0) != g_seenTable) {                // the editor was closed
        g_seen = 0; g_hillClicked = g_sizeClicked = g_panelClicked = false;
        ForgetCopy();
        if (g_terraform || g_oversize) Log("editor closed: modes off");
        g_terraform = g_oversize = false;
        ForgetBlocks();
        return;
    }
    if (g_hillClicked) {
        g_hillClicked = false; g_terraform = !g_terraform; SetCopy(g_seen, false, true);
        Log("terraform %s", g_terraform ? "on" : "off");
        Sound(g_seen, g_terraform ? SOUND_ON : SOUND_OFF);
    }
}
static void CALLBACK OnTimer(HWND window, UINT message, UINT_PTR timerId, DWORD time) {
    TRACE("window=%p, message=%u, timerId=%llu, time=%lu", window, message, (unsigned long long)timerId, time);
    static bool busy;                                                       // loading a block may handle messages
    if (busy) return;
    busy = true;
    Poll();
    if (g_seen) PanelUpdate(g_seen);
    if (g_seen && g_uiShown) UpdateCopy(g_seen);                            // not during a test drive, for example
    else ForgetClicks();                                                    // nor later, when the interface is back
    busy = false;
}

static void MouseStub();
extern "C" void __cdecl OnMouse(DWORD editor, MouseEvent* event) {
    TRACE("editor=0x%08lX, event=%p", editor, event);
    static bool timer, checked, off;
    if (!checked) {                                                         // all mods are loaded by now
        checked = true;
        Host host = FindHost();
        if (host != HOST_RIGHT) {
            off = true; SayOff(host);
            Restore(CATALOG + SLOT_PLACE, FUNCTION_ADDRESS(PlaceStub), PlaceArea_AT + g_shift); Restore(CATALOG + SLOT_MOUSE, FUNCTION_ADDRESS(MouseStub), g_mouseFn);
        } else if (!g_rebuild) { g_copyOff = true; Log("copy: not available, TMUnlimiter's rebuild function was not found"); }
    }
    if (off) return;
    g_seen = editor; g_seenTable = At(editor, 0);
    if (!timer) {
        timer = true;
        Log(SetTimer(NULL, 0, 15, OnTimer) ? "timer started" : "no timer, no buttons");
    }
    Poll();
    if (g_size && !g_panelOff && !g_oversize) KeepInside(editor, event);      // only where the button to change it exists
    if (g_copy) TakeClick(editor, event);
}

#ifdef _MSC_VER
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
#else
__attribute__((naked)) static void MouseStub() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "pushl 40(%esp)\n\t"
        "pushl %ecx\n\t"
        "call _OnMouse\n\t"
        "addl $8, %esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "jmp *_g_mouseFnAsm\n\t");
}
#endif

// Writes the place of a crash to the log. The game may also handle some of these itself.
static LONG CALLBACK OnException(EXCEPTION_POINTERS* x) {
    TRACE("exception=%p", x);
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
            else if (InHost(v)) n += sprintf(stack + n, " %lX", v);
        }
    }
    bool game = at >= lo && at < lo + 0xA69000;
    Log("access violation at %08lX (%s) address %08lX, stack:%s", game ? at - g_shift : at, game ? "game" : "other module",
        (DWORD)x->ExceptionRecord->ExceptionInformation[1], stack);
    return EXCEPTION_CONTINUE_SEARCH;
}

// TMLoader injects DLLs through an import of export number 1 (as Microsoft Detours does).
// Without this export Windows refuses to start the game. TMUnlimiter also exports exactly one function, as number 1.
#ifdef _MSC_VER
#pragma comment(linker, "/EXPORT:EditorPlusExport=_EditorPlusExport,@1")
#endif
// Nothing calls it in the game. The load test does, in place of a click on the Terraform button.
extern "C" void __cdecl EditorPlusExport() { TRACE(""); g_hillClicked = true; }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    TRACE("instance=%p, reason=%lu, reserved=%p", inst, reason, reserved);
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    DWORD n = GetModuleFileNameW(inst, g_log, MAX_PATH);
    if (!n || n >= MAX_PATH - 4) return TRUE;
    wcscpy(wcsrchr(g_log, L'.'), L".log");
    if (FILE* f = _wfopen(g_log, L"w")) fclose(f);                          // only the last start is of interest
    LoadDebugSetting();
    g_shift = (DWORD)GetModuleHandleW(NULL) - 0x400000;
    g_mouseFn = MOUSE_FN + g_shift;
#ifdef MINGW_W32
    g_mouseFnAsm = g_mouseFn;
#endif
    Log("Editor Plus " EDITOR_PLUS_VERSION " for TMUnlimiter 2.0 and newer, tested with " UNLIMITER_TESTED ", exe=%p unlimiter=%p",
        GetModuleHandleW(NULL), GetModuleHandleW(UNLIMITER));
    Host host = FindHost();
    if (host == HOST_OLD) { SayOff(host); return TRUE; }                       // nothing was changed yet
    bool ok = Matches(CATALOG + SLOT_MOUSE, MOUSE_FN);
    ok = Matches(CATALOG + SLOT_PLACE, PlaceArea_AT) && ok;
    ok = SameCode("game", EXPECTED) && ok;
    if (ok && !PanelGameMatches()) g_panelOff = true;
    if (ok && !CopyGameMatches()) g_copyOff = true;
    if (!ok || !BuildTable()) { Log("game does not match, doing nothing"); return TRUE; }
    AddVectoredExceptionHandler(0, OnException);
    ok = Swap(CATALOG + SLOT_PLACE, FUNCTION_ADDRESS(PlaceStub)) && Swap(CATALOG + SLOT_MOUSE, FUNCTION_ADDRESS(MouseStub));
    Log(!ok ? "only partly active" : host == HOST_RIGHT ? "ready" : "TMUnlimiter is not loaded yet, looking again when the editor opens");
    return TRUE;
}
