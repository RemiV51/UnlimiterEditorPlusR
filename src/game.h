// Access to the game: its functions, memory and sounds, and the log file.
// All addresses are for load address 400000 and shifted at run time.
// docs/research.md, which the comments refer to, are working notes that are not part of the repository.
#pragma once
#include "compat.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#endif

static DWORD g_shift;                                // where the game is, minus 400000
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

// Fields of the game's objects that are used in many places. See docs/research.md for the rest.
static DWORD& MapOf(DWORD editor) { return At(editor, 0x20); }
static DWORD& OwnerOf(DWORD editor) { return At(editor, 0x1C); }
static DWORD& Collection(DWORD map) { return At(map, 0x90); }            // the block types of an environment
static DWORD& Held(DWORD map) { return At(map, 0x94); }                  // the block in hand, or 0
static DWORD& SizeX(DWORD map) { return At(map, 0xA8); }
static DWORD& SizeY(DWORD map) { return At(map, 0xAC); }
static DWORD& SizeZ(DWORD map) { return At(map, 0xB0); }
static DWORD& BlockCount(DWORD map) { return At(map, 0x54); }
static DWORD& BlockNo(DWORD map, DWORD i) { return At(At(map, 0x58), i * 4); }
// A placed block
static DWORD& InfoOf(DWORD block) { return At(block, 0x24); }            // its type
static DWORD& XOf(DWORD block) { return At(block, 0x48); }
static DWORD& YOf(DWORD block) { return At(block, 0x4C); }
static DWORD& ZOf(DWORD block) { return At(block, 0x50); }
static DWORD& DirOf(DWORD block) { return At(block, 0x54); }             // 0 +z, 1 -x, 2 -z, 3 +x
static DWORD& FlagsOf(DWORD block) { return At(block, 0x60); }
static const DWORD SHAPE = 0x3F, ANY_VARIANT = 0xFC0, GROUND_VERSION = 0x1000, PLACED_LAST = 0x10000;     // its flags
// Calls use(block, index) for every block of a track. `use` must not add or remove blocks.
template <class F> static void EachBlock(DWORD map, F use) {
    for (DWORD i = 0; i < BlockCount(map); i++) { DWORD b = BlockNo(map, i); if (b && InfoOf(b)) use(b, i); }
}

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
static DWORD NewObject(DWORD size) { return ((DWORD(__cdecl*)(DWORD))(NEW_AT + g_shift))(size); }
static void FreeObject(DWORD object) { ((void(__cdecl*)(DWORD))(FREE_AT + g_shift))(object); }
static Text NoText() { Text t = { 0, At(EMPTY_TEXT + g_shift, 0) }; return t; }

// Before anything is changed, the start of every function that is used is compared with what it should be
static bool Readable(DWORD a) {
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery((void*)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}
struct Code { DWORD at; BYTE code[8]; };
struct Handler { DWORD at, handler; };               // starts with push -1 / push handler; the handler's address is different in each
template <int N> static bool SameCode(const char* part, const Code (&list)[N]) {
    bool same = true;
    for (auto& e : list) if (!Readable(e.at + g_shift) || memcmp((void*)(e.at + g_shift), e.code, 8)) { Log("%s: code at %lX differs", part, e.at); same = false; }
    return same;
}
template <int N> static bool SameHandlers(const char* part, const Handler (&list)[N]) {
    bool same = true;
    for (auto& h : list) {
        DWORD a = h.at + g_shift;
        if (Readable(a) && *(WORD*)a == 0xFF6A && *(BYTE*)(a + 2) == 0x68 && *(DWORD*)(a + 3) == h.handler + g_shift) continue;
        Log("%s: code at %lX differs", part, h.at); same = false;
    }
    return same;
}

static const Code EXPECTED[] = {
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

static const int SOUND_ON = 0x15, SOUND_OFF = 0x14, SOUND_REFUSED = 0x17;  // the editor's place, other and error sounds
static void Sound(DWORD editor, int sound) {
    if (OwnerOf(editor)) EditorSound_F()(OwnerOf(editor), sound, -1);
}
