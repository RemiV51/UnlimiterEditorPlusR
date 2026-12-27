// Oversize mode: which blocks may stand outside the track's own size, and fading the icons of those that may not.
#pragma once
#include "panel.h"
#include <stddef.h>

// Oversize. TMUnlimiter lets the cursor go up to 256 x 256 x 256 on every track. Outside the track's own size its placing
// check (3F04EC80 in 2.0.9-rc.1) only accepts blocks without an air version, which the plain game loads too. That is oversize on.
// Off, the cursor stays inside, and blocks that skip the size check stay inside as a whole.
static bool g_oversize;
struct MouseEvent {                                                     // the parts used of what 4A80A0 hands over
    DWORD turned, moved, up, down, rotated, place, erase, pad[4];       // up, down: the height. rotated: a block was turned
    Coord old, now;                                                     // the cursor
    DWORD oldDir, dir;
};
static_assert(offsetof(MouseEvent, place) == 0x14 && offsetof(MouseEvent, now) == 0x38 && sizeof(MouseEvent) == 0x4C, "event layout");
static DWORD Inside(DWORD value, DWORD size, DWORD block) {
    TRACE("value=%lu, size=%lu, block=%lu", value, size, block);
    DWORD last = size > block ? size - block : 0;
    return (int)value < 0 ? 0 : min(value, last);
}
static DWORD Unwrap(DWORD block) { TRACE("block=0x%08lX", block); return block && IsKind(block, 0x3F013000) ? At(block, 0x130) : block; }   // TMUnlimiter's wrapper
static bool IsPlain(DWORD block) { TRACE("block=0x%08lX", block); return block && !IsKind(block, 0x3F014000) && !IsKind(block, 0x3F012000); }     // not one of TMUnlimiter's own kinds
// The block info if this block may stand outside the track's own size, else 0
static DWORD FitsOutside(DWORD block) {
    TRACE("block=0x%08lX", block);
    block = Unwrap(block);
    if (!IsPlain(block)) return 0;                                      // its own kinds, always checked
    return At(block, 0x7C) > 1 && At(block, 0xEC) && !At(block, 0xF4) ? block : 0;        // not terrain, ground parts, no air parts
}
static void KeepInside(DWORD editor, MouseEvent* e) {
    TRACE("editor=0x%08lX, event=%p, old=(%lu,%lu,%lu), now=(%lu,%lu,%lu), direction=%lu",
        editor, e, e->old.x, e->old.y, e->old.z, e->now.x, e->now.y, e->now.z, e->dir);
    DWORD map = MapOf(editor), block = FitsOutside(Held(map)), w = 1, h = 1, d = 1;
    if (block) {
        bool side = (e->dir & 1) != 0;
        w = max(1ul, At(block, side ? 0x60 : 0x58));
        h = max(1ul, At(block, 0x5C));
        d = max(1ul, At(block, side ? 0x58 : 0x60));
    }
    Coord c = { Inside(e->now.x, SizeX(map), w), Inside(e->now.y, SizeY(map), h), Inside(e->now.z, SizeZ(map), d) };
    if (!memcmp(&c, &e->now, sizeof c)) return;
    e->now = c;
    // Never clear `moved`: the game sets it for every mouse event, and 477A50 only sees a button go up or down with it.
    // Without it, a drag that ended beyond the edge stayed open for good.
    if (!e->turned && memcmp(&c, &e->old, sizeof c)) e->moved = 1;
}

static bool CursorOutside(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    DWORD cursor = At(editor, 0xBC), map = MapOf(editor);
    return cursor && (At(cursor, 0x14) >= SizeX(map) || At(cursor, 0x18) >= SizeY(map) || At(cursor, 0x1C) >= SizeZ(map));
}
// Which blocks fit. The block list holds "articles": a name, an icon and the file of the block. The block itself is loaded when it
// is first picked, and only it knows its versions. So load them all, a few milliseconds per frame, and remember the answers.
struct Known { DWORD article, ground, air, kind; int fits; };           // fits: 1 yes, -1 no, 0 not known because it did not load
static Known g_known[8192];                                             // looked up by address; the list has at most some 1000 blocks
static DWORD g_todo[4096], g_todoCount, g_todoNext;
static bool g_learning;
static Known* Lookup(DWORD article) {                                   // its place, or the free place for it
    TRACE("article=0x%08lX", article);
    DWORD i = article >> 4 & 8191;
    for (int n = 0; n < 8192; n++, i = i + 1 & 8191) if (!g_known[i].article || g_known[i].article == article) return &g_known[i];
    return NULL;
}
static int Fits(DWORD article) { TRACE("article=0x%08lX", article); Known* k = Lookup(article); return k && k->article ? k->fits : 0; }
static const DWORD BLOCK_INFO = 0x304E000;                               // CGameCtnBlockInfo, the class of every block
static void Learn(DWORD article) {
    TRACE("article=0x%08lX", article);
    Known* k = Lookup(article);
    if (!k || k->article) return;
    DWORD block = Unwrap(BlockOf_F()(article, 0));
    Known now = { article };
    if (block) {
        bool own = !IsPlain(block);
        bool real = !own && IsKind(block, BLOCK_INFO);
        if (real) { now.kind = At(block, 0x7C); now.ground = At(block, 0xEC); now.air = At(block, 0xF4); }
        if (own || real) now.fits = FitsOutside(block) ? 1 : -1;
    }
    *k = now;
}
static void ForgetBlocks() {                                            // the editor was closed
    TRACE("");
    memset(g_known, 0, sizeof g_known);
    g_todoCount = g_todoNext = 0; g_learning = false;
}
// A folder has a list of entries (+1C); an entry is an article (+18) or another folder (+14)
static void Collect(DWORD folder, int depth) {
    TRACE("folder=0x%08lX, depth=%d", folder, depth);
    for (DWORD i = 0; folder && depth < 8 && i < At(folder, 0x1C); i++) {
        DWORD entry = At(At(folder, 0x20), i * 4), article = entry ? At(entry, 0x18) : 0;
        if (!article) { if (entry) Collect(At(entry, 0x14), depth + 1); }
        else if (g_todoCount < 4096) g_todo[g_todoCount++] = article;
    }
}
#ifdef DEVELOPER                                     // the full list, to check it against a track
static const char* Name(DWORD id) { TRACE("id=0x%08lX", id); const char* n = NameOf_F()((DWORD*)id); return n ? n : "-"; }
static int __cdecl ByName(const void* a, const void* b) {
    TRACE("left=%p, right=%p", a, b);
    DWORD x = *(DWORD*)a, y = *(DWORD*)b; int c = strcmp(Name(x + 0x18), Name(y + 0x18));
    return c ? c : (x > y) - (x < y);                                   // the same block twice ends up side by side
}
// All answers, in a text file next to the log, one for each environment
static void WriteList() {
    TRACE("");
    if (!g_todoCount) return;
    static const char* const TITLE[3] = { "Could not be loaded, never faded", "Allowed outside the normal area (ground version only)", "Not allowed outside, faded there" };
    qsort(g_todo, g_todoCount, 4, ByName);
    int count[3] = { 0 };
    for (int pass = 0; pass < 2; pass++) {
        static FILE* f; static wchar_t path[MAX_PATH + 80];
        if (pass) {
            wcscpy(path, g_log); wchar_t* end = wcsrchr(path, L'.'); if (!end) return;
            wcscpy(end, L"-blocks-"); end += wcslen(end);
            const char* env = Name(g_todo[g_todoCount / 2] + 0x18);     // block names start with the environment: BayRoad
            for (int i = 0; i < 40 && isalpha((BYTE)env[i]) && (!i || islower((BYTE)env[i])); i++) *end++ = env[i];
            wcscpy(end, L".txt");
            f = _wfopen(path, L"w"); if (!f) { Log("oversize: cannot write the block list"); return; }
        }
        for (int t = 1; t >= -1; t--) {                                 // allowed, not loaded, not allowed
            if (pass) fprintf(f, "%s: %d\n", TITLE[t < 0 ? 2 : t], count[t + 1]);
            for (DWORD i = 0; i < g_todoCount; i++) {
                Known* k = Lookup(g_todo[i]);
                if (!k || !k->article || k->fits != t || i && g_todo[i] == g_todo[i - 1]) continue;
                if (!pass) { count[t + 1]++; continue; }
                fprintf(f, "  %-48s ground parts %-3lu air parts %-3lu type %lu\n", Name(g_todo[i] + 0x18), k->ground, k->air, k->kind);
            }
            if (pass) fputc('\n', f);
        }
        if (!pass) continue;
        fclose(f); const wchar_t* name = wcsrchr(path, L'\\');
        Log("oversize: %d blocks allowed outside, %d not, %d could not be loaded; list written to %ls", count[2], count[0], count[1], name ? name + 1 : path);
    }
}
#endif
static DWORD FreeMemory() {                                             // MB the game can still use
    TRACE("");
    MEMORYSTATUSEX m = { sizeof m }; GlobalMemoryStatusEx(&m);
    return (DWORD)(m.ullAvailVirtual >> 20);
}
static DWORD SlotArticle(DWORD ui, DWORD k) {
    TRACE("ui=0x%08lX, slotIndex=%lu", ui, k);
    DWORD slot = At(ui, 0x38) && k < At(ui, 0x68) ? At(At(ui, 0x6C), k * 4) : 0, entry = slot ? At(slot, 0) : 0;
    return entry ? At(entry, 0x18) : 0;
}
static void LearnSome(DWORD ui, bool start) {                           // called every frame while oversize is on
    TRACE("ui=0x%08lX, start=%d", ui, start);
    static DWORD ticks, spent, before;
    if (start) {
        g_todoCount = g_todoNext = 0; g_learning = true; spent = 0; ticks = GetTickCount(); before = FreeMemory();
        for (DWORD i = 0; i < At(ui, 0x4C); i++) Collect(At(At(ui, 0x50), i * 4), 0);
        Log("oversize: checking %lu blocks, %lu MB free", g_todoCount, before);
    }
    for (DWORD k = 0; k < 9; k++) { DWORD article = SlotArticle(ui, k); if (article) Learn(article); }     // what is on screen first
    if (!g_learning) return;
    if (FreeMemory() < 300) { g_learning = false; Log("oversize: memory is low, stopped checking at block %lu", g_todoNext); return; }
    LARGE_INTEGER a, b, hz; QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&a);
    do {
        if (g_todoNext == g_todoCount) { g_learning = false; break; }
        Learn(g_todo[g_todoNext++]);
        QueryPerformanceCounter(&b);
    } while ((b.QuadPart - a.QuadPart) * 1000 < hz.QuadPart * 5);
    QueryPerformanceCounter(&b); spent += (DWORD)((b.QuadPart - a.QuadPart) * 1000000 / hz.QuadPart);
    if (g_learning) return;
    Log("oversize: checked %lu blocks in %lu ms (%lu ms of work), %lu MB free", g_todoCount, GetTickCount() - ticks, spent / 1000, FreeMemory());
#ifdef DEVELOPER
    WriteList();
#endif
}

// 1: something in the folder fits outside, -1: nothing does, 0: not known yet
static int FolderFits(DWORD folder, int depth) {
    TRACE("folder=0x%08lX, depth=%d", folder, depth);
    int all = -1;
    for (DWORD i = 0; folder && depth < 8 && i < At(folder, 0x1C); i++) {
        DWORD entry = At(At(folder, 0x20), i * 4), article = entry ? At(entry, 0x18) : 0;
        int fits = article ? Fits(article) : entry ? FolderFits(At(entry, 0x14), depth + 1) : -1;
        if (fits > 0) return 1;
        if (!fits) all = 0;
    }
    return all;
}
// Slot k holds a block that does not fit outside, or a folder without a single one that does
static bool WrongSlot(DWORD ui, DWORD k) {
    TRACE("ui=0x%08lX, slotIndex=%lu", ui, k);
    DWORD slot = k < At(ui, 0x68) ? At(At(ui, 0x6C), k * 4) : 0, entry = slot ? At(slot, 0) : 0;
    if (!entry) return false;                                           // empty
    if (!At(ui, 0x38)) {                                                // the top level: the slot only knows the folder's first entry
        DWORD i = At(ui, 0x48) * 9 + k;
        return i < At(ui, 0x4C) && FolderFits(At(At(ui, 0x50), i * 4), 0) < 0;
    }
    DWORD article = At(entry, 0x18);
    return (article ? Fits(article) : FolderFits(At(entry, 0x14), 0)) < 0;
}
// Fades the picture of a slot, through its material. Every icon has a material of its own (69A800). TMUnlimiter makes new icons
// whenever the page changes, so this looks at the real one each time. Folders show the icon of a block too.
static const float FADED = 0.4f;
static DWORD IconMaterial(DWORD ui, DWORD k) {
    TRACE("ui=0x%08lX, slotIndex=%lu", ui, k);
    DWORD slot = k < At(ui, 0x68) ? At(At(ui, 0x6C), k * 4) : 0, control = slot ? At(slot, 8) : 0, icon = control ? At(control, 0x158) : 0;
    if (!icon || At(icon, 0) != 0xB5DBBC + g_shift || !At(icon, 0x18)) return 0;
    DWORD material = At(At(icon, 0x1C), 0);                             // picture 0; there is only one more, for disabled
    return material && At(material, 0) == 0xBAF1BC + g_shift ? material : 0;
}
static bool SetFade(DWORD ui, DWORD k, bool faded) {
    TRACE("ui=0x%08lX, slotIndex=%lu, faded=%d", ui, k, faded);
    DWORD material = IconMaterial(ui, k); float want = faded ? FADED : 1.f;
    if (!material) return false;
    if (Float(material, 0x50) == want) return true;
    const float color[4] = { Float(material, 0x44), Float(material, 0x48), Float(material, 0x4C), want };
    SetColor_F()(material, 0, color);
    Call(At(At(At(ui, 0x6C), k * 4), 8), 0x1A8);
    return true;
}
static void UpdateIcons(DWORD editor, DWORD ui) {
    TRACE("editor=0x%08lX, ui=0x%08lX", editor, ui);
    static int was = -1; static bool on;
    if (g_oversize) LearnSome(ui, !on);
    on = g_oversize;
    bool outside = g_oversize && CursorOutside(editor); int n = 0, missed = 0;
    for (int k = 0; k < 9; k++) {
        bool wrong = outside && WrongSlot(ui, k), done = SetFade(ui, k, wrong);
        n += wrong; missed += wrong && !done;
    }
#ifdef DEVELOPER
    int now = outside ? n + missed * 10 : -1;
    if (now == was) return;
    was = now;
    Log("oversize: cursor %s, %d icons faded, %d could not be", outside ? "outside" : "inside", n - missed, missed);
#else
    if (missed && was < 0) { was = missed; Log("oversize: %d of %d icons could not be faded", missed, n); }
#endif
}

// The oversize button. Only Vanilla tracks need the mode: a TMUnlimiter track can be given any size, so there it is greyed and off.
static void UpdateOversize(DWORD editor, DWORD version) {
    TRACE("editor=0x%08lX, trackVersion=%lu", editor, version);
    static DWORD last = ~0ul;
    DWORD map = MapOf(editor); bool clicked = g_sizeClicked, dimClicked = g_sizeDimClicked, was = g_oversize;
    g_sizeClicked = g_sizeDimClicked = false;
    if (version != last) { last = version; Log("track version %lu, oversize %s", version, version ? "not needed" : "available"); }
    if (version) g_oversize = false; else if (clicked) g_oversize = !g_oversize;
    if (g_oversize != was) {
        Log("oversize %s, track %lu x %lu x %lu", g_oversize ? "on" : "off", SizeX(map), SizeY(map), SizeZ(map));
        Sound(editor, g_oversize ? SOUND_ON : SOUND_OFF);
    } else if (version && (clicked || dimClicked)) Sound(editor, SOUND_REFUSED);
    Show(g_size, !version); Show(g_sizeDim, version != 0);
    ShowOn(g_size, g_oversize);
}
