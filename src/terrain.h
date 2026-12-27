// Terraform mode: a finished terrain drag is placed by the game's own terrain code (filled area, ground level)
// instead of TMUnlimiter's border-only version. Preview, sound and undo stay with the normal editor.
#pragma once
#include "host.h"

static const DWORD TERRAIN = 0xB3CBF4;               // method table of the game's terrain editor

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
    TRACE("collection=0x%08lX, zone=0x%08lX, parent=0x%08lX, depth=%lu", coll, zone, parent, depth);
    if (depth > 16) return 0;
    for (DWORD p = parent; p; p = At(p, 4)) if (At(p, 0) == zone) return 0;
    DWORD node = NewObject(0x28);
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
    bool Push(DWORD id, BYTE h) { TRACE("this=%p, terrainId=0x%08lX, height=%u, chainLength=%lu", this, id, (unsigned)h, n); if (n >= 16) return false; ids[n] = id; heights[n++] = h; return true; }
    bool Top(DWORD id, DWORD h) const { TRACE("this=%p, terrainId=0x%08lX, height=%lu, chainLength=%lu", this, id, h, n); return n && ids[n - 1] == id && heights[n - 1] == h; }
    DWORD Common(const Chain& o) const { TRACE("this=%p, other=%p, chainLengths=%lu/%lu", this, &o, n, o.n); DWORD k = 0; while (k < n && k < o.n && ids[k] == o.ids[k] && heights[k] == o.heights[k]) k++; return k; }
};

static struct Columns {
    DWORD map, coll, sizeX, sizeZ, count;
    DWORD *types; BYTE* heights;                     // the track's own arrays
    DWORD *oldTypes, *keepTypes, *hidden; BYTE *oldHeights, *keepHeights, *placed, *bad;
    bool ownHistory; DWORD ownTree;
    Chain* chains; DWORD steps[64][3], stepCount;    // step: lower terrain, upper terrain, height

    Coord At0(DWORD i) { TRACE("this=%p, columnIndex=%lu, mapWidth=%lu", this, i, sizeZ); Coord c = { i / sizeZ, 0, i % sizeZ }; return c; }

    // Replacing a tile, the game asks for the terrain type of the block that is there. Custom blocks have none, so for
    // this one operation they look like plain ground, which the game leaves alone. Inside the drag they look one step
    // too high (Expose), so that they are always replaced.
    void Hide(DWORD i, DWORD block, DWORD info, DWORD y) {
        TRACE("this=%p, columnIndex=%lu, block=0x%08lX, blockInfo=0x%08lX, height=%lu", this, i, block, info, y);
        DWORD* h = hidden + i * 5;
        h[0] = block; h[1] = InfoOf(block); h[2] = YOf(block); h[3] = DirOf(block); h[4] = FlagsOf(block);
        InfoOf(block) = info; YOf(block) = y;
    }
    void Expose(Coord a, Coord b) {
        TRACE("this=%p, start=(%lu,%lu,%lu), end=(%lu,%lu,%lu)", this, a.x, a.y, a.z, b.x, b.y, b.z);
        for (DWORD x = a.x; x <= b.x; x++)
            for (DWORD z = a.z; z <= b.z; z++) {
                DWORD i = x * sizeZ + z;
                if (hidden[i * 5]) YOf(hidden[i * 5]) = heights[i] + 1;
            }
    }
    void Unhide(DWORD block) {                       // one block that is about to be removed, or 0 for all
        TRACE("this=%p, block=0x%08lX", this, block);
        for (DWORD i = 0; i < count; i++) {
            DWORD* h = hidden + i * 5;
            if (!bad[i] || !h[0] || (block && h[0] != block)) continue;
            InfoOf(h[0]) = h[1]; YOf(h[0]) = h[2]; DirOf(h[0]) = h[3]; FlagsOf(h[0]) = h[4]; h[0] = 0;
        }
    }

    // A hill edge only has height where it belongs to a filled 2x2 square. Without one the game uses flat pieces, so
    // repainting an outline made with TMUnlimiter (walls and corners around nothing) would flatten all of it.
    // Such edges count as the terrain below them: replaced where the drag needs the place, otherwise left alone.
    DWORD HideHandMade() {
        TRACE("this=%p, map=0x%08lX, columns=%lu", this, map, count);
        const DWORD FLAT = 1 << 4 | 1 << 8 | 1 << 10 | 1 << 11 | 1 << 12 | 1 << 13;
        DWORD* lower = (DWORD*)calloc(count, 4); DWORD n = 0;
        if (!lower) return 0;
        for (DWORD i = 0; i < count; i++) {
            if (bad[i]) continue;
            DWORD b = BlockAt_F()(map, At0(i)), z = ZoneOfBlock_F()(coll, InfoOf(b)), shape = FlagsOf(b) & SHAPE;
            if (At(z, 0x1C) != 1 || (shape < 32 && FLAT >> shape & 1)) continue;
            bool filled = false; int x = i / sizeZ, y = i % sizeZ;
            for (int k = 0; k < 4 && !filled; k++) {
                int a = x + (k & 1 ? 1 : -1), c = y + (k & 2 ? 1 : -1);
                if (a < 0 || c < 0 || a >= (int)sizeX || c >= (int)sizeZ) continue;
                BYTE h = keepHeights[i];
                filled = keepHeights[a * sizeZ + y] >= h && keepHeights[x * sizeZ + c] >= h && keepHeights[a * sizeZ + c] >= h;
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
        TRACE("this=%p, fromTerrain=0x%08lX at %d, toTerrain=0x%08lX at %d", this, a, h, b, y);
        for (DWORD k = 0; k < stepCount; k++) if (steps[k][0] == a && steps[k][1] == b && h + (int)steps[k][2] == y) return true;
        return false;
    }
    // Column i next to one with a known chain: on the same storey, one up, one down, or up from the same terrain below
    bool Join(DWORD i, const Chain& a) {
        TRACE("this=%p, columnIndex=%lu, sourceChain=%p", this, i, &a);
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
        TRACE("this=%p, columnIndex=%lu, callback=<callable>", this, i);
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
        TRACE("this=%p, baseTerrainId=0x%08lX, groundHeight=%lu, columns=%lu", this, baseId, ground, count);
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
        for (DWORD i = 0; i < count; i++) {
            if (!bad[i]) continue;
            keepTypes[i] = chains[i].ids[chains[i].n - 1]; keepHeights[i] = chains[i].heights[chains[i].n - 1];
        }
        if (loose || lowered) Log("columns: %lu not connected to the ground at height %lu, %lu too high for their neighbours", loose, ground, lowered);
        return true;
    }

    bool Begin(DWORD m) {
        TRACE("this=%p, map=0x%08lX", this, m);
        memset(this, 0, sizeof *this);
        map = m; coll = Collection(m); sizeX = SizeX(m); sizeZ = SizeZ(m); count = sizeX * sizeZ;
        if (!count || At(m, 0x3C) != count || At(m, 0x44) != count) {
            Log("columns: %lu expected, arrays hold %lu and %lu", count, At(m, 0x3C), At(m, 0x44));
            return false;
        }
        types = (DWORD*)At(m, 0x40); heights = (BYTE*)At(m, 0x48);
        oldTypes = (DWORD*)malloc(count * 4); keepTypes = (DWORD*)malloc(count * 4); hidden = (DWORD*)calloc(count, 20);
        oldHeights = (BYTE*)malloc(count); keepHeights = (BYTE*)malloc(count); chains = (Chain*)calloc(count, sizeof(Chain));
        placed = (BYTE*)calloc(count, 1); bad = (BYTE*)calloc(count, 1);
        if (!oldTypes || !keepTypes || !keepHeights || !oldHeights || !placed || !bad || !hidden || !chains) { Free(); return false; }
        memcpy(oldTypes, types, count * 4); memcpy(oldHeights, heights, count);
        DWORD base = At(coll, 0x38), ground = 0, seen[256] = { 0 };
        DWORD noBlock = 0, noZone = 0, noType = 0, borders = 0;
        for (DWORD i = 0; i < count; i++) {
            DWORD b = BlockAt_F()(map, At0(i));
            DWORD z = b ? ZoneOfBlock_F()(coll, InfoOf(b)) : 0;
            if (!b) noBlock++;
            else if (!z) { noZone++; bad[i] = 1; }
            else if (At(z, 0x1C) == 1 && !ZoneById_F()(coll, &At(z, 0x38))) { noType++; bad[i] = 1; }
            else {
                borders += At(z, 0x1C) == 1;
                keepTypes[i] = At(z, 0x14); keepHeights[i] = (BYTE)YOf(b);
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
        for (DWORD i = 0; i < count; i++)
            if (bad[i]) Hide(i, BlockAt_F()(map, At0(i)), At(ZoneById_F()(coll, &keepTypes[i]), 0x30), keepHeights[i]);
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
                DWORD e = NewObject(0x18);
                memset((void*)e, 0, 0x18);
                At(At(map, 0x50), i * 4) = e;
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
            InfoOf(block) = piece[0]; DirOf(block) = piece[4]; FlagsOf(block) = (FlagsOf(block) & ~SHAPE) | (piece[5] & SHAPE);
            if (piece[0]) Release_F()(piece[0]);
            FreeObject((DWORD)piece);
        }
        return true;
    }
    // TMUnlimiter updates the arrays its own way whenever a terrain block changes. The terrain code must not see that.
    void Keep() { TRACE("this=%p, columns=%lu", this, count); memcpy(keepTypes, types, count * 4); memcpy(keepHeights, heights, count); }
    void PutBack() { TRACE("this=%p, columns=%lu", this, count); memcpy(types, keepTypes, count * 4); memcpy(heights, keepHeights, count); }
    // What TMUnlimiter wrote for a column it just placed is what it gets back at the end
    void Placed(Coord c) {
        TRACE("this=%p, position=(%lu,%lu,%lu)", this, c.x, c.y, c.z);
        if (c.x >= sizeX || c.z >= sizeZ) return;
        DWORD i = c.x * sizeZ + c.z;
        placed[i] = 1; oldTypes[i] = types[i]; oldHeights[i] = heights[i];
    }

    DWORD RestoreTypes() {
        TRACE("this=%p, columns=%lu", this, count);
        Unhide(0);
        DWORD changed = 0;
        for (DWORD i = 0; i < count; i++) changed += placed[i];
        memcpy(types, oldTypes, count * 4); memcpy(heights, oldHeights, count);
        return changed;
    }
    // After a failure: the terrain types go back to TMUnlimiter's form, the unfinished list is dropped without freeing it
    void Abandon() {
        TRACE("this=%p, map=0x%08lX", this, map);
        RestoreTypes();
        if (ownHistory) At(map, 0x4C) = At(map, 0x50) = 0;
        if (ownTree) At(coll, 0x40) = 0;
    }
    DWORD End() {
        TRACE("this=%p, map=0x%08lX", this, map);
        DWORD changed = RestoreTypes();
        if (ownHistory) FreeHistory_F()(map + 0x4C);
        if (ownTree) { At(coll, 0x40) = 0; NodeFree_F()(ownTree); FreeObject(ownTree); }
        Free();
        return changed;
    }
    void Free() {
        TRACE("this=%p", this);
        free(oldTypes); free(keepTypes); free(hidden); free(oldHeights); free(keepHeights); free(placed); free(bad); free(chains);
        oldTypes = keepTypes = hidden = NULL; oldHeights = keepHeights = placed = bad = NULL; chains = NULL;
    }
} g_columns;

static const DWORD SLOT_ADD = 0x110, SLOT_REMOVE = 0x118;
static int __fastcall AddBlock(DWORD self, DWORD edx, DWORD info, DWORD a, Coord c, DWORD dir, DWORD variant, DWORD d, DWORD e, DWORD f, DWORD g) {
    TRACE("self=0x%08lX, edx=0x%08lX, blockInfo=0x%08lX, argA=0x%08lX, position=(%lu,%lu,%lu), direction=%lu, variant=%lu, extras=(0x%08lX,0x%08lX,0x%08lX,0x%08lX)",
        self, edx, info, a, c.x, c.y, c.z, dir, variant, d, e, f, g);
    typedef int(__thiscall* F)(DWORD, DWORD, DWORD, Coord, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
    g_columns.Keep();
    int result = ((F)At(TERRAIN + g_shift, SLOT_ADD))(g_editor, info, a, c, dir, variant, d, e, f, g);
    g_columns.Placed(c);
    g_columns.PutBack();
    return result;
}
static int __fastcall RemoveBlock(DWORD self, DWORD edx, DWORD block, DWORD a, DWORD b) {
    TRACE("self=0x%08lX, edx=0x%08lX, block=0x%08lX, argA=0x%08lX, argB=0x%08lX", self, edx, block, a, b);
    typedef int(__thiscall* F)(DWORD, DWORD, DWORD, DWORD);
    g_columns.Unhide(block);
    g_columns.Keep();
    int result = ((F)At(TERRAIN + g_shift, SLOT_REMOVE))(g_editor, block, a, b);
    g_columns.PutBack();
    return result;
}

static bool BuildTable() {
    TRACE("");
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
    TRACE("terrainList=0x%08lX", g_tool.list);
    if (!g_tool.list) return;
    FreeBytes_F()(g_tool.list + 0xC);
    FreeIds_F()(g_tool.list);
    FreeObject(g_tool.list);
    g_tool.list = 0;
}

// TMUnlimiter shows its own wrapper blocks for terrain. They keep the terrain type at +138, in all versions looked at.
static DWORD ZoneOf(DWORD coll, DWORD block) {
    TRACE("collection=0x%08lX, block=0x%08lX", coll, block);
    for (int i = 0; i < 4 && IsHostClass(block, "CGameCtnBlockInfoTemporaryMock"); i++) block = At(block, 0x130);
    if (!block) return 0;
    if (IsHostClass(block, "CGameCtnBlockInfoLandscapeHighMock") || IsHostClass(block, "CGameCtnBlockInfoLandscapeFlatMock")) {
        // TMUnlimiter's own copy of the terrain type. The block field of flat ones is empty, so use the game's type by id.
        DWORD copy = At(block, 0x138); if (!copy || !Readable(copy)) return 0;
        DWORD own = ZoneById_F()(coll, &At(copy, 0x14));
        return own ? own : copy;
    }
    return ZoneOfBlock_F()(coll, block);
}

static bool g_strict;                                // for tests: decide like the vanilla tool

// Applies the terrain to one rectangle. The game takes the old terrain from the start tile, so a rectangle that does
// not contain the drag's start gets a copy of that tile's values in its corner first. They are overwritten at once.
typedef Chain StartTile;
static bool ReadStart(Coord c, StartTile* t) { TRACE("position=(%lu,%lu,%lu), output=%p", c.x, c.y, c.z, t); *t = g_columns.chains[c.x * g_columns.sizeZ + c.z]; return t->n != 0; }

// What the drag puts everywhere, from the start tile. Same steps as the beginning of ApplyArea.
static bool Target(DWORD zone, Coord s, Chain* t) {
    TRACE("zone=0x%08lX, start=(%lu,%lu,%lu), targetOut=%p", zone, s.x, s.y, s.z, t);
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
    TRACE("block=0x%08lX, position=(%lu,%lu,%lu), targetChain=%p, errorOut=%p", block, c.x, c.y, c.z, &target, err);
    bool fits = CheckTile_F()(&g_tool, block, c, 0, err) != 0;
    if (fits) g_columns.Around(c.x * g_columns.sizeZ + c.z, [&](DWORD k) { fits = fits && target.Common(g_columns.chains[k]) + 1 >= target.n; });
    return fits;
}
static void ApplyRect(DWORD block, const StartTile* t, Coord a, Coord b) {
    TRACE("block=0x%08lX, sourceChain=%p, start=(%lu,%lu,%lu), end=(%lu,%lu,%lu)", block, t, a.x, a.y, a.z, b.x, b.y, b.z);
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
// Applies the terrain to the tiles marked in `ok`, in rectangles as big as possible. Clears the marks.
static void ApplyAllowed(DWORD block, const StartTile* start, BYTE* ok, DWORD x0, DWORD z0, DWORD x1, DWORD z1, DWORD y) {
    TRACE("block=0x%08lX, sourceChain=%p, allowed=%p, bounds=(%lu,%lu)-(%lu,%lu), height=%lu", block, start, ok, x0, z0, x1, z1, y);
    const DWORD w = z1 - z0 + 1;
    for (DWORD x = x0; x <= x1; x++)
        for (DWORD z = z0; z <= z1; z++) {
            if (!ok[(x - x0) * w + z - z0]) continue;
            DWORD ez = z, ex = x;
            while (ez < z1 && ok[(x - x0) * w + ez + 1 - z0]) ez++;
            for (bool full = true; full && ex < x1; ) {
                for (DWORD k = z; k <= ez; k++) full = full && ok[(ex + 1 - x0) * w + k - z0];
                if (full) ex++;
            }
            for (DWORD i = x; i <= ex; i++) memset(ok + (i - x0) * w + z - z0, 0, ez - z + 1);
            Coord a = { x, y, z }, b = { ex, y, ez };
            ApplyRect(block, start, a, b);
        }
}

static void Terraform(DWORD editor, DWORD zone) {
    TRACE("editor=0x%08lX, terrainZone=0x%08lX", editor, zone);
    DWORD map = MapOf(editor), coll = Collection(map), sizeX = SizeX(map), sizeZ = SizeZ(map);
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
    SAFE_TRY {
        begun = g_columns.Begin(map);
        if (!begun) { Log("terraform: refused, this track's terrain cannot be handled yet"); Sound(editor, SOUND_REFUSED); return; }
        ToGround_F()(&g_tool, &s);                   // after Begin: it goes by the corrected heights
        if (!s.y) { Log("terraform: no ground at %lu,%lu", s.x, s.z); begun = false; g_columns.End(); return; }
        e.y = s.y;
        g_tool.start = s;
        g_tool.end = e;
        g_tool.dragging = 1;
        Text err = NoText();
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
                ApplyAllowed(block, &start, ok, x0, z0, x1, z1, s.y);
            }
        }
        free(ok);
        FreeText_F()(&err);
        FreeList();
        begun = false;
        DWORD changed = g_columns.End();
        Log("terraform: done, %lu columns changed", changed);
    } SAFE_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        // Leaves the game running. The game works out a rectangle completely before it places anything, so what was
        // placed so far is whole. Memory of this operation is not freed, its state is unknown.
        Log("terraform: FAILED while %s, this drag was stopped", g_step);
        g_failures++;
        if (begun) g_columns.Abandon();
        Sound(editor, SOUND_REFUSED);
    }
}
