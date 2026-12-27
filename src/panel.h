// Our controls in TMUnlimiter's interface: the backdrop behind the block icons and three buttons left of the bulldozer.
// The backdrop: TMUnlimiter moves the icons into a frame of its own and leaves vanilla's
// backdrop behind, so clicks beside an icon reach the track. This adds one picture to that frame, behind the icons.
// A control under the mouse takes the click, and the editor then ignores it (4A80A0 asks 4D4450 first).
// See "Interface" in docs/research.md.
#pragma once
#include "game.h"

GAME(QuadInit,    0x76FBF0, DWORD, DWORD quad)                          // picture control
GAME(LayoutInit,  0x849190, DWORD, DWORD layout)
GAME(SetLayout,   0x7B2D40, void, DWORD control, DWORD layout)
GAME(IconInit,    0x7735D0, DWORD, DWORD icon)                          // up to 6 pictures, one per button state
GAME(BitmapInit,  0x844650, DWORD, DWORD bitmap)
GAME(BitmapSize,  0x846010, void, DWORD bitmap, const DWORD* size, DWORD channels, DWORD, DWORD, DWORD)
GAME(PixelAt,     0x84EC50, BYTE*, DWORD pixels, DWORD x, DWORD y)
GAME(SetIcon,     0x762F40, void, DWORD slot, DWORD control, DWORD icon, DWORD)
GAME(ClickInit,   0x9255C0, DWORD, DWORD click, DWORD context, void* fn)
GAME(AddRef,      0x923E60, int, DWORD object)
#ifdef DEVELOPER
GAME(NameOf,      0x935400, const char*, const DWORD* id)
#endif
GAME(BlockOf,     0x69A420, DWORD, DWORD article, DWORD onlyIfLoaded)   // the block behind an entry of the block list
GAME(SetColor,    0x8587F0, void, DWORD material, DWORD, const float* rgba)    // the game's own fades use it
static const DWORD UNFOCUS = 0x761980;                                  // cdecl (control): the mouse is no longer on it
static const DWORD FRAME = 0xB92B3C;                                    // method table of a frame

struct Box { float x, y, z, halfX, halfY, halfZ; };
static float& Float(DWORD obj, DWORD off) { TRACE("object=0x%08lX, offset=0x%lX", obj, off); return *(float*)(obj + off); }
typedef void(__thiscall* Method0)(DWORD);
static void Call(DWORD obj, DWORD slot) { TRACE("object=0x%08lX, methodOffset=0x%lX", obj, slot); ((Method0)At(At(obj, 0), slot))(obj); }

static const Handler PANEL_HANDLERS[] = {
    { 0x76FBF0, 0xAC6FB2 }, { 0x849190, 0xAD4CCD }, { 0x7B2D40, 0xACB98B }, { 0x7735D0, 0xAC7530 }, { 0x846010, 0xAD4B0B },
    { 0x9255C0, 0xAE30B8 }, { 0x69A420, 0xAB2190 },
};
static const Code PANEL_CODE[] = {
    { 0x844650, { 0x53, 0x56, 0x8B, 0xF1, 0xE8, 0x17, 0xC2, 0x02 } },
    { 0x84EC50, { 0x8B, 0x41, 0x18, 0x0F, 0xAF, 0x44, 0x24, 0x08 } },
    { 0x762F40, { 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10, 0x8B, 0xF1 } },
    { 0x923E60, { 0x83, 0x41, 0x04, 0x01, 0x8B, 0x41, 0x04, 0xC3 } },
    { 0x935400, { 0x8B, 0x01, 0x8B, 0xC8, 0x81, 0xE1, 0x00, 0x00 } },
    { 0x8587F0, { 0x33, 0xC0, 0x39, 0x44, 0x24, 0x04, 0x56, 0x8B } },
    { UNFOCUS, { 0x8B, 0x4C, 0x24, 0x04, 0x85, 0xC9, 0x74, 0x1D } },
};
static bool PanelGameMatches() { TRACE(""); return SameHandlers("panel", PANEL_HANDLERS) & SameCode("panel", PANEL_CODE); }      // before TMUnlimiter changes the game's code

// All places are pixels on a 1907x996 screenshot. The game stretches its interface over the whole window:
// x runs from 1 (left) to -1 (right), y from 0.75 (top) to -0.75 (bottom).
static const float SCREEN_W = 1907, SCREEN_H = 996;
static const float LEFT = 315, TOP = 807, RIGHT = 1517, BOTTOM = 922;    // the panel
static const float CELL_X = 415, CELL_W = 120, CELL_TOP = 820, CELL_BOTTOM = 921;
static const float DEPTH = 0.05f;                                       // behind the icons, which are at 0 and below
static int CellAt(float x, float y) {                                   // 0 to 8, or -1
    TRACE("x=%.3f, y=%.3f", x, y);
    if (y < CELL_TOP || y >= CELL_BOTTOM || x < CELL_X) return -1;
    int k = (int)((x - CELL_X) / CELL_W);
    return k < 9 ? k : -1;
}

// One rounded rectangle over the picture. Distance to its edge gives smooth borders.
static void Rounded(float* p, float x, float y, float x0, float y0, float x1, float y1, float r, int red, int green, int blue) {
    TRACE("pixel=%p, point=(%.3f,%.3f), rect=(%.3f,%.3f)-(%.3f,%.3f), radius=%.3f, rgb=(%d,%d,%d)", p, x, y, x0, y0, x1, y1, r, red, green, blue);
    float dx = max(max(x0 + r - x, x - x1 + r), 0.f), dy = max(max(y0 + r - y, y - y1 + r), 0.f);
    float cover = r + 0.5f - sqrtf(dx * dx + dy * dy);
    if (cover <= 0) return;
    if (cover > 1) cover = 1;
    float all = cover + p[3] * (1 - cover); const float c[3] = { (float)blue, (float)green, (float)red };
    for (int i = 0; i < 3; i++) p[i] = (c[i] * cover + p[i] * p[3] * (1 - cover)) / all;
    p[3] = all;
}
// Vanilla's look: olive frame that runs into the bar below, grey field inside. Bytes are blue, green, red, alpha.
static void PanelPixel(float x, float y, BYTE* out) {
    TRACE("x=%.3f, y=%.3f, output=%p", x, y, out);
    const float w = RIGHT - LEFT, h = BOTTOM - TOP; float p[4] = { 0, 0, 0, 0 };
    Rounded(p, x, y, 0, 0, w, h + 30, 16, 35, 36, 26);
    Rounded(p, x, y, 2, 2, w - 2, h + 30, 15, 150, 152, 130);
    Rounded(p, x, y, 4, 4, w - 4, h + 30, 14, 80, 82, 60);
    const float fx0 = CELL_X - 8 - LEFT, fx1 = CELL_X + 9 * CELL_W + 8 - LEFT, fy0 = CELL_TOP - TOP, fy1 = h - 2;
    Rounded(p, x, y, fx0, fy0, fx1, fy1, 5, 60, 61, 44);
    Rounded(p, x, y, fx0 + 1, fy0 + 1, fx1, fy1, 5, 222, 223, 216);
    Rounded(p, x, y, fx0 + 2, fy0 + 2, fx1 - 2, fy1 - 2, 5, 152, 154, 146);
    Rounded(p, x, y, fx0 + 4, fy0 + 5, fx1 - 3, fy1 - 3, 5, 184, 185, 179);
    for (int i = 0; i < 3; i++) out[i] = (BYTE)(p[i] + 0.5f);
    out[3] = (BYTE)(p[3] * 255 + 0.5f);
}

typedef void (*Pixel)(float, float, BYTE*);
static DWORD MakeBitmap(DWORD w, DWORD h, float realW, float realH, Pixel pixel) {
    TRACE("width=%lu, height=%lu, realSize=(%.3f,%.3f), pixelCallback=<callable>", w, h, realW, realH);
    DWORD bitmap = BitmapInit_F()(NewObject(0x78)), size[2] = { w, h };
    BitmapSize_F()(bitmap, size, 4, 0, 0, 1);
    DWORD pixels = At(bitmap, 0x48);
    for (DWORD y = 0; y < h; y++)                                       // the game keeps the bottom row first
        for (DWORD x = 0; x < w; x++) pixel((x + 0.5f) * realW / w, (y + 0.5f) * realH / h, PixelAt_F()(pixels, x, h - 1 - y));
    return bitmap;
}
// The pictures of a control: 0 normal, 1 on, 2 under the mouse, 3 both, 4 greyed, 5 greyed and on. Missing ones fall back.
static DWORD NewIcon() {
    TRACE("");
    DWORD icon = IconInit_F()(NewObject(0x184));
    AddRef_F()(icon);                                                   // ours
    Call(icon, 0x4C);                                                   // makes the list of pictures, all empty
    return icon;
}
static void SetPicture(DWORD icon, int state, DWORD bitmap) { TRACE("icon=0x%08lX, state=%d, bitmap=0x%08lX", icon, state, bitmap); At(At(At(icon, 0xC0), 0x1C), state * 4) = bitmap; AddRef_F()(bitmap); }
static DWORD MakeQuad(DWORD icon, float w, float h, DWORD onClick, DWORD context) {
    TRACE("icon=0x%08lX, size=(%.3f,%.3f), callback=0x%08lX, context=0x%08lX", icon, w, h, onClick, context);
    DWORD quad = QuadInit_F()(NewObject(0x178));
    SetLayout_F()(quad, LayoutInit_F()(NewObject(0xAC)));
    At(quad, 0xFC) &= ~0x200;                                           // can be clicked
    At(quad, 0x14C) = 1;
    At(quad, 0x10C) = At(quad, 0x108) = 1;                              // placed by its middle
    Float(quad, 0xA0) = w / 2; Float(quad, 0xA4) = h / 2;
    SetIcon_F()(quad + 0x110, quad, icon, 0);
    DWORD click = ClickInit_F()(NewObject(0x24), 0, (void*)(uintptr_t)onClick);
    At(click, 0x20) = context;
    ((void(__thiscall*)(DWORD, DWORD, DWORD))At(At(quad, 0), 0x198))(quad, 0, click);
    AddRef_F()(quad);                                                   // ours: keeps the address from being used again
    return quad;
}
static void Place(DWORD frame, DWORD control, float x, float y, float z) {
    TRACE("frame=0x%08lX, control=0x%08lX, position=(%.3f,%.3f,%.3f)", frame, control, x, y, z);
    float at[3] = { x, y, z };
    ((DWORD(__thiscall*)(DWORD, DWORD, const float*))At(At(frame, 0), 0x1F8))(frame, control, at);
}
// The buttons: 64 x 64 units, in the style of the sidebar icons. Grey is off, white and blue is on.
struct Point { float x, y; };
static float Outside(const Point* p, int n, float x, float y) {         // distance to a polygon, negative inside
    //TRACE("vertices=%p, count=%d, point=(%.3f,%.3f)", p, n, x, y); //je desactive, sature les logs
    float best = 1e9f; bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        float ex = p[j].x - p[i].x, ey = p[j].y - p[i].y, wx = x - p[i].x, wy = y - p[i].y;
        float t = max(0.f, min(1.f, (wx * ex + wy * ey) / (ex * ex + ey * ey))), dx = wx - ex * t, dy = wy - ey * t;
        best = min(best, dx * dx + dy * dy);
        if ((p[i].y > y) != (p[j].y > y) && x < ex * (y - p[i].y) / ey + p[i].x) in = !in;
    }
    return in ? -sqrtf(best) : sqrtf(best);
}
static float Rect(float x, float y, float x0, float y0, float x1, float y1) {
    //TRACE("point=(%.3f,%.3f), bounds=(%.3f,%.3f)-(%.3f,%.3f)", x, y, x0, y0, x1, y1); //je desactive, sature les logs
    const Point p[4] = { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } };
    return Outside(p, 4, x, y);
}
static float HillShape(float x, float y) {                              // two mountains, the big one with a snow line
    TRACE("x=%.3f, y=%.3f", x, y);
    static const Point BIG[3] = { { 4, 56 }, { 26, 12 }, { 48, 56 } }, SMALL[3] = { { 34, 56 }, { 47, 30 }, { 61, 56 } };
    static const Point GAP[10] = { { 10, 33 }, { 19, 30 }, { 26, 36 }, { 33, 30 }, { 44, 33 }, { 44, 37.5f }, { 33, 34.5f }, { 26, 40.5f }, { 19, 34.5f }, { 10, 37.5f } };
    float front = Outside(SMALL, 3, x, y);
    return min(front, max(Outside(BIG, 3, x, y), max(4 - front, -Outside(GAP, 10, x, y))));
}
static float SizeShape(float x, float y) {                              // a small map growing to a dashed big one
    TRACE("x=%.3f, y=%.3f", x, y);
    float d = Rect(x, y, 22, 22, 42, 42);
    for (float t = 6; t < 56; t += 11) {
        d = min(d, min(Rect(x, y, t, 6, t + 7, 9), Rect(x, y, t, 55, t + 7, 58)));
        d = min(d, min(Rect(x, y, 6, t, 9, t + 7), Rect(x, y, 55, t, 58, t + 7)));
    }
    static const Point CORNER[3] = { { 20, 20 }, { 12, 20 }, { 20, 12 } };
    return min(d, Outside(CORNER, 3, fabsf(x - 32), fabsf(y - 32)));    // the same in all four corners
}
static float CopyShape(float x, float y) {                              // two tiles, one behind the other
    TRACE("x=%.3f, y=%.3f", x, y);
    float front = Rect(x, y, 27, 27, 53, 53) - 4, back = Rect(x, y, 11, 11, 37, 37) - 4;
    return min(front, max(back, 6 - front));
}
static void ButtonPixel(float d, float y, bool on, bool hover, BYTE* out) {   // bytes are blue, green, red, alpha
    TRACE("signedDistance=%.3f, y=%.3f, enabled=%d, hovered=%d, output=%p", d, y, on, hover, out);
    static const float RING[2][3] = { { 108, 112, 112 }, { 255, 112, 24 } };
    static const float TOP_[2][3] = { { 224, 226, 226 }, { 255, 255, 255 } }, END[2][3] = { { 172, 176, 176 }, { 255, 226, 200 } };
    float fill = max(0.f, min(1.f, 0.5f - d)), all = max(0.f, min(1.f, 2.7f - d));
    for (int i = 0; i < 3; i++) {
        float c = TOP_[on][i] + (END[on][i] - TOP_[on][i]) * y / 64;
        if (hover) c += (255 - c) * 0.7f;
        out[i] = (BYTE)(c * fill + RING[on][i] * (1 - fill) + 0.5f);
    }
    out[3] = (BYTE)(all * 255 + 0.5f);
}
typedef float (*Shape)(float, float);
template <Shape SHAPE_, bool ON, bool HOVER> static void Button(float x, float y, BYTE* out) {
    TRACE("x=%.3f, y=%.3f, output=%p, shape=<template>, enabled=%d, hovered=%d", x, y, out, ON, HOVER);
    ButtonPixel(SHAPE_(x, y), y, ON, HOVER, out);
}
template <Shape SHAPE_> static DWORD ButtonIcon() {                     // all four states of a button
    TRACE("shape=<template>");
    static const Pixel STATE[4] = { Button<SHAPE_, false, false>, Button<SHAPE_, true, false>, Button<SHAPE_, false, true>, Button<SHAPE_, true, true> };
    DWORD icon = NewIcon();
    for (int i = 0; i < 4; i++) SetPicture(icon, i, MakeBitmap(64, 64, 64, 64, STATE[i]));
    return icon;
}

static void SizeDimPixel(float x, float y, BYTE* out) {                 // the same button when it is not available
    TRACE("x=%.3f, y=%.3f, output=%p", x, y, out);
    out[0] = 110; out[1] = 126; out[2] = 124;
    out[3] = (BYTE)(max(0.f, min(1.f, 0.5f - SizeShape(x, y))) * 255 + 0.5f);
}

static float FrameX(float px) { TRACE("pixelX=%.3f", px); return 1 - px * 2 / SCREEN_W; }
static float FrameY(float py) { TRACE("pixelY=%.3f", py); return 0.75f - py * 1.5f / SCREEN_H; }

#ifdef DEVELOPER
// What is in the frame and where, for the log. Needed to place more controls.
static void LogFrame(DWORD frame) {
    TRACE("frame=0x%08lX", frame);
    DWORD n = At(frame, 0x144), list = At(frame, 0x148), places = At(frame, 0x15C);
    Log("panel: %lu controls in TMUnlimiter's frame", n);
    for (DWORD i = 0; i < n; i++) {
        DWORD c = At(list, i * 4); const char* name = NameOf_F()((DWORD*)(c + 0x18));
        const float* m = (float*)(places + i * 0x30); const Box* b = (Box*)(c + 0xB8);
        Log("  %-22s table %lX flags %05lX at %.3f %.3f %.3f  box %.3f %.3f half %.3f %.3f  size %.3f %.3f", name ? name : "-", At(c, 0) - g_shift,
            At(c, 0xFC), m[9], m[10], m[11], b->x, b->y, b->halfX, b->halfY, Float(c, 0xA0), Float(c, 0xA4));
    }
}
#endif

static DWORD g_panel, g_panelIcon, g_hill, g_hillIcon, g_size, g_sizeIcon, g_sizeDim, g_sizeDimIcon, g_copyButton, g_copyIcon;
static bool g_panelOff, g_copy;                                         // g_panelOff: it does not work here. g_copy: copy mode is on
static bool g_panelClicked, g_hillClicked, g_sizeClicked, g_sizeDimClicked, g_copyClicked;     // acted on later, outside the game's event code
static void __fastcall OnClick(bool* clicked) { TRACE("clickedFlag=%p", clicked); *clicked = true; }

static bool Contains(DWORD frame, DWORD control) {
    TRACE("frame=0x%08lX, control=0x%08lX", frame, control);
    DWORD n = At(frame, 0x144), list = At(frame, 0x148);
    for (DWORD i = 0; i < n; i++) if (At(list, i * 4) == control) return true;
    return false;
}
// Puts a control on a part of the screen, given in screenshot pixels
static void AddQuad(DWORD frame, DWORD* keep, DWORD icon, bool* clicked, float x0, float y0, float x1, float y1, float z) {
    TRACE("frame=0x%08lX, retainedControl=%p, icon=0x%08lX, clickFlag=%p, bounds=(%.3f,%.3f)-(%.3f,%.3f), z=%.3f",
        frame, keep, icon, clicked, x0, y0, x1, y1, z);
    float w = (x1 - x0) * 2 / SCREEN_W, h = (y1 - y0) * 1.5f / SCREEN_H;
    if (*keep) Release_F()(*keep);
    DWORD quad = *keep = MakeQuad(icon, w, h, FUNCTION_ADDRESS(OnClick), (DWORD)clicked);
    Place(frame, quad, FrameX((x0 + x1) / 2), FrameY((y0 + y1) / 2), z);
    Call(quad, 0x1A8);                                                  // builds it and measures the result
    const Box* b = (Box*)(quad + 0xB8);
    float fx = b->halfX > 0 ? w / 2 / b->halfX : 0, fy = b->halfY > 0 ? h / 2 / b->halfY : 0;
#ifdef DEVELOPER
    Log("panel: wanted half %.3f %.3f, got %.3f %.3f", w / 2, h / 2, b->halfX, b->halfY);
#endif
    if (fx > 0.25f && fx < 4 && fy > 0.25f && fy < 4) {                 // the game may scale it: aim for the size on screen
        Float(quad, 0xA0) *= fx; Float(quad, 0xA4) *= fy;
        Call(quad, 0x1A8);
    }
}
static const float HILL_X = 500, SIZE_X = 410, COPY_X = 320, BUTTON_Y = 960;          // middles; the bulldozer is at 590
static const float BUTTON_W = 62, BUTTON_H = 50;                        // as high as the undo arrow next to them, measured in a video (64 x 64 stood out)
static void AddButton(DWORD frame, DWORD* keep, DWORD icon, bool* clicked, float x) {
    TRACE("frame=0x%08lX, retainedControl=%p, icon=0x%08lX, clickFlag=%p, centerX=%.3f", frame, keep, icon, clicked, x);
    AddQuad(frame, keep, icon, clicked, x - BUTTON_W / 2, BUTTON_Y - BUTTON_H / 2, x + BUTTON_W / 2, BUTTON_Y + BUTTON_H / 2, -0.1f);
}
// Flag 1 is the wish to be hidden, 4000h the result. The game's own way (768A30) only updates the result for controls that
// were there when the interface was built (+14 set). Ours come later and would stay hidden for good, so set both and redraw.
static void Show(DWORD control, bool show) {
    TRACE("control=0x%08lX, visible=%d", control, show);
    DWORD& flags = At(control, 0xFC); DWORD want = show ? 0 : 0x4001;
    if ((flags & 0x4001) == want) return;
    flags = flags & ~0x4001 | want;
    if (!show && flags & 0x80) ((void(__cdecl*)(DWORD))(UNFOCUS + g_shift))(control);
    Call(control, 0x1A8);
}
static void AddPanel(DWORD frame) {
    TRACE("frame=0x%08lX", frame);
    if (!g_panelIcon) {
        SetPicture(g_sizeDimIcon = NewIcon(), 0, MakeBitmap(64, 64, 64, 64, SizeDimPixel));
        SetPicture(g_panelIcon = NewIcon(), 0, MakeBitmap(1024, 128, RIGHT - LEFT, BOTTOM - TOP, PanelPixel));
        g_hillIcon = ButtonIcon<HillShape>(); g_sizeIcon = ButtonIcon<SizeShape>(); g_copyIcon = ButtonIcon<CopyShape>();
    }
    AddQuad(frame, &g_panel, g_panelIcon, &g_panelClicked, LEFT, TOP, RIGHT, BOTTOM, DEPTH);
    AddButton(frame, &g_hill, g_hillIcon, &g_hillClicked, HILL_X);
    AddButton(frame, &g_size, g_sizeIcon, &g_sizeClicked, SIZE_X);
    AddButton(frame, &g_copyButton, g_copyIcon, &g_copyClicked, COPY_X);
    AddButton(frame, &g_sizeDim, g_sizeDimIcon, &g_sizeDimClicked, SIZE_X);
    Show(g_sizeDim, false);
}
static void ShowOn(DWORD control, bool on) {                            // follows the real mode, whoever changed it
    TRACE("control=0x%08lX, on=%d", control, on);
    if (((At(control, 0xFC) & 0x2000) != 0) == on) return;
    At(control, 0xFC) ^= 0x2000;
    Call(control, 0x1A8);
}
// Clicks slot k the way the game does: whichever of its two buttons is there, folder or block
static bool ClickSlot(DWORD ui, int k) {
    TRACE("ui=0x%08lX, slotIndex=%d", ui, k);
    if ((DWORD)k >= At(ui, 0x68)) return false;
    DWORD slot = At(At(ui, 0x6C), k * 4);
    if (!slot) return false;
    for (DWORD off = 4; off <= 8; off += 4) {
        DWORD c = At(slot, off);
        if (!c || At(c, 0xFC) & 0x4002) continue;                       // not shown, or greyed out
        AddRef_F()(c); Call(c, 0x190); Release_F()(c);
        return true;
    }
    return false;
}
