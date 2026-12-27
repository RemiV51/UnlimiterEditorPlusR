// The tool panel of copy mode: a panel over the block icons with eight tools, and a message in the place of the ninth icon. Pictures are drawn
// like the rest of the interface (panel.h); text is drawn with a Windows font, because the game's own text controls are not used by this plugin.
#pragma once
#include "oversize.h"
#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#endif

enum Tool_ { MARK, WHOLE, CLEAR, COPY, CUT, PASTE, TURN, DEL, TOOLS };
// The tools lie exactly on the cells of the block icons, measured from the log and a screenshot (0.6.0-dev2 was 3.6 to the left).
static const float TOOL_X = 418.6f, TOOL_STEP = 120.1f, TOOL_W = 120, TOOL_H = 87, TOOL_TOP = 827.5f;
static const float TEXT_X = 1388, TEXT_W = 112, NAME_W = 92;
static const float COVER_Z = -0.40f, TOOL_Z = -0.45f;                   // the block icons reach down to about -0.22

// Text as a mask, twice the size on screen. x is the middle, or the left edge.
static HFONT NewFont(int size) {
    TRACE("pixelSize=%d", size);
    return CreateFontA(-size * 2, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Trebuchet MS");
}
static struct Mask {
    int w, h; BYTE a[1000 * 200];
    void Clear(int width, int height) { TRACE("this=%p, width=%d, height=%d", this, width, height); w = min(width * 2, 1000); h = min(height * 2, 200); memset(a, 0, sizeof a); }
    void Write(const char* text, float x, float y, int size, bool middle) {
        TRACE("this=%p, text=\"%s\", x=%.3f, y=%.3f, size=%d, centered=%d", this, text, x, y, size, middle);
        BITMAPINFO i = { { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 } }; DWORD* bits = NULL;
        HDC dc = CreateCompatibleDC(NULL); HBITMAP b = CreateDIBSection(dc, &i, DIB_RGB_COLORS, (void**)&bits, NULL, 0); HFONT f = NewFont(size);
        if (dc && b && f && bits) {
            HGDIOBJ oldB = SelectObject(dc, b), oldF = SelectObject(dc, f);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255)); SetTextAlign(dc, (middle ? TA_CENTER : TA_LEFT) | TA_TOP);
            TextOutA(dc, (int)(x * 2), (int)(y * 2), text, (int)strlen(text));
            GdiFlush();
            for (int k = 0; k < w * h; k++) a[k] = max(a[k], (BYTE)(bits[k] >> 8));
            SelectObject(dc, oldB); SelectObject(dc, oldF);
        }
        if (f) DeleteObject(f);
        if (b) DeleteObject(b);
        if (dc) DeleteDC(dc);
    }
    static int Width(const char* text, int size) {
        TRACE("text=\"%s\", size=%d", text, size);
        HDC dc = CreateCompatibleDC(NULL); HFONT f = NewFont(size); SIZE s = { 0, 0 };
        if (dc && f) { HGDIOBJ old = SelectObject(dc, f); GetTextExtentPoint32A(dc, text, (int)strlen(text), &s); SelectObject(dc, old); }
        if (f) DeleteObject(f);
        if (dc) DeleteDC(dc);
        return s.cx / 2;
    }
    float At(float x, float y) const {                                  // 0 to 1, smoothed
        TRACE("this=%p, x=%.3f, y=%.3f", this, x, y);
        float fx = x * 2 - 0.5f, fy = y * 2 - 0.5f; int ix = (int)floorf(fx), iy = (int)floorf(fy); float s = 0;
        for (int k = 0; k < 4; k++) {
            int px = ix + (k & 1), py = iy + (k >> 1);
            if (px < 0 || py < 0 || px >= w || py >= h) continue;
            s += a[py * w + px] * (k & 1 ? fx - ix : 1 - fx + ix) * (k >> 1 ? fy - iy : 1 - fy + iy);
        }
        return s / 255;
    }
} g_mask;

static float Seg(float x, float y, float x0, float y0, float x1, float y1, float half) {        // a line with straight ends
    TRACE("point=(%.3f,%.3f), start=(%.3f,%.3f), end=(%.3f,%.3f), halfWidth=%.3f", x, y, x0, y0, x1, y1, half);
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    float u = ((x - x0) * dx + (y - y0) * dy) / len, v = fabsf((x - x0) * dy - (y - y0) * dx) / len;
    return max(v - half, max(-u, u - len));
}
static float ArrowDown(float x, float y, float top) {
    TRACE("x=%.3f, y=%.3f, top=%.3f", x, y, top);
    const Point p[7] = { { 27.5f, top }, { 36.5f, top }, { 36.5f, top + 12 }, { 44.5f, top + 12 }, { 32, top + 25 }, { 19.5f, top + 12 },
        { 27.5f, top + 12 } };
    return Outside(p, 7, x, y);
}
static float ToolShape(int tool, float x, float y) {                    // 64 x 64 units, negative inside
    TRACE("tool=%d, x=%.3f, y=%.3f", tool, x, y);
    if (tool == MARK) {                                                 // a dashed square; the same in all four corners
        float u = fabsf(x - 32), v = fabsf(y - 32), d = min(Rect(u, v, 12, 21.5f, 26.5f, 26.5f), Rect(u, v, 21.5f, 12, 26.5f, 26.5f));
        return min(d, min(Rect(u, v, -4, 21.5f, 4, 26.5f), Rect(u, v, 21.5f, -4, 26.5f, 4)));
    }
    if (tool == WHOLE) return min(ToolShape(MARK, x, y), Rect(x, y, 23, 23, 41, 41) - 1);         // the marking, filled
    if (tool == CLEAR) return min(ToolShape(MARK, x, y), min(Seg(x, y, 23, 23, 41, 41, 3), Seg(x, y, 41, 23, 23, 41, 3)));      // crossed out
    if (tool == COPY) return max(CopyShape(x, y), -min(Rect(x, y, 30, 37, 50, 43), Rect(x, y, 37, 30, 43, 50)));
    if (tool == CUT) {                                                  // scissors: two blades and two rings
        float u = 32 + fabsf(x - 32), dx = u - 46, dy = y - 49;         // the same on both sides
        return min(fabsf(sqrtf(dx * dx + dy * dy) - 8) - 3, min(Seg(x, y, 41, 43, 20, 7, 3.5f), Seg(x, y, 23, 43, 44, 7, 3.5f)));
    }
    if (tool == PASTE) return min(ArrowDown(x, y, 5), max(Rect(x, y, 10, 34, 54, 54) - 4, max(34 - y, -Rect(x, y, 13, 20, 51, 50))));
    if (tool == TURN) {                                                 // three quarters of a ring and an arrow
        float dx = x - 32, dy = y - 34, ring = fabsf(sqrtf(dx * dx + dy * dy) - 19) - 4;
        const Point head[3] = { { 31, 3.5f }, { 46, 15 }, { 31, 26.5f } };
        return min(max(ring, min(dx, -dy)), Outside(head, 3, x, y));
    }
    return min(Seg(x, y, 13, 13, 51, 51, 5), Seg(x, y, 51, 13, 13, 51, 5));
}
static void Mix(BYTE* out, float cover, int red, int green, int blue) { // puts a colour over a picture
    TRACE("pixel=%p, coverage=%.3f, rgb=(%d,%d,%d)", out, cover, red, green, blue);
    float old = out[3] / 255.f, all = cover + old * (1 - cover); const int c[3] = { blue, green, red };
    if (all <= 0) return;
    for (int i = 0; i < 3; i++) out[i] = (BYTE)((c[i] * cover + out[i] * old * (1 - cover)) / all + 0.5f);
    out[3] = (BYTE)(all * 255 + 0.5f);
}
static int g_drawTool; static bool g_drawOn, g_drawHover, g_drawDim;     // what ToolPixel is drawing
static float Clamp01(float v) { TRACE("value=%.3f", v); return max(0.f, min(1.f, v)); }
static void ToolPixel(float x, float y, BYTE* out) {
    TRACE("x=%.3f, y=%.3f, output=%p, tool=%d, enabled=%d, hovered=%d, dimmed=%d", x, y, out, g_drawTool, g_drawOn, g_drawHover, g_drawDim);
    out[0] = 170; out[1] = out[2] = 176; out[3] = 0;
    if (g_drawHover) Mix(out, 1, 207, 208, 202);
    if (g_drawOn) Mix(out, Clamp01(3.5f - min(min(x, TOOL_W - x), min(y, TOOL_H - y))), 255, 255, 255);        // a white frame
    const float scale = 64 / 58.f, fade = g_drawDim ? 0.36f : 1, shape = ToolShape(g_drawTool, (x - TOOL_W / 2 + 29) * scale, (y - 3) * scale) / scale;
    if (g_drawOn) Mix(out, fade * Clamp01(0.5f - shape), 17, 17, 17); else Mix(out, fade * Clamp01(0.5f - shape), 59, 60, 51);
    Mix(out, fade * g_mask.At(x, y), 17, 17, 17);
}
static void CoverPixel(float x, float y, BYTE* out) {                   // the panel again, with the name of the mode and two lines
    TRACE("x=%.3f, y=%.3f, output=%p", x, y, out);
    PanelPixel(x, y, out);
    const float LINE[2] = { TOOL_X + COPY * TOOL_STEP - LEFT, 1066.5f };  // after the ways to select, and before the message
    for (float at : LINE) if (x >= at - 1 && x < at + 1 && y > 18 && y < 106) Mix(out, 1, 152, 154, 146);
    if (x < NAME_W) Mix(out, g_mask.At(x, y), 222, 223, 210);
}
static void TextPixel(float x, float y, BYTE* out) { TRACE("x=%.3f, y=%.3f, output=%p", x, y, out); out[0] = out[1] = out[2] = 17; out[3] = (BYTE)(g_mask.At(x, y) * 255 + 0.5f); }

static DWORD g_cover, g_coverIcon, g_text, g_textIcon, g_tool_[TOOLS], g_toolIcon[TOOLS], g_toolDim[TOOLS], g_toolDimIcon[TOOLS];
static bool g_uiShown;                                                  // TMUnlimiter's interface is on screen
static bool g_toolClicked[TOOLS], g_noClick;                            // g_noClick: set by the parts that only keep clicks off the track
static char g_message[2][64], g_shown[2][64];

// Both parts of the message, broken into lines between words. Returns the number of lines; there is room for four.
static int WriteMessage() {
    TRACE("");
    int n = 0; g_mask.Clear((int)TEXT_W, (int)TOOL_H);
    for (auto& part : g_message) for (const char* p = part; *p; n++) {
        char line[64]; int fits = 0;
        for (int i = 1; ; i++) {
            if (p[i] && p[i] != ' ') continue;                          // not the end of a word
            memcpy(line, p, i); line[i] = 0;
            if (fits && Mask::Width(line, 18) > TEXT_W - 4) break;
            fits = i;
            if (!p[i]) break;
        }
        memcpy(line, p, fits); line[fits] = 0;
        g_mask.Write(line, 2, 2 + n * 20.5f, 18, false);
        p += fits; while (*p == ' ') p++;
    }
    return n;
}
static DWORD MessageIcon() {
    TRACE("");
    WriteMessage();
    DWORD icon = NewIcon();
    SetPicture(icon, 0, MakeBitmap(256, 256, TEXT_W, TOOL_H, TextPixel));
    memcpy(g_shown, g_message, sizeof g_shown);
    return icon;
}
static const char* const TOOL_NAME[TOOLS] = { "Select", "Select all", "Clear selection", "Copy", "Cut", "Paste", "Turn", "Delete" };
static const int NAME_SIZE = 16;
static DWORD ToolIcon() { TRACE(""); DWORD icon = NewIcon(); SetPicture(icon, 0, MakeBitmap(128, 128, TOOL_W, TOOL_H, ToolPixel)); return icon; }
static void AddCopyPanel(DWORD frame) {
    TRACE("frame=0x%08lX", frame);
    if (!g_coverIcon) {
        g_mask.Clear((int)NAME_W, (int)(BOTTOM - TOP));
        g_mask.Write("Copy", 48, 30, 21, true); g_mask.Write("mode", 48, 56, 21, true);
        SetPicture(g_coverIcon = NewIcon(), 0, MakeBitmap(1024, 128, RIGHT - LEFT, BOTTOM - TOP, CoverPixel));
        for (int t = 0; t < TOOLS; t++) {
            g_mask.Clear((int)TOOL_W, (int)TOOL_H); g_mask.Write(TOOL_NAME[t], TOOL_W / 2, 61, NAME_SIZE, true);
            g_drawTool = t; g_drawOn = g_drawHover = false;
            g_drawDim = true; g_toolDimIcon[t] = ToolIcon();
            g_drawDim = false; g_toolIcon[t] = ToolIcon();
            for (int i = 1; i < 4; i++) {
                g_drawOn = (i & 1) != 0; g_drawHover = (i & 2) != 0;
                SetPicture(g_toolIcon[t], i, MakeBitmap(128, 128, TOOL_W, TOOL_H, ToolPixel));
            }
        }
        g_textIcon = MessageIcon();
    }
    AddQuad(frame, &g_cover, g_coverIcon, &g_noClick, LEFT, TOP, RIGHT, BOTTOM, COVER_Z);
    for (int t = 0; t < TOOLS; t++) {
        float x = TOOL_X + t * TOOL_STEP;
        AddQuad(frame, &g_tool_[t], g_toolIcon[t], &g_toolClicked[t], x, TOOL_TOP, x + TOOL_W, TOOL_TOP + TOOL_H, TOOL_Z);
        AddQuad(frame, &g_toolDim[t], g_toolDimIcon[t], &g_noClick, x, TOOL_TOP, x + TOOL_W, TOOL_TOP + TOOL_H, TOOL_Z);
    }
    AddQuad(frame, &g_text, g_textIcon, &g_noClick, TEXT_X, TOOL_TOP, TEXT_X + TEXT_W, TOOL_TOP + TOOL_H, TOOL_Z);
}
static void Say(const char* first, const char* second) {                // shown with the next frame
    TRACE("first=\"%s\", second=\"%s\"", first, second);
    strncpy(g_message[0], first, 63); strncpy(g_message[1], second, 63);
}
static void ShowCopyPanel(bool show, const bool* usable, int active) {
    TRACE("visible=%d, usable=%p, activeTool=%d", show, usable, active);
    if (!g_cover) return;
    if (show && memcmp(g_message, g_shown, sizeof g_shown)) {
        DWORD old = g_textIcon; g_textIcon = MessageIcon();
        SetIcon_F()(g_text + 0x110, g_text, g_textIcon, 0);
        Release_F()(old);
        Call(g_text, 0x1A8);
    }
    Show(g_cover, show); Show(g_text, show);
    for (int t = 0; t < TOOLS; t++) {
        Show(g_tool_[t], show && usable[t]); Show(g_toolDim[t], show && !usable[t]);
        ShowOn(g_tool_[t], t == active);
    }
}
