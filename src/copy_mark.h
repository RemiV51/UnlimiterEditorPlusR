// Copy mode, part 3: coloured tiles. Blue is the editor's own highlight, the one of a terrain drag (editor +3FC, scene node +400).
// Red is a second one, made the same way (4A15FA, 4776C0).
#pragma once
#include "copy_paste.h"

static DWORD g_red, g_redNode;
static bool g_blueOn, g_redOn;
static DWORD BlueMark(DWORD editor) { TRACE("editor=0x%08lX", editor); return At(editor, 0x3FC); }
static DWORD BlueNode(DWORD editor) { TRACE("editor=0x%08lX", editor); return At(editor, 0x400); }
static void ShowNode(DWORD node, bool show) { TRACE("node=0x%08lX, visible=%d", node, show); Call(node, show ? 0x100 : 0x104); }

static void MakeRed(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    typedef void(__thiscall* Use)(DWORD, DWORD); typedef void(__thiscall* Move)(DWORD, const float*, DWORD); typedef void(__thiscall* Put)(DWORD, DWORD, const float*);
    g_copyStep = "making the red highlight";
    // Rotation, place, and a pointer or 0 that the scene reads as a 13th value (47775D). dev3 crashed without it.
    float place[13] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1.1f, 0, 0 };
    DWORD mark = MarkInit_F()(NewObject(0x40)); MarkSetup_F()(mark);
    DWORD node = NodeInit3D_F()(NewObject(0x48)); AddRef_F()(node);
    SetLayout_F()(node, LayoutInit_F()(NewObject(0xAC)));
    NodeOptionA_F()(At(node, 0x28), 0); NodeOptionB_F()(At(node, 0x28), 0);
    ShowNode(node, false);
    DWORD visual = Visual_F()(node); Use use = (Use)At(At(visual, 0), 0x88);
    use(visual, At(mark, 0x14)); use(visual, At(mark, 0x18));
    VisualMode_F()(visual, 1); VisualPlace_F()(visual, place);
    DWORD scene = At(At(editor, 0x14), 0x14); place[10] = place[11] = 1;
    ((Put)At(At(scene, 0), 0x78))(scene, node, place); ((Move)At(At(node, 0), 0x88))(node, place, 0);
    g_red = mark; g_redNode = node;
}
static void DropRed() {                                                 // only while the editor is open
    TRACE("");
    if (g_redNode) { ShowNode(g_redNode, false); NodeRemove_F()(g_redNode); Release_F()(g_redNode); }
    Destroy(g_red, 4); g_red = g_redNode = 0; g_redOn = false;
}

// Colours the cells that are `state`. The builder wants a box of cells from 0,0,0 and draws the faces between coloured and other cells.
static bool ShowCells(DWORD mark, DWORD node, BYTE state, const float* color) {
    TRACE("mark=0x%08lX, node=0x%08lX, state=%u, color=%p", mark, node, (unsigned)state, color);
    static const int MANY = 8000;                                       // of more faces only the edges are drawn
    auto Is = [&](int x, int y, int z) { return OnGrid(x, z) && y >= 0 && y < STOREYS && g_cells[x][z][y] == state; };
    auto Open = [&](int x, int y, int z) {                              // in how many of the three directions a face is seen
        return (!Is(x - 1, y, z) || !Is(x + 1, y, z)) + (!Is(x, y - 1, z) || !Is(x, y + 1, z)) + (!Is(x, y, z - 1) || !Is(x, y, z + 1));
    };
    const Tile lo = g_cellsMin, hi = g_cellsMax;
    auto Each = [&](auto use) {
        for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) for (int y = lo.y; y <= hi.y; y++) if (Is(x, y, z)) use(x, y, z);
    };
    int faces = 0; Each([&](int x, int y, int z) { faces += Open(x, y, z); });
    DWORD size[3] = { (DWORD)hi.x + 1, (DWORD)hi.y + 1, (DWORD)hi.z + 1 }, count = size[0] * size[1] * size[2];
    DWORD* data = faces ? (DWORD*)calloc(count, 4) : NULL;
    if (data) {
        Each([&](int x, int y, int z) { if (faces <= MANY || Open(x, y, z) > 1) data[(x * size[1] + y) * size[2] + z] = 1; });
        DWORD cells[3] = { count, (DWORD)data, 0 };
        memcpy((void*)(mark + 0x30), color, 16);
        MarkBuild_F()(mark, cells, size);
        DWORD visual = Visual_F()(node); ((void(__thiscall*)(DWORD, DWORD))At(At(visual, 0), 0xBC))(visual, 0);
        free(data);
    }
    ShowNode(node, data != NULL);
    return data != NULL;
}
static void ShowStates(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    static const float BLUE[4] = { 0.05f, 0.05f, 0.17f, 1 }, RED[4] = { 0.30f, 0.04f, 0.03f, 1 };
    g_copyStep = "showing the tiles";
    if (BlueMark(editor) && BlueNode(editor)) g_blueOn = ShowCells(BlueMark(editor), BlueNode(editor), WILL, BLUE);
    if (g_red) g_redOn = ShowCells(g_red, g_redNode, SKIPPED, RED);
}
static void HideStates(DWORD editor) {
    TRACE("editor=0x%08lX", editor);
    if (g_blueOn && BlueNode(editor)) ShowNode(BlueNode(editor), false);
    if (g_redOn && g_redNode) ShowNode(g_redNode, false);
    g_blueOn = g_redOn = false;
}
