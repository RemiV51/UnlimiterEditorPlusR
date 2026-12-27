// Copy mode, part 4: the mode itself. The mouse handler only notes what was done (TakeClick), the timer acts on it between frames (UpdateCopy).
#pragma once
#include "copy_mark.h"

// Fields of the editor
static const DWORD ERASE_BUTTON = 0x4C, VIEWING = 0x41C, PLACE_BUTTON = 0x440, PLACE_BUTTON_WAS = 0x444, BULLDOZER = 0x464, DRAGGING = 0x518;
static const DWORD LAST_CURSOR = 0x3D8;

static int g_active;                                                    // the tool: MARK or PASTE
static bool g_redraw, g_say;                                            // the tiles or the message have to be made again
// Written by the mouse handler, used by the timer
static Coord g_copyAt, g_hover; static bool g_hoverKnown, g_copyPressed;
static int g_notches, g_turns;                                          // of the wheel and the right button
// Selecting
static Area g_area;
static bool g_marked, g_dragging, g_all;                                // g_all: everything is selected
static Coord g_dragFrom;
static int g_boxFrom, g_boxTall;                                        // the storey the box started on, and how far the wheel moved its other side
// Pasting
static bool g_pasteNow;                                                 // the Paste button
static Tile g_lastAt;                                                   // where the copy is shown
static bool g_pastedHere; static DWORD g_countAfter;                    // it was just pasted there, so the result is shown and not the preview
static DWORD g_held;                                                    // the block that was in hand before

// ---- The mouse
// How far this event moves the height: 1, -1 or 0. The game stops the cursor at the ground, so its own height is no use for a copy
// that is higher than the cursor. The caller (4A80A0) still has the input: +0 what it is (kind +C, number +10), +4 how much.
static int Notch(MouseEvent* e) {
    TRACE("event=%p, up=%lu, down=%lu", e, e ? e->up : 0, e ? e->down : 0);
    static bool told;
    SAFE_TRY {
        DWORD input = At((DWORD)e, 0x18C);
        if (*(DWORD*)((DWORD)e - 0x1C) != 0x4AA2ED + g_shift || !input) {
            if (!told) { told = true; Log("copy: the wheel is read from the cursor"); }
            return e->up ? 1 : e->down ? -1 : 0;
        }
        DWORD action = At(input, 0);
        if (!action || At(action, 0x0C)) return 0;
        float value = Float(input, 4);
        switch (At(action, 0x10)) {
            case 6: return value > 0.01f ? 1 : value < -0.01f ? -1 : 0;     // the wheel
            case 7: return At(input, 4) ? 1 : 0;                        // the game's own keys for it
            case 8: return At(input, 4) ? -1 : 0;
        }
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}
// From the mouse handler: in copy mode the editor never sees a button, so it places and erases nothing
static void TakeClick(DWORD editor, MouseEvent* e) {
    TRACE("editor=0x%08lX, event=%p, cursor=(%lu,%lu,%lu), buttons=(place=%lu, erase=%lu), direction=%lu->%lu",
        editor, e, e ? e->now.x : 0, e ? e->now.y : 0, e ? e->now.z : 0, e ? e->place : 0, e ? e->erase : 0, e ? e->oldDir : 0, e ? e->dir : 0);
    static bool viewing; static Coord last;
    const bool view = At(editor, VIEWING) != 0;                         // Alt: the mouse moves the view
    if (viewing && !view) At(editor, PLACE_BUTTON) = 0;                 // Alt was let go first: a button that is still down is no click
    viewing = view;
    if (!view) {
        // Events also come while the mouse is on the panel, with the cursor where it was. A copy only follows a cursor that moves, so
        // it stays at the place it was copied from while the tools are used.
        bool moved = !g_hoverKnown || e->now.x != last.x || e->now.z != last.z; last = e->now;
        if (moved || g_active == MARK) g_hover = e->now;
        g_hoverKnown = true;
        if (At(editor, PLACE_BUTTON)) { g_copyPressed = true; g_copyAt = g_active == MARK ? e->now : g_hover; }
        g_notches += Notch(e);
        if (e->rotated) g_turns += (e->dir - e->oldDir) & 3;            // right click, and every other way the game has to turn a block
        At(editor, PLACE_BUTTON) = 0;                                   // while Alt is down the game needs it, to move the view
    }
    At(editor, PLACE_BUTTON_WAS) = At(editor, DRAGGING) = At(editor, ERASE_BUTTON) = e->place = e->erase = 0;
}
static void ForgetClicks() { TRACE(""); g_copyPressed = g_pasteNow = false; g_notches = g_turns = 0; }
static bool ButtonDown() { TRACE(""); return (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0; }

// ---- The selected box
static Area Between(Coord a, Coord b) {
    TRACE("from=(%lu,%lu,%lu), to=(%lu,%lu,%lu)", a.x, a.y, a.z, b.x, b.y, b.z);
    auto Fit = [](DWORD v) { return min((int)v, MAP_MAX - 1); };
    return Area{ Fit(min(a.x, b.x)), Fit(min(a.z, b.z)), Fit(max(a.x, b.x)), Fit(max(a.z, b.z)), 0, 0 };
}
static bool SameColumns(const Area& a, const Area& b) { TRACE("left=(%d,%d)-(%d,%d), right=(%d,%d)-(%d,%d)", a.x0, a.z0, a.x1, a.z1, b.x0, b.z0, b.x1, b.z1); return a.x0 == b.x0 && a.z0 == b.z0 && a.x1 == b.x1 && a.z1 == b.z1; }
static void StartBox(Coord c) { TRACE("cursor=(%lu,%lu,%lu)", c.x, c.y, c.z); g_boxFrom = c.y; g_boxTall = 0; g_all = false; }      // at the cursor, also inside a hill
// The box is one storey high, at the height of the cursor. Only the wheel makes it higher, or lower than where it started.
static void FitBox(DWORD map, Area* a, int notches) {
    TRACE("map=0x%08lX, area=%p, scrollNotches=%d", map, a, notches);
    int last = max(1, (int)min(SizeY(map), (DWORD)STOREYS)) - 1, from = min(g_boxFrom, last), to = max(0, min(from + g_boxTall + notches, last));
    g_boxTall = to - from; a->y0 = min(from, to); a->y1 = max(from, to);
}
// Everything that was built: the smallest box around all blocks, also those outside, and all terrain that is not the plain ground of an
// empty track. So it can be moved. Blocks above the storeys copy mode works with stay out: they could be cut, but not pasted. false: there is nothing.
static bool WholeTrack(DWORD map, Area* a) {
    TRACE("map=0x%08lX, areaOut=%p", map, a);
    static Tile t[BLOCK_TILES]; const DWORD plain = PlainGround(map), ground = GroundLevel(map);
    *a = Area{ MAP_MAX, MAP_MAX, -1, -1, MAP_MAX, -1 };
    auto Add = [&](int x, int y, int z) {
        if (!OnGrid(x, z) || y < 0 || y >= STOREYS) return;
        a->x0 = min(a->x0, x); a->y0 = min(a->y0, y); a->z0 = min(a->z0, z);
        a->x1 = max(a->x1, x); a->y1 = max(a->y1, y); a->z1 = max(a->z1, z);
    };
    ReadGround(map, map);
    for (int x = 0; x < (int)SizeX(map) && x < MAP_MAX; x++) for (int z = 0; z < (int)SizeZ(map) && z < MAP_MAX; z++) {
        DWORD b = GroundAt(map, x, z);
        if (b && (InfoOf(b) != plain || YOf(b) != ground)) Add(x, YOf(b) + 1, z);
    }
    EachBlock(map, [&](DWORD b, DWORD) {
        if (!IsTerrain(b)) for (int n = TilesOf(b, t, BLOCK_TILES); n--; ) Add(t[n].x, t[n].y, t[n].z);
        else if (IsPiece(map, b) && IsRaised(b)) Add(XOf(b), YOf(b) + 1, ZOf(b));
    });
    return a->x1 >= 0;
}

// ---- On and off
// While the bulldozer is on, it moves the cursor to the blocks under the mouse and takes them in hand
static void BulldozerAway(DWORD editor) { TRACE("editor=0x%08lX", editor); if (At(editor, BULLDOZER)) BulldozerOff_F()(editor, 0); }
static void PutBlockAway(DWORD map) {                                   // no block in hand; the last one comes back when the mode ends
    TRACE("map=0x%08lX", map);
    if (!Held(map)) return;
    g_copyStep = "putting the block away";
    DWORD held = Held(map); AddRef_F()(held);
    if (g_held) Release_F()(g_held);
    g_held = held; SetHeld_F()(map, 0);
}
static void SetCopy(DWORD editor, bool on, bool quiet = false) {
    TRACE("editor=0x%08lX, enabled=%d, quiet=%d", editor, on, quiet);
    if (g_copy == on) return;
    ForgetClicks();
    g_copy = on; g_active = MARK; g_dragging = g_marked = g_all = g_hoverKnown = false; g_turn = g_lift = 0; g_redraw = g_say = true;
    if (on) g_terraform = false;
    Log("copy mode %s", on ? "on" : "off");
    if (!quiet) Sound(editor, on ? SOUND_ON : SOUND_OFF);
    SAFE_TRY {
        g_copyStep = "switching";
        if (on) { BulldozerAway(editor); MakeRed(editor); return; }     // the last copy is still there
        HideStates(editor); DropRed();
        DWORD map = MapOf(editor);
        if (g_held && !Held(map) && !At(editor, BULLDOZER)) SetHeld_F()(map, g_held);     // after the bulldozer the game does it
        if (g_held) Release_F()(g_held);
        g_held = 0;
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        Log("copy: FAILED while %s", g_copyStep);
        g_itemCount = 0; g_snapshot = g_red = g_redNode = g_held = 0;
    }
}
static void ForgetCopy() {                                              // the editor is gone, and with it the scene and the track
    TRACE("");
    ForgetClicks();
    g_copy = g_copyClicked = g_dragging = g_marked = g_blueOn = g_redOn = false; g_red = g_redNode = g_held = 0;
    SAFE_TRY { DropItems(); DropSnapshot(); } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { g_itemCount = 0; g_snapshot = 0; }
}

// ---- The tools
static bool CopyArea(DWORD editor) {
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", editor, g_area.x0, g_area.y0, g_area.z0, g_area.x1, g_area.y1, g_area.z1);
    DWORD map = MapOf(editor), track = 0;
    g_copyStep = "copying"; g_tooMuch = false;
    DWORD opened = TakeSnapshot(editor) ? OpenSnapshot(map, &track) : 0;
    if (opened) { ListItems(map, track, g_area); Release_F()(opened); }
    Log("copy: area %d,%d,%d to %d,%d,%d: %d parts, %d blocks", g_area.x0, g_area.y0, g_area.z0, g_area.x1, g_area.y1, g_area.z1, g_itemCount, g_clipBlocks);
    if (g_tooMuch) Log("copy: more than %d parts or %d tiles, refused", ITEMS, ALL_TILES);     // half a copy would lose the rest when it is cut
    if (!opened || !g_itemCount || g_tooMuch) {
        DropItems();
        Say(opened && g_tooMuch ? "Too much to copy" : "Nothing to copy", ""); g_say = false;
        Sound(editor, SOUND_REFUSED);
        return false;
    }
    g_active = PASTE; g_notches = 0;
    g_hover.x = g_area.x0 + g_clipW / 2; g_hover.z = g_area.z0 + g_clipD / 2; g_hoverKnown = true;      // first shown where it comes from
    g_lastAt = PasteCorner(g_hover, SizeX(map), SizeZ(map), g_oversize);
    return true;
}
static void SelectAll(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    g_marked = g_all = WholeTrack(MapOf(editor), &g_area); g_active = MARK;
    Sound(editor, g_marked ? SOUND_OFF : SOUND_REFUSED);
    if (g_marked) Log("copy: selected everything, %d,%d,%d to %d,%d,%d", g_area.x0, g_area.y0, g_area.z0, g_area.x1, g_area.y1, g_area.z1);
    else { Say("Nothing to select", "The track is empty"); g_say = false; }
}
static void CutArea(DWORD editor) {
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", editor, g_area.x0, g_area.y0, g_area.z0, g_area.x1, g_area.y1, g_area.z1);
    if (!CopyArea(editor)) return;                                      // nothing is deleted without a copy of it
    char line[64]; int n = DeleteArea(editor, g_area);
    sprintf(line, "Cut %d block%s", n, n == 1 ? "" : "s"); Say(line, "Click to paste it"); g_say = false;
    g_marked = g_all = false;                                           // nothing is left there, and a second Cut would replace the copy with bare ground
}
static void UseTool(DWORD editor, int tool) {
    TRACE("editor=0x%08lX, tool=%d", editor, tool);
    switch (tool) {
        case MARK: g_active = MARK; Sound(editor, SOUND_OFF); break;
        case WHOLE: SelectAll(editor); break;
        case CLEAR:                                                     // drops what is marked, or what is about to be pasted
            if (g_active == PASTE) { DropItems(); g_turn = g_lift = 0; }
            g_marked = g_all = false; g_active = MARK; Sound(editor, SOUND_OFF);
            break;
        case COPY: if (g_marked && CopyArea(editor)) Sound(editor, SOUND_ON); break;
        case CUT: if (g_marked) CutArea(editor); break;
        case PASTE:
            if (!g_itemCount) break;
            if (g_active == PASTE) g_pasteNow = true;                   // the same as a click on the track
            else { g_active = PASTE; Sound(editor, SOUND_OFF); }
            break;
        case TURN: if (g_itemCount) { g_turn = (g_turn + 1) & 3; g_active = PASTE; Sound(editor, SOUND_OFF); } break;
        case DEL: if (g_marked) { g_active = MARK; DeleteArea(editor, g_area); g_say = false; } break;
    }
}
static void Tools(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    for (int t = 0; t < TOOLS; t++) {
        if (!g_toolClicked[t]) continue;
        g_toolClicked[t] = false; g_redraw = g_say = true; g_copyPressed = g_dragging = false;
        UseTool(editor, t);
    }
}

// ---- Every frame
#ifdef DEVELOPER
static void LogTrack(DWORD map) {                                       // to see whether undo brings back exactly what was there
    TRACE("map=0x%08lX", map);
    static unsigned __int64 seen[MAP_MAX][MAP_MAX]; memset(seen, 0, sizeof seen);
    int kinds[8] = { 0 }, raised = 0, twice = 0; ReadGround(map, map);
    EachBlock(map, [&](DWORD b, DWORD) {
        kinds[min(Kind(b), 7ul)]++;
        if (!IsPiece(map, b)) return;
        unsigned __int64& column = seen[XOf(b)][ZOf(b)];
        raised += IsRaised(b); twice += (column & Storey(YOf(b))) != 0; column |= Storey(YOf(b));
    });
    Log("copy: track has %lu parts, kinds 0-7: %d %d %d %d %d %d %d %d; %d raised, %d twice in one place", BlockCount(map),
        kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5], kinds[6], kinds[7], raised, twice);
}
#endif
static void MarkStep(DWORD editor, int notches) {
    TRACE("editor=0x%08lX, scrollNotches=%d", editor, notches);
    DWORD map = MapOf(editor);
    if (!g_dragging) notches = 0;                                       // once the button is up, the box stays as it is
    if (g_copyPressed) { g_dragging = g_marked = true; g_dragFrom = g_copyAt; g_say = true; notches = 0; StartBox(g_copyAt); }
    if (g_dragging) {
        Area now = Between(g_dragFrom, g_hover);
        if (g_copyPressed || !SameColumns(now, g_area)) { g_area = now; g_redraw = g_say = true; }
    }
    if (notches && g_marked) g_redraw = g_say = true;
    if (g_redraw) {
        ClearCells();
        if (g_marked && !g_all) FitBox(map, &g_area, notches);
        if (g_all && !WholeTrack(map, &g_area)) g_marked = g_all = false;      // undo or Delete may have changed it
        if (g_marked)
            for (int x = g_area.x0; x <= g_area.x1; x++) for (int z = g_area.z0; z <= g_area.z1; z++)
                for (int y = g_area.y0; y <= min(g_area.y1, STOREYS - 1); y++) SetCell(x, y, z, WILL);
        ShowStates(editor);
    }
    if (g_dragging && !ButtonDown()) {
        g_dragging = false;
        Log("copy: marked %d,%d,%d to %d,%d,%d", g_area.x0, g_area.y0, g_area.z0, g_area.x1, g_area.y1, g_area.z1);
    }
    if (!g_say) return;
    if (!g_marked) { Say("Drag to select", "Scroll while dragging"); return; }
    char size[64], what[64]; int n = CountBlocks(map, g_area);
    sprintf(size, "%d x %d x %d", g_area.W(), g_area.D(), g_area.y1 - g_area.y0 + 1);
    sprintf(what, "%d block%s%s", n, n == 1 ? "" : "s", HasTerrain(map, g_area) ? " + terrain" : "");
    Say(size, what);
}
static void SayPaste(int skipped) {
    TRACE("skippedColumns=%d", skipped);
    char line[64], red[64];
    if (g_lift) sprintf(line, "Height %+d", g_lift); else strcpy(line, "Click to paste");
    if (g_skipBlocks) sprintf(red, "Red: %d will not fit", g_skipBlocks); else strcpy(red, "Red: terrain stays");
    Say(line, skipped ? red : g_lift ? "Click to paste" : "Scroll for the height");
}
static void PasteStep(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    DWORD map = MapOf(editor);
    if (!g_hoverKnown) {
        if (!g_pasteNow) { if (g_say) Say("Click to paste", ""); return; }
        g_hover = Coord{ At(editor, LAST_CURSOR), At(editor, LAST_CURSOR + 4), At(editor, LAST_CURSOR + 8) }; g_hoverKnown = true;
    }
    Tile at = PasteCorner(g_copyPressed ? g_copyAt : g_hover, SizeX(map), SizeZ(map), g_oversize);
    if (g_copyPressed || g_pasteNow) {
        g_pastedHere = Paste(editor, at); g_countAfter = BlockCount(map);
        g_lastAt = at; g_redraw = true; g_say = false;
    } else {
        if (at.x != g_lastAt.x || at.z != g_lastAt.z) { g_lastAt = at; g_redraw = g_say = true; }
        if (g_say || BlockCount(map) != g_countAfter) g_pastedHere = false;
    }
    if (!g_redraw) return;
    ReadTaken(map); int skipped = Plan(map, at, g_oversize);
    if (g_say) SayPaste(skipped);
    if (g_pastedHere) ClearCells();
    ShowStates(editor);
}
static void CopyStep(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    static DWORD lastCount; static bool lastOversize;
    DWORD map = MapOf(editor);
    if (At(editor, BULLDOZER)) { Log("copy: the bulldozer was switched on"); SetCopy(editor, false, true); return; }
    PutBlockAway(map);
    if (g_itemCount && g_copyFrom != Collection(map)) { DropItems(); g_active = MARK; g_redraw = g_say = true; }     // a track of another environment
    Tools(editor);
    if (BlockCount(map) != lastCount) {                                 // undo, for example
        lastCount = BlockCount(map); g_redraw = true;
#ifdef DEVELOPER
        LogTrack(map);
#endif
    }
    if (g_oversize != lastOversize) { lastOversize = g_oversize; g_redraw = true; }
    if (g_active == PASTE && g_itemCount) {
        int lift = max(g_liftMin, min(g_lift + g_notches, g_liftMax)), turn = (g_turn + g_turns) & 3;
        if (lift != g_lift || turn != g_turn) { g_lift = lift; g_turn = turn; g_redraw = g_say = true; }
    }
    if (g_active == MARK) MarkStep(editor, g_notches); else PasteStep(editor);
    g_redraw = g_say = false;
    ForgetClicks();
}
static void UpdateCopy(DWORD editor) {                                  // from the timer, between frames
    TRACE("editor=0x%08lX", editor);
    if (g_copyClicked) { g_copyClicked = false; SetCopy(editor, !g_copy && !g_copyOff); }
    SAFE_TRY {
        if (g_copy) CopyStep(editor); else memset(g_toolClicked, 0, sizeof g_toolClicked);
        g_copyStep = "showing the panel";
        bool usable[TOOLS] = { true, true };
        usable[CLEAR] = g_marked || g_active == PASTE;
        usable[COPY] = usable[CUT] = usable[DEL] = g_marked;
        usable[PASTE] = usable[TURN] = g_itemCount > 0;
        ShowCopyPanel(g_copy, usable, g_active);
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        Log("copy: FAILED while %s, copy mode is off until the game restarts", g_copyStep);
        g_copyOff = true; g_itemCount = 0; g_snapshot = 0;              // the state of the snapshot is unknown, so it is not freed
        SetCopy(editor, false);
        SAFE_TRY { ShowCopyPanel(false, g_toolClicked, -1); } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
    }
}
