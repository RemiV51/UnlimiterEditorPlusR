// Copy mode, part 2: changing the track. A paste loads the snapshot again and lets TMUnlimiter rebuild the wanted blocks at a new place,
// with the function its undo uses. Everything one action does is one undo step.
#pragma once
#include "copy_clip.h"

// TMUnlimiter's own function, looked up in host.h. It takes the block's place and direction from the saved block, and moves its extra
// data out of it, so a loaded snapshot is good for one paste.
static void Rebuild(DWORD editor, DWORD saved) { TRACE("editor=0x%08lX, savedBlock=0x%08lX", editor, saved); ((void(__cdecl*)(DWORD, DWORD))g_rebuild)(editor, saved); }
static void RemoveSaved(DWORD editor, DWORD block) {                    // like undo
    TRACE("editor=0x%08lX, block=0x%08lX", editor, block);
    ((int(__thiscall*)(DWORD, DWORD, DWORD, DWORD))At(At(editor, 0), SLOT_REMOVE))(editor, block, 0, 0);
}
static bool MayPlace(DWORD editor, DWORD info, Coord c, DWORD dir) {
    TRACE("editor=0x%08lX, blockInfo=0x%08lX, position=(%lu,%lu,%lu), direction=%lu", editor, info, c.x, c.y, c.z, dir);
    Text err = NoText();
    int ok = ((int(__thiscall*)(DWORD, DWORD, Coord, DWORD, Text*))At(At(editor, 0), 0xE8))(editor, info, c, dir, &err);
    FreeText_F()(&err);
    return ok != 0;
}
static void SetColumn(DWORD map, Coord c, DWORD info) {                 // undo writes these two itself as well (4A2996)
    TRACE("map=0x%08lX, position=(%lu,%lu,%lu), blockInfo=0x%08lX", map, c.x, c.y, c.z, info);
    DWORD zone = ZoneOfBlock_F()(Collection(map), info), i = c.x * SizeZ(map) + c.z;
    if (!zone || c.x >= SizeX(map) || c.z >= SizeZ(map)) return;
    At(At(map, 0x40), i * 4) = *TopTerrain_F()(map, At(zone, 0x14)); *(BYTE*)(At(map, 0x48) + i) = (BYTE)c.y;
}
static void Finish(DWORD editor) {                                      // the end of a normal placing: show, undo step, "changed"
    TRACE("editor=0x%08lX", editor);
    g_copyStep = "finishing";
    Call(OwnerOf(editor), 0x98); UndoStep_F()(OwnerOf(editor)); Call(editor, 0xB4);
}

// ---- What a paste would do: states of the columns of the track, and of the single cells to show them
enum { NOTHING, WILL, SKIPPED };
static BYTE g_state[MAP_MAX][MAP_MAX], g_cells[MAP_MAX][MAP_MAX][STOREYS];
static Tile g_cellsMin, g_cellsMax;                                     // the part of g_cells in use
static void ClearCells() { TRACE(""); memset(g_cells, 0, sizeof g_cells); g_cellsMin = Tile{ 999, 999, 999 }; g_cellsMax = Tile{ -1, -1, -1 }; }
static void SetCell(int x, int y, int z, BYTE state) {
    TRACE("x=%d, y=%d, z=%d, state=%u", x, y, z, (unsigned)state);
    if (!OnGrid(x, z)) return;
    y = max(0, min(y, STOREYS - 1)); if (g_cells[x][z][y] != SKIPPED) g_cells[x][z][y] = state;
    g_cellsMin = Tile{ min(g_cellsMin.x, x), min(g_cellsMin.z, z), min(g_cellsMin.y, y) };
    g_cellsMax = Tile{ max(g_cellsMax.x, x), max(g_cellsMax.z, z), max(g_cellsMax.y, y) };
}

static unsigned __int64 g_taken[MAP_MAX][MAP_MAX];                      // one bit for each storey with a block in it
static void ReadTaken(DWORD map) {
    TRACE("map=0x%08lX", map);
    static Tile t[BLOCK_TILES];
    memset(g_taken, 0, sizeof g_taken); ReadGround(map, map);
    EachBlock(map, [&](DWORD b, DWORD) {
        if (IsTerrain(b)) return;
        for (int n = TilesOf(b, t, BLOCK_TILES); n--; ) if (OnGrid(t[n].x, t[n].z)) g_taken[t[n].x][t[n].z] |= Storey(t[n].y);
    });
}

// A block on the ground has another version than one in the air. The game decides which one belongs somewhere, as for a normal block.
enum { AIR, GROUND, AS_IT_WAS, NO_VERSION };                            // NO_VERSION: in the air, but it only has one for the ground
static BYTE VersionAt(DWORD map, const Item& it, Coord c, DWORD dir) {
    TRACE("map=0x%08lX, item=%p, position=(%lu,%lu,%lu), direction=%lu", map, &it, c.x, c.y, c.z, dir);
    DWORD real = Unwrap(it.info);
    if (!IsPlain(real)) return AS_IT_WAS;
    if (OnGround_F()(map, real, c, dir)) return GROUND;
    return (BYTE)(At(real, 0xF4) ? AIR : NO_VERSION);
}

static BYTE g_itemVersion[ITEMS];
static bool g_itemOk[ITEMS], g_itemAdds[ITEMS];                         // g_itemAdds: terrain that goes above the ground
static int g_skipBlocks, g_halfBlocks;                                  // blocks that do not fit, and those only partly on copied terrain
static bool g_other[MAP_MAX][MAP_MAX], g_carried[MAP_MAX][MAP_MAX];     // columns that do not get all of their terrain, and those that get some

static void PlanTerrain(DWORD map, Tile at, int i) {                    // never through a block, never outside
    TRACE("map=0x%08lX, pasteOrigin=(%d,%d,%d), itemIndex=%d", map, at.x, at.z, at.y, i);
    const Item& it = g_items[i]; Tile t = TurnedCorner(it, g_turn);
    const int x = at.x + t.x, z = at.z + t.z, y = it.y + g_lift;
    g_itemOk[i] = g_itemAdds[i] = false;
    if (!OnGrid(x, z) || x >= (int)SizeX(map) || z >= (int)SizeZ(map)) return;
    int ground = SurfaceAt(map, x, z) - 1; bool ok;
    if (y < 0 || y >= (int)SizeY(map) || (g_lift && y < ground)) { g_other[x][z] = true; return; }      // below the ground, where nobody sees it
    if (y > ground && (g_lift || !it.base)) {                           // in the air: one more piece, the ground stays
        g_itemAdds[i] = true;
        ok = !((g_taken[x][z] | g_land[x][z]) & Storey(y)) && !(g_taken[x][z] & Storey(y + 1));
    } else {
        DWORD old = GroundAt(map, x, z);
        bool same = old && InfoOf(old) == it.info && (int)YOf(old) == y && (int)DirOf(old) == ((it.dir + g_turn) & 3) && !((FlagsOf(old) ^ it.flags) & SHAPE);
        ok = same || !(g_taken[x][z] & UpTo(max(y, ground) + 1));       // what floats higher up does not matter
    }
    const BYTE state = (BYTE)(ok ? WILL : SKIPPED);                     // the pieces of a column can come in any order
    g_itemOk[i] = ok; g_other[x][z] |= !ok; g_carried[x][z] |= ok;
    if (g_state[x][z] != SKIPPED) g_state[x][z] = state;
    SetCell(x, y + 1, z, state);
}
static void PlanBlock(DWORD map, Tile at, int i, bool oversize) {
    TRACE("map=0x%08lX, pasteOrigin=(%d,%d,%d), itemIndex=%d, oversize=%d", map, at.x, at.z, at.y, i, oversize);
    const Item& it = g_items[i]; Tile corner = TurnedCorner(it, g_turn);
    const int sizeX = SizeX(map), sizeY = SizeY(map), sizeZ = SizeZ(map);
    bool beyond = false, whole = it.tiles > 0, part = false;            // beyond: outside the normal area, where nothing counts as ground
    auto TileAt = [&](int k) { Tile t = Turned(g_tiles[it.first + k], g_turn); return Tile{ at.x + t.x, at.z + t.z, t.y + g_lift }; };
    for (int k = 0; k < it.tiles; k++) {
        Tile t = TileAt(k); bool has = OnGrid(t.x, t.z) && g_carried[t.x][t.z];
        beyond = beyond || t.x >= sizeX || t.z >= sizeZ;
        whole = whole && has; part = part || has;
    }
    // A block that only partly stands on copied terrain keeps its ground version too: as an air version it was not to be seen there
    bool half = part && !whole && (it.flags & GROUND_VERSION);
    g_halfBlocks += g_lift && !beyond && half;
    Coord c = { (DWORD)(at.x + corner.x), (DWORD)(it.y + g_lift), (DWORD)(at.z + corner.z) };
    g_itemVersion[i] = beyond || (g_lift && !whole && !half) ? VersionAt(map, it, c, (it.dir + g_turn) & 3) : AS_IT_WAS;
    bool ok = !g_turn || !it.extra;                                     // its own offset and rotation would have to be turned too
    for (int k = 0; ok && k < it.tiles; k++) {
        Tile t = TileAt(k); bool in = t.x < sizeX && t.z < sizeZ && t.y < sizeY;
        ok = OnGrid(t.x, t.z) && t.y >= 0 && t.y < STOREYS && !(g_taken[t.x][t.z] & Storey(t.y)) && (in || (oversize && it.outside));
        ok = ok && !(g_other[t.x][t.z] && (it.flags & GROUND_VERSION) && g_itemVersion[i] == AS_IT_WAS);       // no ground version on other ground
    }
    g_itemOk[i] = ok; g_skipBlocks += !ok;
    for (int k = 0; k < it.tiles; k++) {
        Tile t = TileAt(k); const BYTE state = (BYTE)(ok ? WILL : SKIPPED);
        SetCell(t.x, t.y, t.z, state);
        if (OnGrid(t.x, t.z) && g_state[t.x][t.z] != SKIPPED) g_state[t.x][t.z] = state;
    }
}
static int Plan(DWORD map, Tile at, bool oversize) {                    // returns the number of skipped columns. After ReadTaken.
    TRACE("map=0x%08lX, pasteOrigin=(%d,%d,%d), oversize=%d", map, at.x, at.z, at.y, oversize);
    memset(g_state, 0, sizeof g_state); memset(g_other, 0, sizeof g_other); memset(g_carried, 0, sizeof g_carried);
    ClearCells(); g_skipBlocks = g_halfBlocks = 0;
    for (int i = 0; i < g_itemCount; i++) if (g_items[i].terrain) PlanTerrain(map, at, i);
    for (int i = 0; i < g_itemCount; i++) if (!g_items[i].terrain) PlanBlock(map, at, i, oversize);
    int skipped = 0;
    for (auto& column : g_state) for (BYTE state : column) skipped += state == SKIPPED;
    return skipped;
}
// The copy stays inside as a whole, except with oversize on. What was outside before does not count: it would push the rest away from its place.
static Tile PasteCorner(Coord middle, int sizeX, int sizeZ, bool oversize) {
    TRACE("middle=(%lu,%lu,%lu), mapSize=%lux%lu, oversize=%d", middle.x, middle.y, middle.z, sizeX, sizeZ, oversize);
    int w = g_turn & 1 ? g_clipD : g_clipW, d = g_turn & 1 ? g_clipW : g_clipD, mx = oversize ? MAP_MAX : sizeX, mz = oversize ? MAP_MAX : sizeZ;
    Tile a = { 0, 0 }, b = { w - 1, d - 1 };
    if (!oversize && g_insideW > 0 && g_insideD > 0) { a = Turned(a, g_turn); b = Turned(Tile{ g_insideW - 1, g_insideD - 1 }, g_turn); }
    int lowX = min(a.x, b.x), lowZ = min(a.z, b.z), highX = max(a.x, b.x), highZ = max(a.z, b.z);
    return Tile{ max(-lowX, min((int)middle.x - w / 2, mx - 1 - highX)), max(-lowZ, min((int)middle.z - d / 2, mz - 1 - highZ)) };
}

// ---- Paste
struct Pasted { int terrain, raised, wrong, blocks, refused; };          // wrong: the game shows another piece than was placed
static void PlaceBlock(DWORD editor, int i, DWORD b, Pasted* did) {
    TRACE("editor=0x%08lX, itemIndex=%d, block=0x%08lX, result=%p", editor, i, b, did);
    g_copyStep = "placing a block";
    if (g_itemVersion[i] != AS_IT_WAS) {                                // ANY_VARIANT lets the game choose, the air version may have fewer.
        DWORD flag = g_itemVersion[i] == GROUND ? GROUND_VERSION : 0;   // Without an air version the game shows the one for the ground, so the variant stays.
        if ((FlagsOf(b) & GROUND_VERSION) != flag) FlagsOf(b) = (FlagsOf(b) & ~GROUND_VERSION) | flag | (g_itemVersion[i] == NO_VERSION ? 0 : ANY_VARIANT);
    }
    DWORD real = Unwrap(g_items[i].info);
    if (IsPlain(real) && !(FlagsOf(b) & GROUND_VERSION)) {              // so that it stands where the preview shows it
        Tile s = AirShift(real, DirOf(b)); int x = XOf(b) - s.x, z = ZOf(b) - s.z;
        if ((s.x || s.z) && x >= 0 && z >= 0) { XOf(b) = x; ZOf(b) = z; }
    }
    if (!MayPlace(editor, InfoOf(b), Coord{ XOf(b), YOf(b), ZOf(b) }, DirOf(b))) { did->refused++; return; }
    Rebuild(editor, b); did->blocks++;
}
static void PlacePiece(DWORD editor, int i, DWORD b, Pasted* did) {
    TRACE("editor=0x%08lX, itemIndex=%d, block=0x%08lX, result=%p", editor, i, b, did);
    g_copyStep = "replacing terrain";
    DWORD map = MapOf(editor), info = InfoOf(b); Coord c = { XOf(b), YOf(b), ZOf(b) }, column = { c.x, 0, c.z };
    if (g_itemAdds[i]) did->raised++;
    else if (DWORD old = GroundAt(map, c.x, c.z)) {
        if (SameBlock(old, b)) return;
        RemoveSaved(editor, old);
    }
    Rebuild(editor, b); SetColumn(map, c, info); did->terrain++;
    DWORD now = BlockAt_F()(map, column); did->wrong += !now || !SameBlock(now, b);
}
static bool Paste(DWORD editor, Tile at) {                              // false: nothing was placed
    TRACE("editor=0x%08lX, pasteOrigin=(%d,%d,%d)", editor, at.x, at.z, at.y);
    DWORD map = MapOf(editor), track = 0, began = GetTickCount(); Pasted did = {};
    ReadTaken(map); int skipped = Plan(map, at, g_oversize);
    g_copyStep = "loading the copy";
    DWORD opened = OpenSnapshot(map, &track);
    if (!opened) { Say("Paste failed", ""); Sound(editor, SOUND_REFUSED); return false; }
    // The ground, raised terrain (while it is there, the game only knows that piece), blocks, then the ones undo also does last
    for (int pass = 0; pass < 4; pass++)
        for (int i = 0; i < g_itemCount; i++) {
            const Item& it = g_items[i];
            if (!g_itemOk[i] || (it.terrain ? g_itemAdds[i] : it.last ? 3 : 2) != pass) continue;
            DWORD b = BlockNo(track, it.index); Tile t = TurnedCorner(it, g_turn);
            XOf(b) = at.x + t.x; YOf(b) = it.y + g_lift; ZOf(b) = at.z + t.z; DirOf(b) = (DirOf(b) + g_turn) & 3;
            if (it.terrain) PlacePiece(editor, i, b, &did); else PlaceBlock(editor, i, b, &did);
        }
    Release_F()(opened);
    Log("copy: pasted at %d,%d turned %d raised %d: %d terrain tiles (%d raised, %d not as expected), %d blocks (%d partly on copied terrain), "
        "%d refused by the game, %d tiles skipped, %lu ms", at.x, at.z, g_turn, g_lift, did.terrain, did.raised, did.wrong, did.blocks, g_halfBlocks,
        did.refused, skipped, GetTickCount() - began);
    bool any = did.terrain || did.blocks;
    if (any) Finish(editor);
    Sound(editor, any ? SOUND_ON : SOUND_REFUSED);
    char line[64], more[64] = "";
    sprintf(line, "Pasted %d block%s", did.blocks, did.blocks == 1 ? "" : "s");
    if (did.blocks < g_clipBlocks) sprintf(more, "%d did not fit", g_clipBlocks - did.blocks);
    Say(line, more);
    return any;
}

// ---- What is in a box, and deleting it
static int CountBlocks(DWORD map, const Area& a) {
    TRACE("map=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", map, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    static Tile t[BLOCK_TILES]; int n = 0;
    EachBlock(map, [&](DWORD b, DWORD) { if (!IsTerrain(b)) n += Touches(a, t, TilesOf(b, t, BLOCK_TILES)); });
    return n;
}
static bool HasTerrain(DWORD map, const Area& a) {
    TRACE("map=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", map, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    ReadGround(map, map);
    const int endX = min(a.x1 + 1, min((int)SizeX(map), MAP_MAX)), endZ = min(a.z1 + 1, min((int)SizeZ(map), MAP_MAX));
    for (int x = a.x0; x < endX; x++) for (int z = a.z0; z < endZ; z++) {
        if (SurfaceAt(map, x, z) >= a.y0) return true;
        for (int y = max(a.y0 - 1, 0); y <= a.y1; y++) if (g_land[x][z] & Storey(y)) return true;
    }
    return false;
}
struct SavedBlock {                                                     // a block made from a placed one. No extra data and no skin.
    DWORD data[0x64 / 4];
    explicit SavedBlock(DWORD block) { TRACE("this=%p, block=0x%08lX", this, block); memcpy(data, (void*)block, sizeof data); data[0x0C / 4] = data[0x20 / 4] = 0; }
    operator DWORD() { TRACE("this=%p", this); return (DWORD)data; }
};
static DWORD g_doomed[ITEMS];                                           // blocks to be removed. The list of the track changes while that is done.
static void Doom(DWORD block, int* n) { TRACE("block=0x%08lX, count=%p", block, n); if (*n < ITEMS) g_doomed[(*n)++] = block; }

static int DeleteBlocks(DWORD editor, const Area& a) {
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", editor, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    static Tile t[BLOCK_TILES]; int n = 0;
    g_copyStep = "deleting blocks";
    EachBlock(MapOf(editor), [&](DWORD b, DWORD) { if (!IsTerrain(b) && Touches(a, t, TilesOf(b, t, BLOCK_TILES))) Doom(b, &n); });
    for (int i = 0; i < n; i++) RemoveSaved(editor, g_doomed[i]);
    return n;
}
// Pieces of terrain above the ground, unless a block stands on them. What is left in the column is placed again, so that the game knows it.
static int DeleteRaised(DWORD editor, const Area& a) {                  // after ReadTaken
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", editor, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    DWORD map = MapOf(editor); int n = 0;
    g_copyStep = "deleting raised terrain";
    EachBlock(map, [&](DWORD b, DWORD) {
        if (!IsPiece(map, b) || !IsRaised(b) || !PieceInBox(a, XOf(b), YOf(b), ZOf(b), false)) return;
        if (!(g_taken[XOf(b)][ZOf(b)] & Storey(YOf(b) + 1))) Doom(b, &n);
    });
    for (int i = 0; i < n; i++) {
        DWORD x = XOf(g_doomed[i]), z = ZOf(g_doomed[i]), left = 0; bool more = false;
        RemoveSaved(editor, g_doomed[i]);
        for (int k = i + 1; k < n; k++) more = more || (XOf(g_doomed[k]) == x && ZOf(g_doomed[k]) == z);
        if (more) continue;                                             // the last one of the column does the rest
        EachBlock(map, [&](DWORD b, DWORD) { if (IsPiece(map, b) && XOf(b) == x && ZOf(b) == z) left = b; });
        if (!left) continue;
        SavedBlock again(left); DWORD info = InfoOf(again); Coord c = { x, YOf(again), z };
        RemoveSaved(editor, left); Rebuild(editor, again); SetColumn(map, c, info);
    }
    return n;
}
static int LevelGround(DWORD editor, const Area& a, int* kept) {        // after ReadTaken
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d), keptCount=%p", editor, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1, kept);
    DWORD map = MapOf(editor), info = PlainGround(map); int n = 0; const int ground = GroundLevel(map);
    const int endX = min(a.x1 + 1, min((int)SizeX(map), MAP_MAX)), endZ = min(a.z1 + 1, min((int)SizeZ(map), MAP_MAX));
    g_copyStep = "levelling the ground";
    for (int x = a.x0; info && x < endX; x++) for (int z = a.z0; z < endZ; z++) {
        int surface = SurfaceAt(map, x, z); DWORD old = GroundAt(map, x, z);
        if (surface < a.y0 || !old || (InfoOf(old) == info && (int)YOf(old) == ground)) continue;
        if (g_taken[x][z] & UpTo(max(surface, ground + 1))) { ++*kept; continue; }
        SavedBlock plain(old);
        InfoOf(plain) = info; YOf(plain) = ground; DirOf(plain) = 0; FlagsOf(plain) = GROUND_VERSION;
        RemoveSaved(editor, old); Rebuild(editor, plain); SetColumn(map, Coord{ (DWORD)x, (DWORD)ground, (DWORD)z }, info); n++;
    }
    return n;
}
static int DeleteArea(DWORD editor, const Area& a) {                    // leaves plain ground. Returns the number of blocks.
    TRACE("editor=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", editor, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    DWORD map = MapOf(editor), began = GetTickCount(); int kept = 0, blocks = DeleteBlocks(editor, a);
    ReadTaken(map);                                                     // blocks above the box keep their ground
    int terrain = DeleteRaised(editor, a);
    if (terrain) ReadTaken(map);
    terrain += LevelGround(editor, a, &kept);
    Log("copy: deleted %d blocks, levelled %d tiles, %d left under other blocks, %lu ms", blocks, terrain, kept, GetTickCount() - began);
    if (blocks || terrain) Finish(editor);
    Sound(editor, blocks || terrain ? SOUND_OFF : SOUND_REFUSED);
    char line[64]; sprintf(line, "Deleted %d block%s", blocks, blocks == 1 ? "" : "s");
    Say(line, "Undo brings it back");
    return blocks;
}
