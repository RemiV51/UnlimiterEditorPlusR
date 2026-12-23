// Unlimiter Editor Plus, early prototype. F9 turns Terraform mode on and off in TMUnlimiter's editor.
// In Terraform mode, a finished terrain drag is placed by the game's own terrain code (filled area, ground level)
// instead of TMUnlimiter's border-only version. Preview, sound and undo stay with the normal editor.
// All addresses are for load address 400000 and shifted at run time. See docs/research.md.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#pragma comment(lib, "user32.lib")

static DWORD g_shift;
static wchar_t g_log[MAX_PATH];

static void Log(const char* fmt, ...) {
    FILE* f = _wfopen(g_log, L"a");
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

static DWORD& At(DWORD obj, DWORD off) { return *(DWORD*)(obj + off); }

struct Coord { DWORD x, y, z; };
struct Text { DWORD length; DWORD chars; };          // the game's string

// Game functions. First argument is `this`.
#define GAME(name, address, ret, ...) \
    static const DWORD name##_AT = address; \
    typedef ret (__thiscall* name##_T)(__VA_ARGS__); \
    static name##_T name##_F() { return (name##_T)(name##_AT + g_shift); }
GAME(ZoneOfBlock,  0x60DA10, DWORD, DWORD coll, DWORD block)            // terrain type a block belongs to
GAME(ZoneById,     0x60D820, DWORD, DWORD coll, DWORD* id)
GAME(FrontierUpTo, 0x610580, DWORD, DWORD coll, DWORD* id)              // border type leading up to a terrain type
GAME(TerrainAt,    0x5AB780, DWORD*, DWORD map, Coord c)                // terrain type id of a column
GAME(ToGround,     0x4744B0, int, void* tool, Coord* c)                 // sets c.y to ground level
GAME(CheckTile,    0x475590, int, void* tool, DWORD block, Coord c, int first, Text* err)
GAME(ApplyArea,    0x475FD0, void, void* tool, DWORD block)
GAME(FreeText,     0x5F4320, void, Text* t)
GAME(FreeBytes,    0x6F6480, void, DWORD list)
GAME(FreeIds,      0x446140, void, DWORD list)
GAME(BlockAt,      0x5AB210, DWORD, DWORD map, Coord c)                 // y = 0: the terrain block of a column
GAME(TopTerrain,   0x5AB8C0, DWORD*, DWORD map, DWORD id)               // border id to the id of the terrain on top
GAME(ResizeArray,  0x4634E0, void, DWORD array, DWORD count)
GAME(PieceFor,     0x65D6D0, DWORD*, DWORD map, Coord c)                // block, x, y, z, direction, shape; 0 = already right
GAME(TargetHeight, 0x474590, BYTE, void* tool, Coord c, DWORD id)       // height a terrain type gets when dragged from c
GAME(FreeHistory,  0x5A82E0, void, DWORD array)
GAME(AppendId,     0x473820, void, DWORD list, const DWORD* id)
GAME(AppendByte,   0x9058F0, void, DWORD list, const BYTE* value)
GAME(NodeInit,     0x60CFF0, DWORD, DWORD node, DWORD zone, DWORD parent, DWORD depth)
GAME(NodeBorder,   0x60DD30, void, DWORD node, DWORD border)
GAME(NodeChild,    0x60DD00, void, DWORD node, DWORD child)
GAME(NodeFree,     0x60DC10, void, DWORD node)                          // frees the children too, not the node itself
GAME(Release,      0x924910, void, DWORD object)
GAME(EditorSound, 0x59C130, void, DWORD owner, int sound, int variant)
GAME(PlaceArea,    0x4AAAE0, int, DWORD editor, DWORD block)            // what the editor normally calls
static const DWORD NEW_AT = 0x403079, FREE_AT = 0x402F70, EMPTY_TEXT = 0xBBF7DC;

static const struct { DWORD at; BYTE code[8]; } EXPECTED[] = {
    { 0x60DA10, { 0x53, 0x55, 0x56, 0x8B, 0xE9, 0x57, 0x8D, 0x7D } },
    { 0x60D820, { 0x53, 0x55, 0x56, 0x57, 0x8D, 0x79, 0x20, 0x8B } },
    { 0x610580, { 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x0C, 0x56, 0x57 } },
    { 0x4744B0, { 0x53, 0x55, 0x56, 0x8B, 0x74, 0x24, 0x10, 0x8B } },
    { 0x5F4320, { 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x3B, 0x05 } },
    { 0x6F6480, { 0x8B, 0x41, 0x04, 0x50, 0xE8, 0xE2, 0xCA, 0xD0 } },
    { 0x446140, { 0x8B, 0x41, 0x04, 0x85, 0xC0, 0x74, 0x1F, 0x8B } },
    { 0x5AB210, { 0x53, 0x8B, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x8B } },
    { 0x4634E0, { 0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1, 0x8B } },
    { 0x5A82E0, { 0x53, 0x56, 0x8B, 0xF1, 0x33, 0xDB, 0x39, 0x1E } },
    { 0x403079, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0xEB, 0x0D } },
    { 0x473820, { 0x56, 0x57, 0x8B, 0xF1, 0x8B, 0x3E, 0x83, 0xC7 } },
    { 0x9058F0, { 0x56, 0x57, 0x8B, 0xF1, 0x8B, 0x3E, 0x83, 0xC7 } },
    { 0x60DD30, { 0x56, 0x8B, 0xF1, 0x8B, 0x4C, 0x24, 0x08, 0xE8 } },
    { 0x60DD00, { 0x56, 0x8B, 0xF1, 0x8D, 0x44, 0x24, 0x08, 0x50 } },
    { 0x59C130, { 0x8B, 0x44, 0x24, 0x04, 0x56, 0x50, 0xE8, 0x75 } },
    { 0x924910, { 0x51, 0x53, 0x8B, 0xD9, 0x57, 0x8B, 0x7B, 0x04 } },
};

static const DWORD CATALOG = 0xB38734, TERRAIN = 0xB3CBF4;               // method tables
static const DWORD SLOT_MOUSE = 0xA8, SLOT_PLACE = 0x104, MOUSE_FN = 0x477A50;
static DWORD g_mouseFn;

// Stand-in for the game's terrain editor object. The terrain code reads only the track (+20) and its own fields
// from +518 on. Its method calls are forwarded to the real editor, running the base methods the terrain editor uses.
static struct Tool {
    DWORD table, pad1[7], map, pad2[(0x518 - 0x24) / 4];
    Coord start, end;                                // +518, +524
    DWORD dragging, list, pad3[2];                   // +530, +534
    DWORD stateCount; DWORD* states;                 // +540, one entry per map column
    int raise;                                       // +548
} g_tool;
static_assert(sizeof(Tool) == 0x54C, "tool layout");

static const int SLOTS = 0x150 / 4;
static DWORD g_table[SLOTS], g_editor;

// TMUnlimiter keeps two values per column: terrain type (track +3C) and height (+44). After loading a track they are
// what the game expects, but for terrain placed with TMUnlimiter they are not. So both are read from the terrain
// blocks themselves, the way the loader does it: type = the terrain on top, height = the block's.
// The game also keeps a third list (+4C), the terrain below each column, which TMUnlimiter never creates.
// Columns brings all this into the game's form for one operation and back afterwards.
// TMUnlimiter also switches off the game's builder of the terrain hierarchy (60EA50 returns 0 at once), so the tree at
// collection +40 is missing. Same result as 60EA50, plus a stop for terrain types that lead back to themselves.
static DWORD BuildNode(DWORD coll, DWORD zone, DWORD parent, DWORD depth) {
    if (depth > 16) return 0;
    for (DWORD p = parent; p; p = At(p, 4)) if (At(p, 0) == zone) return 0;
    DWORD node = (DWORD)((void*(__cdecl*)(DWORD))(NEW_AT + g_shift))(0x28);
    if (!node) return 0;
    NodeInit_F()(node, zone, parent, depth);
    DWORD n = At(coll, 0x14), list = At(coll, 0x18);
    for (DWORD i = 0; i < n; i++) {
        DWORD border = At(list, i * 4);
        if (At(border, 0x1C) != 1 || At(border, 0x34) != At(zone, 0x14)) continue;
        NodeBorder_F()(node, border);
        for (DWORD k = 0; k < n; k++) {
            DWORD flat = At(list, k * 4);
            if (At(flat, 0x1C) != 0 || At(flat, 0x14) != At(border, 0x38)) continue;
            DWORD child = flat == zone ? node : BuildNode(coll, flat, node, depth + 1);
            if (child) NodeChild_F()(node, child);
        }
    }
    return node;
}

// One column from the ground up: every terrain it stands on, its own on top
struct Chain {
    DWORD n, ids[16]; BYTE heights[16];
    bool Push(DWORD id, BYTE h) { if (n >= 16) return false; ids[n] = id; heights[n++] = h; return true; }
    bool Top(DWORD id, DWORD h) const { return n && ids[n - 1] == id && heights[n - 1] == h; }
    DWORD Common(const Chain& o) const { DWORD k = 0; while (k < n && k < o.n && ids[k] == o.ids[k] && heights[k] == o.heights[k]) k++; return k; }
};

static struct Columns {
    DWORD map, coll, sizeX, sizeZ, count;
    DWORD *types; BYTE* heights;                     // the track's own arrays
    DWORD *oldTypes, *keepTypes, *hidden; BYTE *oldHeights, *keepHeights, *placed, *bad;
    bool ownHistory; DWORD ownTree;
    Chain* chains; DWORD steps[64][3], stepCount;    // step: lower terrain, upper terrain, height

    Coord At0(DWORD i) { Coord c = { i / sizeZ, 0, i % sizeZ }; return c; }

    // Replacing a tile, the game asks for the terrain type of the block that is there. Custom blocks have none, so for
    // this one operation they look like plain ground, which the game leaves alone. Inside the drag they look one step
    // too high (Expose), so that they are always replaced.
    void Hide(DWORD i, DWORD block, DWORD info, DWORD y) {
        DWORD* h = hidden + i * 5;
        h[0] = block; h[1] = At(block, 0x24); h[2] = At(block, 0x4C); h[3] = At(block, 0x54); h[4] = At(block, 0x60);
        At(block, 0x24) = info; At(block, 0x4C) = y;
    }
    void Expose(Coord a, Coord b) {
        for (DWORD x = a.x; x <= b.x; x++)
            for (DWORD z = a.z; z <= b.z; z++) {
                DWORD i = x * sizeZ + z;
                if (hidden[i * 5]) At(hidden[i * 5], 0x4C) = heights[i] + 1;
            }
    }
    void Unhide(DWORD block) {                       // one block that is about to be removed, or 0 for all
        for (DWORD i = 0; i < count; i++) {
            DWORD* h = hidden + i * 5;
            if (!bad[i] || !h[0] || (block && h[0] != block)) continue;
            At(h[0], 0x24) = h[1]; At(h[0], 0x4C) = h[2]; At(h[0], 0x54) = h[3]; At(h[0], 0x60) = h[4]; h[0] = 0;
        }
    }

    // A hill edge only has height where it belongs to a filled 2x2 square. Without one the game uses flat pieces, so
    // repainting an outline made with TMUnlimiter (walls and corners around nothing) would flatten all of it.
    // Such edges count as the terrain below them: replaced where the drag needs the place, otherwise left alone.
    DWORD HideHandMade() {
        const DWORD FLAT = 1 << 4 | 1 << 8 | 1 << 10 | 1 << 11 | 1 << 12 | 1 << 13;
        DWORD* lower = (DWORD*)calloc(count, 4); DWORD n = 0;
        if (!lower) return 0;
        for (DWORD i = 0; i < count; i++) {
            if (bad[i]) continue;
            DWORD b = BlockAt_F()(map, At0(i)), z = ZoneOfBlock_F()(coll, At(b, 0x24)), shape = At(b, 0x60) & 0x3F;
            if (At(z, 0x1C) != 1 || (shape < 32 && FLAT >> shape & 1)) continue;
            bool filled = false; int x = i / sizeZ, y = i % sizeZ;
            for (int k = 0; k < 4 && !filled; k++) {
                int a = x + (k & 1 ? 1 : -1), c = y + (k & 2 ? 1 : -1);
                if (a < 0 || c < 0 || a >= (int)sizeX || c >= (int)sizeZ) continue;
                filled = keepHeights[a * sizeZ + y] >= keepHeights[i] && keepHeights[x * sizeZ + c] >= keepHeights[i] && keepHeights[a * sizeZ + c] >= keepHeights[i];
            }
            DWORD below = filled ? 0 : ZoneById_F()(coll, &At(z, 0x34));
            if (below && At(below, 0x1C) == 0 && At(below, 0x30) && keepHeights[i] >= At(z, 0x20)) lower[i] = z;
        }
        for (DWORD i = 0; i < count; i++) {          // only now, the search above needs the original heights
            if (!lower[i]) continue;
            DWORD below = ZoneById_F()(coll, &At(lower[i], 0x34));
            keepTypes[i] = At(below, 0x14); keepHeights[i] -= (BYTE)At(lower[i], 0x20); bad[i] = 1; n++;
        }
        free(lower);
        return n;
    }

    // The step from terrain a at height h to terrain b at height y, one storey up
    bool Up(DWORD a, int h, DWORD b, int y) {
        for (DWORD k = 0; k < stepCount; k++) if (steps[k][0] == a && steps[k][1] == b && h + (int)steps[k][2] == y) return true;
        return false;
    }
    // Column i next to one with a known chain: on the same storey, one up, one down, or up from the same terrain below
    bool Join(DWORD i, const Chain& a) {
        DWORD id = *TopTerrain_F()(map, keepTypes[i]), t = a.n - 1; int y = keepHeights[i]; Chain c = a;
        if (a.Top(id, y)) {}
        else if (Up(a.ids[t], a.heights[t], id, y)) { if (!c.Push(id, (BYTE)y)) return false; }
        else if (t && a.ids[t - 1] == id && a.heights[t - 1] == y) c.n--;
        else if (t && Up(a.ids[t - 1], a.heights[t - 1], id, y)) { c.n--; c.Push(id, (BYTE)y); }
        else return false;
        chains[i] = c;
        return true;
    }
    template <class F> void Around(DWORD i, F f) {   // the 8 neighbours inside the map
        int x = i / sizeZ, z = i % sizeZ;
        for (int a = x - 1; a <= x + 1; a++)
            for (int c = z - 1; c <= z + 1; c++)
                if ((a != x || c != z) && a >= 0 && c >= 0 && a < (int)sizeX && c < (int)sizeZ) f((DWORD)(a * sizeZ + c));
    }

    // The game expects neighbours to be at most one storey apart, standing on the same terrain. It lowers a column until
    // that is true and reads past the end of its list if it never is. With TMUnlimiter anything can stand anywhere, so:
    // 1. Storeys are followed from the ground outwards. What they do not reach counts as ground.
    // 2. What is still too high for a neighbour counts as the highest storey that fits.
    // Such columns are `bad`: replaced where the drag needs the place, otherwise left alone.
    bool BuildChains(DWORD baseId, DWORD ground) {
        DWORD n = At(coll, 0x14), list = At(coll, 0x18);
        for (DWORD k = 0; k < n && stepCount < 64; k++) {
            DWORD z = At(list, k * 4);
            if (At(z, 0x1C) != 1) continue;
            steps[stepCount][0] = At(z, 0x34); steps[stepCount][1] = At(z, 0x38); steps[stepCount++][2] = At(z, 0x20);
        }
        DWORD* queue = (DWORD*)malloc(count * 4); BYTE* waiting = (BYTE*)calloc(count, 1);
        if (!queue || !waiting) { free(queue); free(waiting); return false; }
        DWORD from = 0, to = 0, loose = 0, lowered = 0;
        for (DWORD i = 0; i < count; i++)
            if (keepTypes[i] == baseId && keepHeights[i] == ground) { chains[i].Push(baseId, (BYTE)ground); queue[to++] = i; }
        for (; from < to; from++) Around(queue[from], [&](DWORD k) { if (!chains[k].n && Join(k, chains[queue[from]])) queue[to++] = k; });
        for (DWORD i = 0; i < count; i++) if (!chains[i].n) { chains[i].Push(baseId, (BYTE)ground); bad[i] = 1; loose++; }
        from = to = 0;                               // now a ring: a column waits at most once
        for (DWORD i = 0; i < count; i++) { queue[i] = i; waiting[i] = 1; }
        for (DWORD left = count; left; left--) {
            DWORD i = queue[from]; from = (from + 1) % count; waiting[i] = 0;
            DWORD fits = chains[i].n;
            Around(i, [&](DWORD k) { fits = min(fits, chains[i].Common(chains[k]) + 1); });
            if (fits >= chains[i].n) continue;
            chains[i].n = fits; bad[i] = 1; lowered++;
            Around(i, [&](DWORD k) { if (!waiting[k]) { waiting[k] = 1; queue[to] = k; to = (to + 1) % count; left++; } });
        }
        free(queue); free(waiting);
        for (DWORD i = 0; i < count; i++) if (bad[i]) { keepTypes[i] = chains[i].ids[chains[i].n - 1]; keepHeights[i] = chains[i].heights[chains[i].n - 1]; }
        if (loose || lowered) Log("columns: %lu not connected to the ground at height %lu, %lu too high for their neighbours", loose, ground, lowered);
        return true;
    }

    bool Begin(DWORD m) {
        memset(this, 0, sizeof *this);
        map = m; coll = At(m, 0x90); sizeX = At(m, 0xA8); sizeZ = At(m, 0xB0); count = sizeX * sizeZ;
        if (!count || At(m, 0x3C) != count || At(m, 0x44) != count) {
            Log("columns: %lu expected, arrays hold %lu and %lu", count, At(m, 0x3C), At(m, 0x44));
            return false;
        }
        types = (DWORD*)At(m, 0x40); heights = (BYTE*)At(m, 0x48);
        oldTypes = (DWORD*)malloc(count * 4);
        keepTypes = (DWORD*)malloc(count * 4); hidden = (DWORD*)calloc(count, 20); chains = (Chain*)calloc(count, sizeof(Chain)); keepHeights = (BYTE*)malloc(count);
        oldHeights = (BYTE*)malloc(count); placed = (BYTE*)calloc(count, 1); bad = (BYTE*)calloc(count, 1);
        if (!oldTypes || !keepTypes || !keepHeights || !oldHeights || !placed || !bad || !hidden || !chains) { Free(); return false; }
        memcpy(oldTypes, types, count * 4); memcpy(oldHeights, heights, count);
        DWORD base = At(coll, 0x38), ground = 0, seen[256] = { 0 };
        DWORD noBlock = 0, noZone = 0, noType = 0, borders = 0;
        for (DWORD i = 0; i < count; i++) {
            DWORD b = BlockAt_F()(map, At0(i));
            DWORD z = b ? ZoneOfBlock_F()(coll, At(b, 0x24)) : 0;
            if (!b) noBlock++;
            else if (!z) { noZone++; bad[i] = 1; }
            else if (At(z, 0x1C) == 1 && !ZoneById_F()(coll, &At(z, 0x38))) { noType++; bad[i] = 1; }
            else {
                borders += At(z, 0x1C) == 1;
                keepTypes[i] = At(z, 0x14); keepHeights[i] = (BYTE)At(b, 0x4C);
                if (z == base) seen[keepHeights[i]]++;
            }
        }
        Log("columns: %lu, borders %lu, without terrain block %lu, custom %lu, unknown type %lu", count, borders, noBlock, noZone, noType);
        if (noBlock || !base || !At(base, 0x30)) { Free(); return false; }
        for (DWORD h = 1; h < 256; h++) if (seen[h] > seen[ground]) ground = h;
        DWORD deco = At(m, 0x114) ? At(At(m, 0x114), 0x58) : 0, own = deco ? At(deco, 0x38) & 0xFF : ground;
        if (own != ground) Log("columns: ground height %lu, most common is %lu", own, ground);
        if (seen[own]) ground = own;                 // the track's own ground, unless nothing is left of it
        for (DWORD i = 0; i < count; i++) if (bad[i]) { keepTypes[i] = At(base, 0x14); keepHeights[i] = (BYTE)ground; }
        DWORD handMade = HideHandMade();
        if (handMade) Log("columns: %lu hand-made edges, left alone outside the drag", handMade);
        if (!BuildChains(At(base, 0x14), ground)) { Free(); return false; }
        for (DWORD i = 0; i < count; i++) if (bad[i]) Hide(i, BlockAt_F()(map, At0(i)), At(ZoneById_F()(coll, &keepTypes[i]), 0x30), keepHeights[i]);
        if (!At(coll, 0x40)) {
            ownTree = BuildNode(coll, base, 0, 0);
            Log("columns: terrain tree %s", ownTree ? "built" : "could not be built");
            if (!ownTree) { Unhide(0); Free(); return false; }
            At(coll, 0x40) = ownTree;
        }
        DWORD newTypes = 0, newHeights = 0;
        for (DWORD i = 0; i < count; i++) {
            types[i] = *TopTerrain_F()(map, keepTypes[i]);
            newTypes += !bad[i] && keepTypes[i] != oldTypes[i];
            newHeights += !bad[i] && heights[i] != keepHeights[i];
            heights[i] = keepHeights[i];
        }
        if (newTypes || newHeights) Log("columns: %lu types and %lu heights did not match the blocks", newTypes, newHeights);
        if (At(map, 0x4C) == 0 && At(map, 0x50) == 0) {
            ownHistory = true;
            ResizeArray_F()(map + 0x4C, count);
            memset((void*)At(map, 0x50), 0, count * 4);
            for (DWORD i = 0; i < count; i++) {
                void* e = ((void*(__cdecl*)(DWORD))(NEW_AT + g_shift))(0x18);
                memset(e, 0, 0x18);
                At(At(map, 0x50), i * 4) = (DWORD)e;
            }
            for (DWORD i = 0; i < count; i++) {
                const Chain& c = chains[i]; DWORD h = At(At(map, 0x50), i * 4);
                for (DWORD k = 0; k + 1 < c.n; k++) { AppendId_F()(h, &c.ids[k]); AppendByte_F()(h + 0x0C, &c.heights[k]); }
            }
        }
        // Above the ground a hidden block also has to be the piece the game expects there, or it would be replaced
        // together with everything around it. The game says which one, now that it has all it needs.
        for (DWORD i = 0; i < count; i++) {
            if (!bad[i] || chains[i].n < 2) continue;
            DWORD block = hidden[i * 5], *piece = PieceFor_F()(map, At0(i));
            if (!piece) continue;
            At(block, 0x24) = piece[0]; At(block, 0x54) = piece[4]; At(block, 0x60) = (At(block, 0x60) & ~0x3F) | (piece[5] & 0x3F);
            if (piece[0]) Release_F()(piece[0]);
            ((void(__cdecl*)(DWORD*))(FREE_AT + g_shift))(piece);
        }
        return true;
    }
    // TMUnlimiter updates the arrays its own way whenever a terrain block changes. The terrain code must not see that.
    void Keep() { memcpy(keepTypes, types, count * 4); memcpy(keepHeights, heights, count); }
    void PutBack() { memcpy(types, keepTypes, count * 4); memcpy(heights, keepHeights, count); }
    // What TMUnlimiter wrote for a column it just placed is what it gets back at the end
    void Placed(Coord c) {
        if (c.x >= sizeX || c.z >= sizeZ) return;
        DWORD i = c.x * sizeZ + c.z;
        placed[i] = 1; oldTypes[i] = types[i]; oldHeights[i] = heights[i];
    }

    DWORD RestoreTypes() {
        Unhide(0);
        DWORD changed = 0;
        for (DWORD i = 0; i < count; i++) changed += placed[i];
        memcpy(types, oldTypes, count * 4); memcpy(heights, oldHeights, count);
        return changed;
    }
    // After a failure: the terrain types go back to TMUnlimiter's form, the unfinished list is dropped without freeing it
    void Abandon() {
        RestoreTypes();
        if (ownHistory) At(map, 0x4C) = At(map, 0x50) = 0;
        if (ownTree) At(coll, 0x40) = 0;
    }
    DWORD End() {
        DWORD changed = RestoreTypes();
        if (ownHistory) FreeHistory_F()(map + 0x4C);
        if (ownTree) { At(coll, 0x40) = 0; NodeFree_F()(ownTree); ((void(__cdecl*)(DWORD))(FREE_AT + g_shift))(ownTree); }
        Free();
        return changed;
    }
    void Free() { free(oldTypes); free(keepTypes); free(keepHeights); free(oldHeights); free(placed); free(bad); free(hidden); free(chains); chains = NULL; oldTypes = keepTypes = hidden = NULL; keepHeights = oldHeights = placed = bad = NULL; }
} g_columns;

static const DWORD SLOT_ADD = 0x110, SLOT_REMOVE = 0x118;
static int __fastcall AddBlock(DWORD, DWORD, DWORD info, DWORD a, Coord c, DWORD dir, DWORD variant, DWORD d, DWORD e, DWORD f, DWORD g) {
    typedef int(__thiscall* F)(DWORD, DWORD, DWORD, Coord, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
    g_columns.Keep();
    int result = ((F)At(TERRAIN + g_shift, SLOT_ADD))(g_editor, info, a, c, dir, variant, d, e, f, g);
    g_columns.Placed(c);
    g_columns.PutBack();
    return result;
}
static int __fastcall RemoveBlock(DWORD, DWORD, DWORD block, DWORD a, DWORD b) {
    typedef int(__thiscall* F)(DWORD, DWORD, DWORD, DWORD);
    g_columns.Unhide(block);
    g_columns.Keep();
    int result = ((F)At(TERRAIN + g_shift, SLOT_REMOVE))(g_editor, block, a, b);
    g_columns.PutBack();
    return result;
}

static bool BuildTable() {
    BYTE* p = (BYTE*)VirtualAlloc(NULL, SLOTS * 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!p) return false;
    for (int i = 0; i < SLOTS; i++, p += 16) {       // mov ecx,[g_editor] / jmp method
        p[0] = 0x8B; p[1] = 0x0D; *(DWORD**)(p + 2) = &g_editor;
        p[6] = 0xE9; *(DWORD*)(p + 7) = At(TERRAIN + g_shift, i * 4) - (DWORD)(p + 11);
        g_table[i] = (DWORD)p;
    }
    g_table[SLOT_ADD / 4] = (DWORD)AddBlock;
    g_table[SLOT_REMOVE / 4] = (DWORD)RemoveBlock;
    DWORD old;
    return VirtualProtect(p - SLOTS * 16, SLOTS * 16, PAGE_EXECUTE_READ, &old) != 0;
}

static bool g_terraform;
static int g_failures;                               // drags stopped by an error
static const char* g_step;

static void FreeList() {
    if (!g_tool.list) return;
    FreeBytes_F()(g_tool.list + 0xC);
    FreeIds_F()(g_tool.list);
    ((void(__cdecl*)(DWORD))(FREE_AT + g_shift))(g_tool.list);
    g_tool.list = 0;
}

static const int SOUND_ON = 0x15, SOUND_OFF = 0x14, SOUND_REFUSED = 0x17;  // the editor's place, other and error sounds
static void Sound(DWORD editor, int sound) {
    if (At(editor, 0x1C)) EditorSound_F()(At(editor, 0x1C), sound, -1);
}

// TMUnlimiter 2.0.9-rc.1 shows its own wrapper blocks for terrain. They keep the terrain type at +138.
// The method tables are compared exactly, so any other version is simply not recognised.
static DWORD ZoneOf(DWORD coll, DWORD block) {
    static const DWORD HIGH = 0x3F14B0A8, FLAT = 0x3F14B1A4, TEMPORARY = 0x3F14AE20;
    for (int i = 0; i < 4 && block && At(block, 0) == TEMPORARY; i++) block = At(block, 0x130);
    if (!block) return 0;
    if (At(block, 0) == HIGH || At(block, 0) == FLAT) {
        // TMUnlimiter's own copy of the terrain type. The block field of flat ones is empty, so use the game's type by id.
        DWORD copy = At(block, 0x138), own = copy ? ZoneById_F()(coll, &At(copy, 0x14)) : 0;
        return own ? own : copy;
    }
    return ZoneOfBlock_F()(coll, block);
}

static bool g_strict;                                // for tests: decide like the vanilla tool

// Applies the terrain to one rectangle. The game takes the old terrain from the start tile, so a rectangle that does
// not contain the drag's start gets a copy of that tile's values in its corner first. They are overwritten at once.
typedef Chain StartTile;
static bool ReadStart(Coord c, StartTile* t) { *t = g_columns.chains[c.x * g_columns.sizeZ + c.z]; return t->n != 0; }

// What the drag puts everywhere, from the start tile. Same steps as the beginning of ApplyArea.
static bool Target(DWORD zone, Coord s, Chain* t) {
    Chain c; ReadStart(s, &c);
    DWORD id = At(zone, 0x14), n = c.n; BYTE h = TargetHeight_F()(&g_tool, s, id);
    *t = c;
    if (c.Top(id, h)) return true;
    for (; n; n--) {
        if (g_columns.Up(c.ids[n - 1], c.heights[n - 1], id, h)) { t->n = n; return t->Push(id, h); }
        if (n < c.n && n > 1 && c.ids[n - 1] == id && c.heights[n - 1] == h) { t->n = n; return true; }
    }
    t->n = 0;                                        // nothing below it: only right for the ground itself
    t->Push(id, h);
    return g_columns.chains && At(At(g_columns.coll, 0x38), 0x14) == id;
}
// The game's own check looks at the tile alone and trusts that the ones around it fit. Here they may not.
static bool Allowed(DWORD block, Coord c, const Chain& target, Text* err) {
    bool fits = CheckTile_F()(&g_tool, block, c, 0, err) != 0;
    if (fits) g_columns.Around(c.x * g_columns.sizeZ + c.z, [&](DWORD k) { fits = fits && target.Common(g_columns.chains[k]) + 1 >= target.n; });
    return fits;
}
static void ApplyRect(DWORD block, const StartTile* t, Coord a, Coord b) {
    g_columns.Expose(a, b);
    DWORD i = a.x * g_columns.sizeZ + a.z, h = At(At(g_columns.map, 0x50), i * 4);
    g_columns.types[i] = t->ids[t->n - 1]; g_columns.heights[i] = t->heights[t->n - 1];
    At(h, 0) = At(h, 0x0C) = 0;
    for (DWORD k = 0; k + 1 < t->n; k++) { AppendId_F()(h, &t->ids[k]); AppendByte_F()(h + 0x0C, &t->heights[k]); }
    g_tool.start = a; g_tool.end = b;
    g_tool.stateCount = g_columns.count;
    g_tool.states = (DWORD*)calloc(g_tool.stateCount, 4);
    if (!g_tool.states) return;
    ApplyArea_F()(&g_tool, block);
    free(g_tool.states);
    g_tool.states = NULL; g_tool.stateCount = 0;
}

static void Terraform(DWORD editor, DWORD zone) {
    DWORD map = At(editor, 0x20), coll = At(map, 0x90), sizeX = At(map, 0xA8), sizeZ = At(map, 0xB0);
    bool flat = At(zone, 0x1C) == 0;
    if (!flat) {                                     // a border block: use the terrain it leads up to
        zone = ZoneById_F()(coll, &At(zone, 0x38));
        if (!zone || At(zone, 0x1C) != 0 || !At(zone, 0x30)) { Log("terraform: border has no terrain on top"); Sound(editor, SOUND_REFUSED); return; }
    }
    DWORD block = At(zone, 0x30);
    if (!block) { Log("terraform: terrain type without a block"); Sound(editor, SOUND_REFUSED); return; }
    Coord s = *(Coord*)(editor + 0x3E4), e = *(Coord*)(editor + 0x3F0);
    if (s.x >= sizeX || e.x >= sizeX || s.z >= sizeZ || e.z >= sizeZ) { Log("terraform: drag leaves the map"); return; }

    memset(&g_tool, 0, sizeof g_tool);
    g_tool.table = (DWORD)g_table;
    g_tool.map = map;
    g_editor = editor;
    g_step = "checking";
    bool begun = false;
    __try {
        begun = g_columns.Begin(map);
        if (!begun) { Log("terraform: refused, this track's terrain cannot be handled yet"); Sound(editor, SOUND_REFUSED); return; }
        ToGround_F()(&g_tool, &s);                   // after Begin: it goes by the corrected heights
        if (!s.y) { Log("terraform: no ground at %lu,%lu", s.x, s.z); begun = false; g_columns.End(); return; }
        e.y = s.y;
        g_tool.start = s;
        g_tool.end = e;
        g_tool.dragging = 1;
        Text err = { 0, At(EMPTY_TEXT + g_shift, 0) };
        Chain target; bool known;
        // Start on the same terrain: one storey on top. At its edge there is no room for one: widen it instead.
        // The flat tile of the track's basic terrain (grass) only levels.
        if (*TerrainAt_F()(map, s) == At(zone, 0x14) && (g_strict || !flat || zone != At(coll, 0x38))) {
            DWORD up = FrontierUpTo_F()(coll, &At(zone, 0x14));
            if (up) g_tool.raise = (int)At(up, 0x20);
            if (g_tool.raise && !g_strict && !(Target(zone, s, &target) && Allowed(block, s, target, &err))) { g_tool.raise = 0; FreeList(); }
        }
        known = Target(zone, s, &target);
        Log("terraform: start=(%lu,%lu,%lu) end=(%lu,%lu) raise=%d", s.x, s.y, s.z, e.x, e.z, g_tool.raise);
        DWORD x0 = min(s.x, e.x), x1 = max(s.x, e.x), z0 = min(s.z, e.z), z1 = max(s.z, e.z), w = z1 - z0 + 1;
        int bad = 0, all = (int)((x1 - x0 + 1) * w);
        BYTE* ok = (BYTE*)calloc(all, 1);
        StartTile start;
        if (ok && ReadStart(s, &start)) {
            Coord c = s;
            for (c.x = x0; c.x <= x1; c.x++)
                for (c.z = z0; c.z <= z1; c.z++) {
                    BYTE fine = known && Allowed(block, c, target, &err);
                    ok[(c.x - x0) * w + c.z - z0] = fine;
                    bad += !fine;
                }
            if (bad == all || (bad && g_strict)) {
                Log("terraform: refused, %d of %d tiles are not allowed", bad, all);
                Sound(editor, SOUND_REFUSED);
            } else {
                Log("terraform: applying, %d of %d tiles skipped", bad, all);
                g_step = "placing";
                for (DWORD x = x0; x <= x1; x++)
                    for (DWORD z = z0; z <= z1; z++) {       // biggest rectangle of allowed tiles from here
                        if (!ok[(x - x0) * w + z - z0]) continue;
                        DWORD ez = z, ex = x;
                        while (ez < z1 && ok[(x - x0) * w + ez + 1 - z0]) ez++;
                        for (bool full = true; full && ex < x1; ) {
                            for (DWORD k = z; k <= ez; k++) full = full && ok[(ex + 1 - x0) * w + k - z0];
                            if (full) ex++;
                        }
                        for (DWORD i = x; i <= ex; i++) memset(ok + (i - x0) * w + z - z0, 0, ez - z + 1);
                        Coord a = { x, s.y, z }, b = { ex, s.y, ez };
                        ApplyRect(block, &start, a, b);
                    }
            }
        }
        free(ok);
        FreeText_F()(&err);
        FreeList();
        begun = false;
        DWORD changed = g_columns.End();
        Log("terraform: done, %lu columns changed", changed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Leaves the game running. The game works out a rectangle completely before it places anything, so what was
        // placed so far is whole. Memory of this operation is not freed, its state is unknown.
        Log("terraform: FAILED while %s, this drag was stopped", g_step);
        g_failures++;
        if (begun) g_columns.Abandon();
        Sound(editor, SOUND_REFUSED);
    }
}

static int __fastcall PlaceStub(DWORD editor, DWORD, DWORD block) {
    if (g_terraform && block) {
        DWORD zone = ZoneOf(At(At(editor, 0x20), 0x90), block);
        Log("place: block table=%08lX kind=%lu, %s", At(block, 0), At(block, 0x7C), zone ? "terrain" : "not terrain, left to TMUnlimiter");
        if (zone) { Terraform(editor, zone); return 1; }
    }
    return PlaceArea_F()(editor, block);
}

static bool Readable(DWORD a) {
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery((void*)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}

static const wchar_t MARK[] = L"[TERRAFORM ON] ";

// Until there is a real button, the window title shows the mode. It is put back if something else rewrites the title.
static void ShowMode(HWND w) {
    static bool logged;
    wchar_t now[512], text[600];
    GetWindowTextW(w, now, 512);
    size_t n = wcslen(MARK);
    bool marked = !wcsncmp(now, MARK, n);
    if (marked == g_terraform) return;
    if (g_terraform) { wcscpy(text, MARK); wcscat(text, now); }
    else wcscpy(text, now + n);
    BOOL ok = SetWindowTextW(w, text);
    if (!ok && !logged) { logged = true; Log("cannot change the window title, error %lu", GetLastError()); }
}

static DWORD g_seen, g_seenTable;                    // the block editor and its method table, from its mouse handler

// The mouse handler only runs while the mouse is in use, so F9 is read from a timer, which the game's message loop
// calls in the same thread. The low bit reports a press that began and ended since the last look.
static void Poll() {
    static bool wasDown, first = true;
    static DWORD shownAt;
    SHORT key = GetAsyncKeyState(VK_F9);
    bool down = (key & 0x8000) != 0, pressed = !wasDown && (down || ((key & 1) && !first));
    wasDown = down; first = false;
    if (!pressed && GetTickCount() - shownAt < 500) return;
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId()) return;
    if (!g_seen || !Readable(g_seen) || At(g_seen, 0) != g_seenTable) {     // the editor was closed
        g_seen = 0;
        if (g_terraform) { g_terraform = false; Log("editor closed: terraform off"); ShowMode(w); }
        return;
    }
    if (pressed) {
        g_terraform = !g_terraform;
        Log("F9: terraform %s", g_terraform ? "on" : "off");
        Sound(g_seen, g_terraform ? SOUND_ON : SOUND_OFF);
    }
    shownAt = GetTickCount();
    ShowMode(w);
}
static void CALLBACK OnTimer(HWND, UINT, UINT_PTR, DWORD) { Poll(); }

static void __cdecl OnMouse(DWORD editor) {
    static bool timer;
    g_seen = editor; g_seenTable = At(editor, 0);
    if (!timer) {
        timer = true;
        Log(SetTimer(NULL, 0, 15, OnTimer) ? "watching F9 with a timer" : "no timer, F9 only works while the mouse moves");
    }
    Poll();
}

__declspec(naked) static void MouseStub() {
    __asm { pushfd
            pushad
            push ecx
            call OnMouse
            add esp, 4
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

// TMLoader appears to inject DLLs through an import of export number 1 (as Microsoft Detours does).
// Without this export Windows refuses to start the game. TMUnlimiter also exports exactly one function, as number 1.
#pragma comment(linker, "/EXPORT:EditorPlusExport=_EditorPlusExport,@1")
extern "C" void __cdecl EditorPlusExport() {}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    DWORD n = GetModuleFileNameW(inst, g_log, MAX_PATH);
    if (!n || n >= MAX_PATH - 4) return TRUE;
    wcscpy(wcsrchr(g_log, L'.'), L".log");
    g_shift = (DWORD)GetModuleHandleW(NULL) - 0x400000;
    g_mouseFn = MOUSE_FN + g_shift;
    Log("Editor Plus 0.2.6 loaded, exe=%p unlimiter=%p", GetModuleHandleW(NULL), GetModuleHandleW(L"TMUnlimiter.dll"));
    bool ok = Matches(CATALOG + SLOT_MOUSE, MOUSE_FN);
    ok = Matches(CATALOG + SLOT_PLACE, PlaceArea_AT) && ok;
    for (auto& e : EXPECTED)
        if (!Readable(e.at + g_shift) || memcmp((void*)(e.at + g_shift), e.code, 8)) { Log("code at %lX differs", e.at); ok = false; }
    if (!ok || !BuildTable()) { Log("game does not match, doing nothing"); return TRUE; }
    AddVectoredExceptionHandler(0, OnException);
    ok = Swap(CATALOG + SLOT_PLACE, PlaceStub) && Swap(CATALOG + SLOT_MOUSE, MouseStub);
    Log(ok ? "ready, F9 turns terraform mode on and off" : "only partly active");
    return TRUE;
}
