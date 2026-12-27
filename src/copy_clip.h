// Copy mode, part 1: what is copied. A copy is a snapshot of the whole track, made the way the game makes its undo copies, and a list of
// the parts of it that lie in the selected box. See "Copy and paste" in docs/research.md.
#pragma once
#include "copy_panel.h"

GAME(SaverInit,   0x5DC7D0, DWORD, DWORD saver)                          // the object that is written to a track file
GAME(SaverTrack,  0x5DB970, void, DWORD saver, DWORD map, DWORD owner)
GAME(MemoryInit,  0x909020, DWORD, DWORD memory)                         // a file in memory
GAME(ForgetFile,  0x41DEC0, void, DWORD loader, DWORD memory)
GAME(ForgetSaver, 0x41BE20, void, DWORD loader, DWORD saver)
GAME(Prepare,     0x5A7450, void, DWORD map, DWORD coll, DWORD deco)     // finds the block types of a loaded track
GAME(UndoStep,    0x4BC7A0, void, DWORD owner)
GAME(SetHeld,     0x5AB0E0, void, DWORD map, DWORD block)                // the block in hand, or none
GAME(BulldozerOff, 0x4A4450, void, DWORD editor, DWORD event)            // what its button calls, with event 0
GAME(OnGround,    0x5AD0A0, int, DWORD map, DWORD block, Coord at, DWORD dir)       // 1: the ground version belongs there, 0: the one for the air
GAME(UnitOffset,  0x661B30, Coord*, DWORD block, Coord* out, DWORD index, DWORD dir, DWORD ground)     // a tile of a block that is not placed
GAME(UnitPlace,   0x700CD0, Coord*, DWORD unit, Coord* out)              // a tile of a placed block
GAME(MarkInit,    0x65AD90, DWORD, DWORD mark)                           // a set of highlighted tiles
GAME(MarkSetup,   0x65AF30, void, DWORD mark)
GAME(MarkBuild,   0x65B160, void, DWORD mark, DWORD* cells, const DWORD* size)
GAME(NodeInit3D,  0x7B3E40, DWORD, DWORD node)                           // what shows it in the scene
GAME(Visual,      0x7B2DF0, DWORD, DWORD node)
GAME(NodeOptionA, 0x53D250, void, DWORD node, DWORD)
GAME(NodeOptionB, 0x53B660, void, DWORD node, DWORD)
GAME(VisualMode,  0x848630, void, DWORD visual, DWORD)
GAME(VisualPlace, 0x848BA0, void, DWORD visual, const float* place)
GAME(NodeRemove,  0x7B5720, void, DWORD node)
static const DWORD SAVE_AT = 0x4846F0, LOAD_AT = 0x41B6C0;               // cdecl (memory, saver, 8) and (memory, &result)
static const DWORD LOADERS = 0xD73300;                                  // +20: list of file types, number 11 is tracks
static const Handler COPY_HANDLERS[] = {
    { 0x5DB970, 0xAA16E8 }, { 0x909020, 0xAE1BB8 }, { 0x5A7450, 0xA9CF3F }, { 0x4BC7A0, 0xA8C55E }, { SAVE_AT, 0xA890DB },
    { LOAD_AT, 0xA810FB }, { 0x65AF30, 0xAADE92 }, { 0x7B3E40, 0xACBB1A },
};
static const Code COPY_CODE[] = {
    { 0x4A4450, { 0x56, 0x8B, 0xF1, 0x8B, 0x8E, 0xB8, 0x00, 0x00 } },
    { 0x5DC7D0, { 0x56, 0x57, 0x8B, 0xF1, 0xE8, 0x47, 0x76, 0x34 } },
    { 0x41DEC0, { 0x51, 0x8B, 0x41, 0x4C, 0x53, 0x55, 0x8D, 0x58 } },
    { 0x41BE20, { 0x8B, 0x54, 0x24, 0x04, 0x85, 0xD2, 0x74, 0x0E } },
    { 0x661B30, { 0x8B, 0x44, 0x24, 0x08, 0x83, 0xEC, 0x0C, 0x53 } },
    { 0x5AD0A0, { 0x83, 0xEC, 0x20, 0x53, 0x8B, 0x5C, 0x24, 0x28 } },
    { 0x5AB0E0, { 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x8B, 0xF1 } },
    { 0x700CD0, { 0x53, 0x8B, 0x5C, 0x24, 0x08, 0x56, 0x8B, 0xF1 } },
    { 0x65AD90, { 0x56, 0x8B, 0xF1, 0xE8, 0x88, 0x90, 0x2C, 0x00 } },
    { 0x65B160, { 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00, 0x53, 0x55 } },
    { 0x7B2DF0, { 0x8B, 0x41, 0x28, 0x8B, 0x48, 0x14, 0x8B, 0x41 } },
    { 0x53D250, { 0x0F, 0xB7, 0x41, 0x20, 0x53, 0x55, 0x8B, 0x6C } },
    { 0x53B660, { 0x8B, 0x51, 0x18, 0x33, 0xC0, 0x39, 0x44, 0x24 } },
    { 0x848630, { 0x8B, 0x91, 0x9C, 0x00, 0x00, 0x00, 0x33, 0xC0 } },
    { 0x848BA0, { 0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0xC1, 0x57 } },
};
static bool CopyGameMatches() { TRACE(""); return SameHandlers("copy", COPY_HANDLERS) & SameCode("copy", COPY_CODE); }

static bool g_copyOff;                                                  // copy mode does not work here
static const char* g_copyStep = "";                                     // what is being done, for the log if it fails

// ---- The snapshot
static DWORD g_snapshot;                                                // the file in memory, or 0
static void Destroy(DWORD object, DWORD slot) { TRACE("object=0x%08lX, vtableOffset=0x%lX", object, slot); if (object) ((void(__thiscall*)(DWORD, int))At(At(object, 0), slot))(object, 1); }
static void DropSnapshot() { TRACE(""); Destroy(g_snapshot, 0); g_snapshot = 0; }
static DWORD TrackLoader() { TRACE(""); return At(At(At(LOADERS + g_shift, 0) + 0x24, 0), 11 * 4); }

static bool TakeSnapshot(DWORD editor) {                                // the same steps as 4BC7A0, but not in the undo list
    TRACE("editor=0x%08lX", editor);
    DWORD saver = SaverInit_F()(NewObject(0x4C));
    SaverTrack_F()(saver, MapOf(editor), OwnerOf(editor));
    DropSnapshot();
    DWORD memory = MemoryInit_F()(NewObject(0x20));
    int saved = ((int(__cdecl*)(DWORD, DWORD, DWORD))(SAVE_AT + g_shift))(memory, saver, 8);
    ForgetFile_F()(TrackLoader(), memory);
    if (saved) ForgetSaver_F()(TrackLoader(), saver);
    Destroy(saver, 4);
    if (saved) g_snapshot = memory; else Destroy(memory, 0);
    return saved != 0;
}
static DWORD OpenSnapshot(DWORD map, DWORD* track) {                    // to be released
    TRACE("map=0x%08lX, trackOut=%p", map, track);
    DWORD result = 0;
    int loaded = ((int(__cdecl*)(DWORD, DWORD*))(LOAD_AT + g_shift))(g_snapshot, &result);
    if (!loaded || !result) { Log("copy: the copy could not be loaded"); return 0; }
    AddRef_F()(result);
    *track = At(result, 0x24);
    Prepare_F()(*track, Collection(map), At(map, 0x114));
    return result;
}

// ---- Places and blocks
static const int MAP_MAX = 256;                                         // TMUnlimiter's limit for the cursor
static const int STOREYS = 64;                                          // copy mode works with the lowest 64
struct Tile { int x, z, y; };
struct Area {                                                           // a box. Ground is solid: it belongs to the box from the storey above it downwards.
    int x0, z0, x1, z1, y0, y1;
    int W() const { TRACE("this=%p, bounds=(%d,%d)-(%d,%d)", this, x0, z0, x1, z1); return x1 - x0 + 1; }
    int D() const { TRACE("this=%p, bounds=(%d,%d)-(%d,%d)", this, x0, z0, x1, z1); return z1 - z0 + 1; }
    bool Has(int x, int z) const { TRACE("this=%p, x=%d, z=%d, bounds=(%d,%d)-(%d,%d)", this, x, z, x0, z0, x1, z1); return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
};
static bool OnGrid(int x, int z) { TRACE("x=%d, z=%d", x, z); return x >= 0 && z >= 0 && x < MAP_MAX && z < MAP_MAX; }
static unsigned __int64 Storey(int y) { TRACE("y=%d", y); return 1ull << max(0, min(y, STOREYS - 1)); }
static unsigned __int64 UpTo(int y) { TRACE("y=%d", y); return Storey(y) | (Storey(y) - 1); }

static DWORD Kind(DWORD block) { TRACE("block=0x%08lX", block); DWORD info = InfoOf(block); return info ? At(info, 0x7C) : 0; }      // 0 and 1 are terrain
static bool IsTerrain(DWORD block) { TRACE("block=0x%08lX", block); return Kind(block) < 2; }
static bool SameBlock(DWORD a, DWORD b) {
    TRACE("left=0x%08lX, right=0x%08lX", a, b);
    return InfoOf(a) == InfoOf(b) && YOf(a) == YOf(b) && DirOf(a) == DirOf(b) && !((FlagsOf(a) ^ FlagsOf(b)) & SHAPE);
}
// The game turns a model around the size of its version: +58 for the ground, +64 for the air (60B320). In the air, a block without
// an air version shows the ground model, but is turned around the size for the air. So it stands this far from where it should.
static Tile AirShift(DWORD real, int dir) {
    TRACE("blockInfo=0x%08lX, direction=%d", real, dir);
    Tile s = { 0, 0 };
    if (At(real, 0xF4)) return s;
    int x = At(real, 0x64) - At(real, 0x58), z = At(real, 0x6C) - At(real, 0x60);
    if (dir == 1) s.x = z;
    else if (dir == 2) { s.x = x; s.z = z; }
    else if (dir == 3) s.z = x;
    return s;
}
// The cells of the grid a placed block fills
static const int BLOCK_TILES = 512;
static int TilesOf(DWORD block, Tile* out, int room) {
    TRACE("block=0x%08lX, output=%p, capacity=%d", block, out, room);
    int n = 0;
    for (DWORD i = 0; i < At(block, 0x28); i++) {
        Coord c = { 0 }; UnitPlace_F()(At(At(block, 0x2C), i * 4), &c);
        bool have = false;
        for (int k = 0; k < n; k++) have = have || (out[k].x == (int)c.x && out[k].z == (int)c.z && out[k].y == (int)c.y);
        if (have) continue;
        if (n == room) return n;
        out[n++] = Tile{ (int)c.x, (int)c.z, (int)c.y };
    }
    DWORD real = n || IsTerrain(block) ? 0 : Unwrap(InfoOf(block));     // in the air, a block without an air version has no tiles
    if (IsPlain(real)) {
        int dir = DirOf(block) & 3; Tile s = { 0, 0 };
        if (!(FlagsOf(block) & GROUND_VERSION)) s = AirShift(real, dir);
        for (DWORD i = 0; i < At(real, 0xEC) && n < room; i++) {
            Coord c = { 0 }; UnitOffset_F()(real, &c, i, dir, 1);
            out[n++] = Tile{ (int)(XOf(block) + c.x) + s.x, (int)(ZOf(block) + c.z) + s.z, (int)(YOf(block) + c.y) };
        }
    }
    if (!n) out[n++] = Tile{ (int)XOf(block), (int)ZOf(block), (int)YOf(block) };
    return n;
}
// A block belongs to the box if any part of it is inside, so nothing is cut off at the edge
static bool Touches(const Area& a, const Tile* t, int n) {
    TRACE("area=%p, tiles=%p, tileCount=%d", &a, t, n);
    for (int i = 0; i < n; i++) if (a.Has(t[i].x, t[i].z) && t[i].y >= a.y0 && t[i].y <= a.y1) return true;
    return false;
}

// ---- The ground. A column can have more than one piece of terrain: TMUnlimiter adds raised ones and keeps the ground. The game's own
// height and BlockAt only know the piece that came last, so the ground is the lowest one in the list of blocks.
static DWORD g_groundBlock[MAP_MAX][MAP_MAX];
static unsigned __int64 g_land[MAP_MAX][MAP_MAX];                       // the heights of all pieces, one bit for each storey
static bool IsPiece(DWORD map, DWORD block) {                           // terrain in a place where it can be
    TRACE("map=0x%08lX, block=0x%08lX", map, block);
    return IsTerrain(block) && XOf(block) < MAP_MAX && ZOf(block) < MAP_MAX && YOf(block) < SizeY(map);
}
static void ReadGround(DWORD map, DWORD track) {
    TRACE("map=0x%08lX, track=0x%08lX", map, track);
    memset(g_groundBlock, 0, sizeof g_groundBlock); memset(g_land, 0, sizeof g_land);
    EachBlock(track, [&](DWORD b, DWORD) {
        if (!IsPiece(map, b)) return;
        DWORD x = XOf(b), z = ZOf(b); DWORD& low = g_groundBlock[x][z];
        g_land[x][z] |= Storey(YOf(b));
        if (!low || YOf(b) <= YOf(low)) low = b;
    });
}
static bool IsRaised(DWORD block) { TRACE("block=0x%08lX", block); return g_groundBlock[XOf(block)][ZOf(block)] != block; }      // a piece above the ground. After ReadGround.
static int GroundLevel(DWORD map) {                                     // of an empty track
    TRACE("map=0x%08lX", map);
    DWORD deco = At(map, 0x114) ? At(At(map, 0x114), 0x58) : 0;
    return deco ? At(deco, 0x38) & 0xFF : 0;
}
static DWORD PlainGround(DWORD map) { TRACE("map=0x%08lX", map); DWORD base = At(Collection(map), 0x38); return base ? At(base, 0x30) : 0; }      // the block type an empty track is made of
static DWORD GroundAt(DWORD map, int x, int z) {
    TRACE("map=0x%08lX, x=%d, z=%d", map, x, z);
    Coord c = { (DWORD)x, 0, (DWORD)z };
    return g_groundBlock[x][z] ? g_groundBlock[x][z] : BlockAt_F()(map, c);
}
static int SurfaceAt(DWORD map, int x, int z) {                         // the first storey above the ground. After ReadGround.
    TRACE("map=0x%08lX, x=%d, z=%d", map, x, z);
    if (x >= (int)SizeX(map) || z >= (int)SizeZ(map)) return GroundLevel(map) + 1;
    return (g_groundBlock[x][z] ? (int)YOf(g_groundBlock[x][z]) : ((BYTE*)At(map, 0x48))[x * SizeZ(map) + z]) + 1;
}
static bool PieceInBox(const Area& a, int x, int y, int z, bool ground) { TRACE("area=%p, x=%d, y=%d, z=%d, ground=%d", &a, x, y, z, ground); return a.Has(x, z) && y + 1 >= a.y0 && (ground || y <= a.y1); }

// ---- What is in the copy, relative to the corner of the area
struct Item {
    DWORD index, info, flags;                                           // index: its place in the block list of the snapshot
    int x, y, z, w, d, dir, first, tiles;                               // first, tiles: its part of g_tiles
    bool terrain, base, extra, outside, last;                           // base: it is the ground. extra: has data of TMUnlimiter. last: to be placed at the end.
};
static const int ITEMS = 131072, ALL_TILES = 524288;                    // enough for all terrain of a track of 256 x 256
static Item g_items[ITEMS]; static Tile g_tiles[ALL_TILES];
static int g_itemCount, g_tileCount, g_clipBlocks;
static bool g_tooMuch;                                                  // not everything had room
static DWORD g_copyFrom;                                                // the block collection of the copied track
static int g_clipW, g_clipD, g_turn;
static int g_insideW, g_insideD;                                        // the part of the copy that was not outside the normal area
static int g_lift, g_liftMin, g_liftMax;                                // storeys above the height it was copied from

// One turn takes each direction to the next, so a tile at x, z of a W x D area goes to D-1-z, x.
static Tile Turned(Tile t, int turns) {
    TRACE("tile=(%d,%d,%d), turns=%d", t.x, t.z, t.y, turns);
    int w = g_clipW, d = g_clipD;
    for (; turns; turns--) { t = Tile{ d - 1 - t.z, t.x, t.y }; int k = w; w = d; d = k; }
    return t;
}
// The corner a turned block is placed by: the game gives every direction its smallest x and z
static Tile TurnedCorner(const Item& it, int turns) {
    TRACE("item=%p, origin=(%d,%d,%d), size=%dx%d, tileCount=%d, turns=%d", &it, it.x, it.y, it.z, it.w, it.d, it.tiles, turns);
    if (it.w > 0 && it.d > 0) {                                         // from its size, a block does not have to fill all of it
        Tile a = Turned(Tile{ it.x, it.z }, turns), b = Turned(Tile{ it.x + it.w - 1, it.z + it.d - 1 }, turns);
        return Tile{ min(a.x, b.x), min(a.z, b.z) };
    }
    Tile best = Turned(g_tiles[it.first], turns);
    for (int i = 1; i < it.tiles; i++) {
        Tile t = Turned(g_tiles[it.first + i], turns);
        best.x = min(best.x, t.x); best.z = min(best.z, t.z);
    }
    return best;
}

static void DropItems() { TRACE(""); while (g_itemCount) Release_F()(g_items[--g_itemCount].info); }
static void AddItem(const Area& a, DWORD b, DWORD index, bool base, const Tile* t, int n) {
    TRACE("area=%p, block=0x%08lX, index=%lu, base=%d, tiles=%p, tileCount=%d", &a, b, index, base, t, n);
    Item& it = g_items[g_itemCount++];
    it.index = index; it.info = InfoOf(b); it.flags = FlagsOf(b); AddRef_F()(it.info);
    it.x = XOf(b) - a.x0; it.y = YOf(b); it.z = ZOf(b) - a.z0; it.dir = DirOf(b) & 3;
    it.w = it.d = 0;
    it.terrain = IsTerrain(b); it.base = base; it.extra = ExtraOf(b) != 0; it.last = (it.flags & PLACED_LAST) != 0;
    it.outside = !it.terrain && FitsOutside(it.info) != 0;
    DWORD real = it.terrain ? 0 : Unwrap(it.info);
    if (IsPlain(real)) {
        bool air = !(it.flags & GROUND_VERSION); DWORD size = air && At(real, 0xF4) ? 0x64 : 0x58;
        it.w = At(real, it.dir & 1 ? size + 8 : size); it.d = At(real, it.dir & 1 ? size : size + 8);
        if (air) { Tile s = AirShift(real, it.dir); it.x += s.x; it.z += s.z; }
    }
    it.first = g_tileCount; it.tiles = n;
    for (int k = 0; k < n; k++) g_tiles[g_tileCount++] = Tile{ t[k].x - a.x0, t[k].z - a.z0, t[k].y };
    g_clipBlocks += !it.terrain;
}
static void ListItems(DWORD map, DWORD track, const Area& a) {
    TRACE("map=0x%08lX, track=0x%08lX, area=(%d,%d,%d)-(%d,%d,%d)", map, track, a.x0, a.y0, a.z0, a.x1, a.y1, a.z1);
    static Tile t[BLOCK_TILES]; int noTiles = 0, low = 9999, high = 0;
    DropItems(); ReadGround(map, track);
    g_tileCount = g_clipBlocks = 0; g_tooMuch = false; g_copyFrom = Collection(map);
    g_clipW = a.W(); g_clipD = a.D(); g_turn = g_lift = 0;
    g_insideW = min(g_clipW, (int)SizeX(map) - a.x0); g_insideD = min(g_clipD, (int)SizeZ(map) - a.z0);
    EachBlock(track, [&](DWORD b, DWORD i) {
        if (g_tooMuch) return;
        bool terrain = IsTerrain(b), base = false; int n = TilesOf(b, t, BLOCK_TILES);
        noTiles += !At(b, 0x28);
        if (terrain) {
            if ((DWORD)t[0].x >= MAP_MAX || (DWORD)t[0].z >= MAP_MAX || YOf(b) >= SizeY(map)) return;
            base = g_groundBlock[t[0].x][t[0].z] == b;
        }
        if (!(terrain ? PieceInBox(a, t[0].x, YOf(b), t[0].z, base) : Touches(a, t, n))) return;
        if (g_itemCount == ITEMS || g_tileCount + n > ALL_TILES) { g_tooMuch = true; return; }
        AddItem(a, b, i, base, t, n);
        for (int k = 0; k < n; k++) { int y = terrain ? YOf(b) + 1 : t[k].y; low = min(low, y); high = max(high, y); }
    });
    // Down to the ground, but never lower than it was; up to the top of the track.
    g_liftMin = g_itemCount ? min(0, GroundLevel(map) + 1 - low) : 0;
    g_liftMax = g_itemCount ? max(0, (int)SizeY(map) - 1 - high) : 0;
    if (noTiles) Log("copy: %d blocks without a list of tiles", noTiles);
}
