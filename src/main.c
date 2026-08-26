#include "snap.h"

#ifndef NOTIFYICONDATA_V2_SIZE
#ifdef _WIN64
#define NOTIFYICONDATA_V2_SIZE 952
#else
#define NOTIFYICONDATA_V2_SIZE 936
#endif
#endif

#define WIN_W 720
#define WIN_H 752
#define COL_W 640
#define PAD_BOT 20
#define BTN_H   50
#define BTN_GAP 12

#define C_BG       0xFF1A1A1A
#define C_TITLE    0xFF171717
#define C_CARD     0xFF2B2B2B
#define C_ENTRY    0xFF333333
#define C_ACCENT   0xFF2563EB
#define C_ACCENTH  0xFF1D4ED8
#define C_GRAY     0xFF3F3F3F
#define C_GRAYH    0xFF525252
#define C_TEXT     0xFFFFFFFF
#define C_MUTED    0xFF9CA3AF
#define C_RED      0xFFEF4444
#define C_REDH     0xFFDC2626
#define C_DIMLINE  0xFF3A3A3A

#define IDC_FOLDER  100
#define IDC_PREFIX  101
#define IDC_DELAY   102
#define IDC_QUAL    103
#define IDC_DIGITS  104
#define IDC_NEXT    105

enum {
    HIT_NONE = 0,
    HIT_CLOSE, HIT_MIN, HIT_EXIT, HIT_MINBTN, HIT_BROWSE, HIT_OPEN, HIT_HOTKEY,
    HIT_MODE0, HIT_MODE1, HIT_MODE2,
    HIT_FMT0, HIT_FMT1, HIT_FMT2,
    HIT_SEP0, HIT_SEP1, HIT_SEP2,
    HIT_C0, HIT_C1, HIT_C2, HIT_C3, HIT_C4, HIT_C5,
    HIT_C6, HIT_C7, HIT_C8, HIT_C9, HIT_C10, HIT_C11,
    HIT_SDN, HIT_SUP, HIT_QDN, HIT_QUP, HIT_DDN, HIT_DUP, HIT_NDN, HIT_NUP
};

typedef struct App {
    HWND hwnd;
    HINSTANCE inst;
    Settings s;
    HFONT font;
    HBRUSH editBrush;
    HICON iconBig, iconSm;
    int hover, down;
    int capturing_hotkey;
    int busy;
    int countdown;
    int tray_added;
    int shown_before_capture;
    wchar_t status[256];
    HWND edFolder, edPrefix, edDelay, edQual, edDigits, edNext;
    RECT rcClose, rcMin, rcExit, rcMinBtn, rcBrowse, rcOpen, rcHotkey;
    RECT rcMode[3], rcFmt[3], rcSep[3];
    RECT rcChk[12];
    RECT rcSpin[8];
    RECT rcTitleBar, rcClient;
} App;

static App g;
static ULONG_PTR g_gdip;

static RECT R(int x, int y, int w, int h)
{
    RECT r;
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    return r;
}

static int in_rect(const RECT *r, int x, int y)
{
    return x >= r->left && x < r->right && y >= r->top && y < r->bottom;
}

static void set_status(const wchar_t *s)
{
    lstrcpynW(g.status, s, 256);
    if (g.hwnd) InvalidateRect(g.hwnd, NULL, FALSE);
}

static void place(HWND h, const RECT *r, int pad)
{
    SetWindowPos(h, NULL, r->left + pad, r->top + pad,
                 (r->right - r->left) - pad * 2, (r->bottom - r->top) - pad * 2,
                 SWP_NOZORDER);
}

static void read_edits(void)
{
    wchar_t buf[MAX_PATH];
    GetWindowTextW(g.edFolder, buf, MAX_PATH);
    lstrcpynW(g.s.folder, buf, MAX_PATH);
    GetWindowTextW(g.edPrefix, buf, 64);
    lstrcpynW(g.s.prefix, buf, 64);
    sanitize_filename(g.s.prefix);
    GetWindowTextW(g.edDelay, buf, 16);
    g.s.delay_sec = _wtoi(buf);
    if (g.s.delay_sec < 0) g.s.delay_sec = 0;
    if (g.s.delay_sec > 100) g.s.delay_sec = 100;
    GetWindowTextW(g.edQual, buf, 16);
    g.s.jpeg_quality = _wtoi(buf);
    if (g.s.jpeg_quality < 1) g.s.jpeg_quality = 1;
    if (g.s.jpeg_quality > 100) g.s.jpeg_quality = 100;
    GetWindowTextW(g.edDigits, buf, 16);
    g.s.digits = _wtoi(buf);
    if (g.s.digits < 1) g.s.digits = 1;
    if (g.s.digits > 8) g.s.digits = 8;
    GetWindowTextW(g.edNext, buf, 16);
    g.s.next_number = _wtoi(buf);
    if (g.s.next_number < 1) g.s.next_number = 1;
}

static void write_num(HWND h, int v)
{
    wchar_t b[16];
    wsprintfW(b, L"%d", v);
    SetWindowTextW(h, b);
}

static void sync_numbers_out(void)
{
    write_num(g.edDelay, g.s.delay_sec);
    write_num(g.edQual, g.s.jpeg_quality);
    write_num(g.edDigits, g.s.digits);
    write_num(g.edNext, g.s.next_number);
}

static int *chk_ptr(int i)
{
    switch (i) {
    case 0: return &g.s.include_cursor;
    case 1: return &g.s.hide_window;
    case 2: return &g.s.save_file;
    case 3: return &g.s.copy_clipboard;
    case 4: return &g.s.use_number;
    case 5: return &g.s.use_date;
    case 6: return &g.s.use_time;
    case 7: return &g.s.minimize_tray;
    case 8: return &g.s.start_minimized;
    case 9: return &g.s.play_sound;
    case 10: return &g.s.show_notify;
    case 11: return &g.s.show_crosshairs;
    default: return NULL;
    }
}

static void apply_round_rgn(HWND hwnd)
{
    RECT rc;
    HRGN rgn;
    GetWindowRect(hwnd, &rc);
    rgn = CreateRoundRectRgn(0, 0, rc.right - rc.left + 1, rc.bottom - rc.top + 1, 16, 16);
    SetWindowRgn(hwnd, rgn, TRUE);
}

/* Recompute edit positions from current layout constants. */
static void layout_edits(void)
{
    RECT cr;
    int col, cw, top, y, cy;
    RECT rf, rp, rd, rq, rdig, rnext;
    GetClientRect(g.hwnd, &cr);
    top = 40;
    col = (cr.right - COL_W) / 2;
    if (col < 16) col = 16;
    cw = COL_W;

    /* Capture card starts just under the title bar */
    y = top + 16 + 20;
    {
        int bw = (cw - 32 - 16) / 3;
        int my = y + 14;
        g.rcMode[0] = R(col + 16, my, bw, 36);
        g.rcMode[1] = R(col + 16 + bw + 8, my, bw, 36);
        g.rcMode[2] = R(col + 16 + (bw + 8) * 2, my, bw, 36);
    }
    cy = y + 14 + 48;
    g.rcChk[0] = R(col + 16, cy, 150, 24);
    g.rcChk[1] = R(col + 180, cy, 270, 24);
    cy = y + 14 + 48 + 34;
    g.rcHotkey = R(col + 80, cy - 6, 140, 34);
    rd = R(col + cw - 168, cy - 6, 52, 34);
    g.rcSpin[0] = rd;
    g.rcSpin[1] = R(col + cw - 112, cy - 6, 28, 16);
    g.rcSpin[2] = R(col + cw - 112, cy + 12, 28, 16);

    y += 124 + 10 + 20;
    cy = y + 14;
    rf = R(col + 16, cy, cw - 32 - 84 - 8 - 84 - 8, 36);
    g.rcBrowse = R(col + cw - 16 - 84 - 8 - 84, cy, 84, 36);
    g.rcOpen   = R(col + cw - 16 - 84, cy, 84, 36);
    cy += 48;
    g.rcFmt[0] = R(col + 16, cy, 88, 28);
    g.rcFmt[1] = R(col + 108, cy, 88, 28);
    g.rcFmt[2] = R(col + 200, cy, 88, 28);
    rq = R(col + 400, cy - 4, 52, 34);
    g.rcSpin[3] = rq;
    g.rcSpin[4] = R(col + 456, cy - 4, 28, 16);
    g.rcSpin[5] = R(col + 456, cy + 14, 28, 16);
    cy += 40;
    g.rcChk[2] = R(col + 16, cy, 140, 24);
    g.rcChk[3] = R(col + 170, cy, 200, 24);

    y += 132 + 10 + 20;
    cy = y + 26;
    rp = R(col + 16, cy, 220, 36);
    g.rcChk[4] = R(col + 248, cy + 6, 96, 24);
    rdig = R(col + 360, cy, 52, 36);
    rnext = R(col + 500, cy, 88, 36);
    g.rcSpin[6] = rdig;
    g.rcSpin[7] = rnext;
    cy += 46;
    g.rcChk[5] = R(col + 16, cy, 80, 24);
    g.rcChk[6] = R(col + 110, cy, 80, 24);
    g.rcSep[0] = R(col + 444, cy - 4, 46, 28);
    g.rcSep[1] = R(col + 496, cy - 4, 68, 28);
    g.rcSep[2] = R(col + 570, cy - 4, 46, 28);

    y += 128 + 10 + 20;
    cy = y + 14;
    g.rcChk[7]  = R(col + 16,  cy, 150, 24);
    g.rcChk[8]  = R(col + 176, cy, 170, 24);
    g.rcChk[9]  = R(col + 356, cy, 130, 24);
    cy += 32;
    g.rcChk[10] = R(col + 16,  cy, 170, 24);
    g.rcChk[11] = R(col + 176, cy, 170, 24);

    y += 88 + 8 + 20 + 12;
    {
        int bw = (cw - BTN_GAP) / 2;
        g.rcMinBtn = R(col, y, bw, BTN_H);
        g.rcExit   = R(col + bw + BTN_GAP, y, bw, BTN_H);
    }

    g.rcTitleBar = R(0, 0, cr.right, 40);
    g.rcMin = R(cr.right - 80, 6, 32, 28);
    g.rcClose = R(cr.right - 42, 6, 32, 28);

    if (g.edFolder) place(g.edFolder, &rf, 8);
    if (g.edPrefix) place(g.edPrefix, &rp, 8);
    if (g.edDelay)  place(g.edDelay,  &rd, 6);
    if (g.edQual)   place(g.edQual,   &rq, 6);
    if (g.edDigits) place(g.edDigits, &rdig, 6);
    if (g.edNext)   place(g.edNext,   &rnext, 6);
}

static int hit_test(int x, int y)
{
    int i;
    if (in_rect(&g.rcClose, x, y)) return HIT_CLOSE;
    if (in_rect(&g.rcMin, x, y)) return HIT_MIN;
    if (in_rect(&g.rcExit, x, y)) return HIT_EXIT;
    if (in_rect(&g.rcMinBtn, x, y)) return HIT_MINBTN;
    if (in_rect(&g.rcBrowse, x, y)) return HIT_BROWSE;
    if (in_rect(&g.rcOpen, x, y)) return HIT_OPEN;
    if (in_rect(&g.rcHotkey, x, y)) return HIT_HOTKEY;
    for (i = 0; i < 3; i++) {
        if (in_rect(&g.rcMode[i], x, y)) return HIT_MODE0 + i;
        if (in_rect(&g.rcFmt[i], x, y)) return HIT_FMT0 + i;
        if (in_rect(&g.rcSep[i], x, y)) return HIT_SEP0 + i;
    }
    for (i = 0; i < 12; i++)
        if (in_rect(&g.rcChk[i], x, y)) return HIT_C0 + i;
    if (in_rect(&g.rcSpin[2], x, y)) return HIT_SDN;
    if (in_rect(&g.rcSpin[1], x, y)) return HIT_SUP;
    if (in_rect(&g.rcSpin[5], x, y)) return HIT_QDN;
    if (in_rect(&g.rcSpin[4], x, y)) return HIT_QUP;
    return HIT_NONE;
}

static void draw_check(GpGraphics *gr, const RECT *r, int on, const wchar_t *label)
{
    float x = (float)r->left, y = (float)r->top + 2;
    fill_round_rect(gr, on ? C_ACCENT : C_ENTRY, x, y, 18, 18, 5);
    if (on) {
        GpPen *pen = NULL;
        GdipCreatePen1(0xFFFFFFFF, 2.0f, UnitPixel, &pen);
        GdipDrawLine(gr, pen, x + 4, y + 9, x + 7, y + 13);
        GdipDrawLine(gr, pen, x + 7, y + 13, x + 14, y + 5);
        GdipDeletePen(pen);
    } else {
        draw_round_rect(gr, 0xFF555555, 1, x, y, 18, 18, 5);
    }
    draw_text(gr, label, x + 26, (float)r->top, (float)(r->right - r->left - 26),
              (float)(r->bottom - r->top), 13, 0, C_TEXT, StringAlignmentNear);
}

static void draw_radio(GpGraphics *gr, const RECT *r, int on, const wchar_t *label, int hover)
{
    float x = (float)r->left, y = (float)r->top;
    float w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
    fill_round_rect(gr, hover ? C_GRAYH : C_GRAY, x, y, w, h, 8);
    {
        GpBrush *b = NULL;
        GdipCreateSolidFill(on ? C_ACCENT : 0xFF6B6B6B, &b);
        GdipFillEllipse(gr, b, x + 12, y + h / 2 - 7, 14, 14);
        GdipDeleteBrush(b);
        if (on) {
            GdipCreateSolidFill(0xFFFFFFFF, &b);
            GdipFillEllipse(gr, b, x + 16, y + h / 2 - 3, 6, 6);
            GdipDeleteBrush(b);
        }
    }
    draw_text(gr, label, x + 32, y, w - 40, h, 13, 0, C_TEXT, StringAlignmentNear);
}

static void draw_btn(GpGraphics *gr, const RECT *r, const wchar_t *label, ARGB bg, ARGB hover, int is_hover, int radius)
{
    float x = (float)r->left, y = (float)r->top;
    float w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
    fill_round_rect(gr, is_hover ? hover : bg, x, y, w, h, (float)radius);
    draw_text(gr, label, x, y, w, h, 13, 1, C_TEXT, StringAlignmentCenter);
}

static void draw_entry_bg(GpGraphics *gr, const RECT *r)
{
    fill_round_rect(gr, C_ENTRY, (float)r->left, (float)r->top,
                    (float)(r->right - r->left), (float)(r->bottom - r->top), 8);
}

static void draw_spin_btn(GpGraphics *gr, const RECT *r, const wchar_t *t, int hover)
{
    draw_btn(gr, r, t, C_GRAY, C_GRAYH, hover, 5);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc, mem;
    HBITMAP dib, old;
    BITMAPINFO bmi;
    void *bits;
    RECT cr;
    GpGraphics *gr = NULL;
    int col, cw, top, y;
    wchar_t hk[64], preview[MAX_PATH], delay_lab[] = L"Delay";
    int i, hover;
    RECT rf, rp, rdig, rnext, rq, rd;
    const wchar_t *modes[3] = { L"Full screen", L"Active window", L"Rectangle" };
    const wchar_t *fmts[3] = { L"PNG", L"JPEG", L"BMP" };
    const wchar_t *seps[3] = { L"_", L"space", L"-" };
    const wchar_t *chkl[12] = {
        L"Include cursor", L"Hide window while capturing", L"Save to file",
        L"Copy to clipboard", L"Number", L"Date", L"Time",
        L"Minimize to tray", L"Start minimized", L"Play sound",
        L"Show notification", L"Show crosshairs"
    };

    hdc = BeginPaint(hwnd, &ps);
    GetClientRect(hwnd, &cr);
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = cr.right;
    bmi.bmiHeader.biHeight = -cr.bottom;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    mem = CreateCompatibleDC(hdc);
    dib = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    old = (HBITMAP)SelectObject(mem, dib);

    GdipCreateFromHDC(mem, &gr);
    GdipSetSmoothingMode(gr, SmoothingModeAntiAlias);
    GdipSetTextRenderingHint(gr, TextRenderingHintClearTypeGridFit);

    {
        GpBrush *b = NULL;
        GdipCreateSolidFill(C_BG, &b);
        GdipFillRectangle(gr, b, 0, 0, (float)cr.right, (float)cr.bottom);
        GdipDeleteBrush(b);
        GdipCreateSolidFill(C_TITLE, &b);
        GdipFillRectangle(gr, b, 0, 0, (float)cr.right, 40);
        GdipDeleteBrush(b);
    }

    top = 40;
    col = (cr.right - COL_W) / 2;
    if (col < 16) col = 16;
    cw = COL_W;

    /* title */
    draw_text(gr, APP_TITLE, 16, 0, 300, 40, 14, 1, C_TEXT, StringAlignmentNear);
    hover = g.hover;
    fill_round_rect(gr, hover == HIT_MIN ? C_GRAYH : C_TITLE,
                    (float)g.rcMin.left, (float)g.rcMin.top, 32, 28, 6);
    draw_text(gr, L"–", (float)g.rcMin.left, (float)g.rcMin.top, 32, 28, 18, 0, C_MUTED, StringAlignmentCenter);
    fill_round_rect(gr, hover == HIT_CLOSE ? C_RED : C_TITLE,
                    (float)g.rcClose.left, (float)g.rcClose.top, 32, 28, 6);
    draw_text(gr, L"×", (float)g.rcClose.left, (float)g.rcClose.top, 32, 28, 18, 0,
              hover == HIT_CLOSE ? C_TEXT : C_MUTED, StringAlignmentCenter);

    /* CAPTURE */
    y = top + 16;
    draw_text(gr, L"CAPTURE", (float)col, (float)y, (float)cw, 18, 11, 1, C_MUTED, StringAlignmentNear);
    y += 20;
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, 124, 12);
    for (i = 0; i < 3; i++)
        draw_radio(gr, &g.rcMode[i], g.s.mode == i, modes[i], hover == HIT_MODE0 + i);
    draw_check(gr, &g.rcChk[0], g.s.include_cursor, chkl[0]);
    draw_check(gr, &g.rcChk[1], g.s.hide_window, chkl[1]);
    format_hotkey(g.s.hotkey_mod, g.s.hotkey_vk, hk, 64);
    if (g.capturing_hotkey)
        wcscpy(hk, L"Press a key…");
    draw_text(gr, L"Hotkey", (float)(g.rcHotkey.left - 64), (float)g.rcHotkey.top,
              60, 34, 12, 0, C_MUTED, StringAlignmentFar);
    draw_btn(gr, &g.rcHotkey, hk, C_GRAY, C_GRAYH, hover == HIT_HOTKEY, 8);
    rd = g.rcSpin[0];
    draw_text(gr, delay_lab, (float)(rd.left - 58), (float)rd.top, 54, 34, 12, 0, C_MUTED, StringAlignmentFar);
    draw_entry_bg(gr, &rd);
    draw_spin_btn(gr, &g.rcSpin[1], L"+", hover == HIT_SUP);
    draw_spin_btn(gr, &g.rcSpin[2], L"−", hover == HIT_SDN);
    draw_text(gr, L"sec", (float)g.rcSpin[1].right + 6, (float)rd.top, 30, 34, 12, 0, C_MUTED, StringAlignmentNear);

    /* SAVE TO */
    y += 124 + 10;
    draw_text(gr, L"SAVE TO", (float)col, (float)y, (float)cw, 18, 11, 1, C_MUTED, StringAlignmentNear);
    y += 20;
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, 132, 12);
    rf = R(col + 16, y + 14, cw - 32 - 84 - 8 - 84 - 8, 36);
    draw_entry_bg(gr, &rf);
    draw_btn(gr, &g.rcBrowse, L"Browse…", C_GRAY, C_GRAYH, hover == HIT_BROWSE, 8);
    draw_btn(gr, &g.rcOpen, L"Open", C_GRAY, C_GRAYH, hover == HIT_OPEN, 8);
    for (i = 0; i < 3; i++)
        draw_radio(gr, &g.rcFmt[i], g.s.format == i, fmts[i], hover == HIT_FMT0 + i);
    rq = g.rcSpin[3];
    draw_text(gr, L"JPEG quality", (float)(rq.left - 100), (float)rq.top, 96, 34, 12, 0, C_MUTED, StringAlignmentFar);
    draw_entry_bg(gr, &rq);
    draw_spin_btn(gr, &g.rcSpin[4], L"+", hover == HIT_QUP);
    draw_spin_btn(gr, &g.rcSpin[5], L"−", hover == HIT_QDN);
    draw_check(gr, &g.rcChk[2], g.s.save_file, chkl[2]);
    draw_check(gr, &g.rcChk[3], g.s.copy_clipboard, chkl[3]);

    /* FILE NAME */
    y += 132 + 10;
    draw_text(gr, L"FILE NAME", (float)col, (float)y, (float)cw, 18, 11, 1, C_MUTED, StringAlignmentNear);
    y += 20;
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, 128, 12);
    rp = R(col + 16, y + 26, 220, 36);
    draw_entry_bg(gr, &rp);
    draw_check(gr, &g.rcChk[4], g.s.use_number, chkl[4]);
    rdig = g.rcSpin[6];
    rnext = g.rcSpin[7];
    draw_text(gr, L"Digits", (float)rdig.left, (float)(rdig.top - 14), (float)(rdig.right - rdig.left), 14, 10, 0, C_MUTED, StringAlignmentCenter);
    draw_entry_bg(gr, &rdig);
    draw_text(gr, L"Start From", (float)rnext.left, (float)(rnext.top - 14), (float)(rnext.right - rnext.left), 14, 10, 0, C_MUTED, StringAlignmentCenter);
    draw_entry_bg(gr, &rnext);
    draw_check(gr, &g.rcChk[5], g.s.use_date, chkl[5]);
    draw_check(gr, &g.rcChk[6], g.s.use_time, chkl[6]);
    draw_text(gr, L"Separator", (float)rdig.left, (float)g.rcSep[0].top,
              80, 28, 12, 0, C_MUTED, StringAlignmentNear);
    for (i = 0; i < 3; i++)
        draw_btn(gr, &g.rcSep[i], seps[i],
                 g.s.sep == i ? C_ACCENT : C_GRAY, g.s.sep == i ? C_ACCENTH : C_GRAYH,
                 hover == HIT_SEP0 + i, 8);
    {
        Settings tmp = g.s;
        int num = tmp.next_number;
        build_filename(&tmp, num, preview, MAX_PATH);
        draw_text(gr, preview, (float)col + 16, (float)y + 96, (float)cw - 32, 22, 12, 0, C_MUTED, StringAlignmentNear);
    }

    /* OPTIONS */
    y += 128 + 10;
    draw_text(gr, L"OPTIONS", (float)col, (float)y, (float)cw, 18, 11, 1, C_MUTED, StringAlignmentNear);
    y += 20;
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, 88, 12);
    for (i = 7; i < 12; i++)
        draw_check(gr, &g.rcChk[i], *chk_ptr(i), chkl[i]);

    y += 88 + 8;
    draw_text(gr, g.status, (float)col, (float)y, (float)cw, 20, 12, 0, C_MUTED, StringAlignmentCenter);
    draw_btn(gr, &g.rcMinBtn, L"Minimize", C_GRAY, C_GRAYH, hover == HIT_MINBTN, 10);
    draw_btn(gr, &g.rcExit, L"Exit", C_ACCENT, C_ACCENTH, hover == HIT_EXIT, 10);

    GdipDeleteGraphics(gr);
    BitBlt(hdc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static void register_hk(void)
{
    UnregisterHotKey(g.hwnd, HOTKEY_ID);
    if (RegisterHotKey(g.hwnd, HOTKEY_ID, g.s.hotkey_mod, g.s.hotkey_vk)) {
        wchar_t hk[64], st[128];
        format_hotkey(g.s.hotkey_mod, g.s.hotkey_vk, hk, 64);
        wsprintfW(st, L"Ready — press %s to capture", hk);
        set_status(st);
    } else {
        set_status(L"Hotkey is in use — pick another");
    }
}

static void add_tray(void)
{
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd = g.hwnd;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = g.iconSm ? g.iconSm : LoadIcon(NULL, IDI_APPLICATION);
    lstrcpynW(nid.szTip, L"Snap Capture", 128);
    if (Shell_NotifyIconW(NIM_ADD, &nid))
        g.tray_added = 1;
}

static void del_tray(void)
{
    NOTIFYICONDATAW nid;
    if (!g.tray_added) return;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd = g.hwnd;
    nid.uID = TRAY_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g.tray_added = 0;
}

static void balloon(const wchar_t *title, const wchar_t *msg)
{
    NOTIFYICONDATAW nid;
    if (!g.s.show_notify || !g.tray_added) return;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd = g.hwnd;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_INFO;
    lstrcpynW(nid.szInfo, msg, 256);
    lstrcpynW(nid.szInfoTitle, title, 64);
    nid.uTimeout = 4000;
    nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void show_main(void)
{
    ShowWindow(g.hwnd, SW_SHOW);
    SetForegroundWindow(g.hwnd);
}

static void hide_main(void)
{
    ShowWindow(g.hwnd, SW_HIDE);
}

static int browse_folder(void)
{
    BROWSEINFOW bi;
    LPITEMIDLIST pidl;
    wchar_t path[MAX_PATH];
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = g.hwnd;
    bi.lpszTitle = L"Select folder for snapshots";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return 0;
    if (SHGetPathFromIDListW(pidl, path)) {
        lstrcpynW(g.s.folder, path, MAX_PATH);
        SetWindowTextW(g.edFolder, g.s.folder);
        settings_save(&g.s);
    }
    CoTaskMemFree(pidl);
    return 1;
}

static void finish_capture(HBITMAP bmp)
{
    wchar_t path[MAX_PATH], name[MAX_PATH], msg[MAX_PATH + 64];
    int num = 0, saved = 0, copied = 0;

    if (g.s.save_file) {
        if (!ensure_dir(g.s.folder)) {
            set_status(L"Could not create the save folder");
            if (bmp) DeleteObject(bmp);
            return;
        }
        num = next_free_number(&g.s, g.s.next_number);
        build_full_path(&g.s, num, path, MAX_PATH);
        build_filename(&g.s, num, name, MAX_PATH);
        if (!save_bitmap(bmp, path, g.s.format, g.s.jpeg_quality)) {
            set_status(L"Failed to save the snapshot");
            DeleteObject(bmp);
            return;
        }
        saved = 1;
        if (g.s.use_number) {
            g.s.next_number = num + 1;
            write_num(g.edNext, g.s.next_number);
        }
    }
    if (g.s.copy_clipboard)
        copied = copy_clipboard(g.hwnd, bmp);
    DeleteObject(bmp);

    settings_save(&g.s);
    if (g.s.play_sound)
        play_capture_sound();
    if (saved && copied)
        wsprintfW(msg, L"Saved %s and copied", name);
    else if (saved)
        wsprintfW(msg, L"Saved %s", name);
    else if (copied)
        wcscpy(msg, L"Copied to clipboard");
    else
        wcscpy(msg, L"Capture finished");
    set_status(msg);
    balloon(L"Snap Capture", msg);
}

static void restore_after_capture(void)
{
    g.busy = 0;
    if (g.shown_before_capture)
        show_main();
    else
        hide_main();
    InvalidateRect(g.hwnd, NULL, FALSE);
}

static void do_capture(void)
{
    HBITMAP bmp = NULL;
    RECT r;
    HWND target;

    g.busy = 1;
    InvalidateRect(g.hwnd, NULL, FALSE);

    if (g.s.hide_window)
        hide_main();
    /* let the window actually disappear */
    Sleep(120);
    UpdateWindow(GetDesktopWindow());

    if (g.s.mode == MODE_RECT) {
        if (!overlay_pick_rect(g.inst, g.s.show_crosshairs, &r)) {
            set_status(L"Capture cancelled");
            restore_after_capture();
            return;
        }
        Sleep(80);
        if (!capture_rect(&r, g.s.include_cursor, &bmp)) {
            set_status(L"Capture failed");
            restore_after_capture();
            return;
        }
    } else if (g.s.mode == MODE_WIN) {
        target = top_visible_window(g.hwnd);
        if (!capture_window(target, g.s.include_cursor, &bmp)) {
            set_status(L"Could not capture the window");
            restore_after_capture();
            return;
        }
    } else {
        if (!capture_virtual_screen(g.s.include_cursor, &bmp)) {
            set_status(L"Capture failed");
            restore_after_capture();
            return;
        }
    }

    finish_capture(bmp);
    restore_after_capture();
}

static void start_capture(void)
{
    if (g.busy) return;
    read_edits();
    settings_save(&g.s);
    g.shown_before_capture = IsWindowVisible(g.hwnd);
    if (g.s.delay_sec > 0) {
        g.countdown = g.s.delay_sec;
        g.busy = 1;
        if (g.s.hide_window)
            hide_main();
        SetTimer(g.hwnd, 2, 1000, NULL);
        {
            wchar_t b[64];
            wsprintfW(b, L"Capturing in %d…", g.countdown);
            set_status(b);
        }
        return;
    }
    do_capture();
}

static HWND make_edit(HWND parent, int id, int num)
{
    HWND h = CreateWindowExW(0, L"EDIT", L"",
                             WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP | (num ? ES_NUMBER : 0),
                             0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g.inst, NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)g.font, TRUE);
    return h;
}

static void on_click(int hit)
{
    int *p;
    if (g.capturing_hotkey && hit != HIT_HOTKEY && hit != HIT_CLOSE) {
        g.capturing_hotkey = 0;
        register_hk();
    }
    switch (hit) {
    case HIT_CLOSE:
    case HIT_EXIT:
        read_edits();
        settings_save(&g.s);
        DestroyWindow(g.hwnd);
        break;
    case HIT_MIN:
    case HIT_MINBTN:
        hide_main();
        break;
    case HIT_BROWSE:
        browse_folder();
        InvalidateRect(g.hwnd, NULL, FALSE);
        break;
    case HIT_OPEN:
        read_edits();
        ensure_dir(g.s.folder);
        ShellExecuteW(g.hwnd, L"explore", g.s.folder, NULL, NULL, SW_SHOWNORMAL);
        break;
    case HIT_HOTKEY:
        g.capturing_hotkey = 1;
        UnregisterHotKey(g.hwnd, HOTKEY_ID);
        set_status(L"Press a key combination…  (Esc to cancel)");
        SetFocus(g.hwnd);
        InvalidateRect(g.hwnd, NULL, FALSE);
        break;
    case HIT_MODE0: case HIT_MODE1: case HIT_MODE2:
        g.s.mode = hit - HIT_MODE0;
        settings_save(&g.s);
        InvalidateRect(g.hwnd, NULL, FALSE);
        break;
    case HIT_FMT0: case HIT_FMT1: case HIT_FMT2:
        g.s.format = hit - HIT_FMT0;
        settings_save(&g.s);
        InvalidateRect(g.hwnd, NULL, FALSE);
        break;
    case HIT_SEP0: case HIT_SEP1: case HIT_SEP2:
        g.s.sep = hit - HIT_SEP0;
        settings_save(&g.s);
        InvalidateRect(g.hwnd, NULL, FALSE);
        break;
    case HIT_SUP:
        read_edits();
        if (g.s.delay_sec < 100) g.s.delay_sec++;
        write_num(g.edDelay, g.s.delay_sec);
        settings_save(&g.s);
        break;
    case HIT_SDN:
        read_edits();
        if (g.s.delay_sec > 0) g.s.delay_sec--;
        write_num(g.edDelay, g.s.delay_sec);
        settings_save(&g.s);
        break;
    case HIT_QUP:
        read_edits();
        if (g.s.jpeg_quality < 100) g.s.jpeg_quality++;
        write_num(g.edQual, g.s.jpeg_quality);
        settings_save(&g.s);
        break;
    case HIT_QDN:
        read_edits();
        if (g.s.jpeg_quality > 1) g.s.jpeg_quality--;
        write_num(g.edQual, g.s.jpeg_quality);
        settings_save(&g.s);
        break;
    default:
        if (hit >= HIT_C0 && hit <= HIT_C11) {
            p = chk_ptr(hit - HIT_C0);
            if (p) {
                *p = !*p;
                if ((hit == HIT_C2 || hit == HIT_C3) &&
                    !g.s.save_file && !g.s.copy_clipboard)
                    *p = 1;
                settings_save(&g.s);
                InvalidateRect(g.hwnd, NULL, FALSE);
            }
        }
        break;
    }
}

static int accept_hotkey(UINT vk, UINT msg)
{
    UINT mod = 0;
    if (vk == VK_ESCAPE) {
        g.capturing_hotkey = 0;
        register_hk();
        InvalidateRect(g.hwnd, NULL, FALSE);
        return 1;
    }
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN ||
        vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_LCONTROL || vk == VK_RCONTROL ||
        vk == VK_LMENU || vk == VK_RMENU || vk == VK_TAB || vk == VK_CAPITAL)
        return 1;
    if (GetKeyState(VK_CONTROL) & 0x8000) mod |= MOD_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)    mod |= MOD_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)   mod |= MOD_SHIFT;
    if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000))
        mod |= MOD_WIN;
    g.s.hotkey_vk = vk;
    g.s.hotkey_mod = mod;
    g.capturing_hotkey = 0;
    settings_save(&g.s);
    register_hk();
    InvalidateRect(g.hwnd, NULL, FALSE);
    (void)msg;
    return 1;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g.hwnd = hwnd;
        apply_round_rgn(hwnd);
        layout_edits();
        add_tray();
        register_hk();
        return 0;
    case WM_NCCALCSIZE:
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_SIZE:
        apply_round_rgn(hwnd);
        layout_edits();
        return 0;
    case WM_MOUSEMOVE: {
        int h = hit_test(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (h != g.hover) {
            g.hover = h;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (h == HIT_EXIT || h == HIT_MINBTN || h == HIT_BROWSE || h == HIT_OPEN ||
            h == HIT_HOTKEY || h == HIT_CLOSE || h == HIT_MIN)
            SetCursor(LoadCursor(NULL, IDC_HAND));
        else
            SetCursor(LoadCursor(NULL, IDC_ARROW));
        {
            TRACKMOUSEEVENT tme;
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            tme.dwHoverTime = 0;
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g.hover = HIT_NONE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int h = hit_test(x, y);
        if (h == HIT_NONE && y < 40) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        g.down = h;
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONUP: {
        int h = hit_test(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        ReleaseCapture();
        if (h && h == g.down)
            on_click(h);
        g.down = HIT_NONE;
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkColor(dc, RGB(51, 51, 51));
        return (LRESULT)g.editBrush;
    }
    case WM_COMMAND:
        if (HIWORD(wp) == EN_CHANGE) {
            read_edits();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_HOTKEY:
        if (wp == HOTKEY_ID)
            start_capture();
        return 0;
    case WM_TIMER:
        if (wp == 2) {
            g.countdown--;
            if (g.countdown <= 0) {
                KillTimer(hwnd, 2);
                g.busy = 0;
                do_capture();
            } else {
                wchar_t b[64];
                wsprintfW(b, L"Capturing in %d…", g.countdown);
                set_status(b);
            }
        }
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (g.capturing_hotkey) {
            accept_hotkey((UINT)wp, msg);
            return 0;
        }
        break;
    case WM_TRAY:
        if (lp == WM_LBUTTONDBLCLK || lp == WM_LBUTTONUP)
            show_main();
        else if (lp == WM_RBUTTONUP) {
            HMENU m = CreatePopupMenu();
            POINT pt;
            GetCursorPos(&pt);
            AppendMenuW(m, MF_STRING, 1, L"Capture Now");
            AppendMenuW(m, MF_STRING, 2, L"Show");
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING, 3, L"Exit");
            SetForegroundWindow(hwnd);
            {
                int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(m);
                if (cmd == 1) start_capture();
                else if (cmd == 2) show_main();
                else if (cmd == 3) DestroyWindow(hwnd);
            }
        }
        return 0;
    case WM_CLOSE:
        read_edits();
        settings_save(&g.s);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 2);
        UnregisterHotKey(hwnd, HOTKEY_ID);
        del_tray();
        read_edits();
        settings_save(&g.s);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void dpi_aware(void)
{
    HMODULE user = GetModuleHandleW(L"user32.dll");
    typedef BOOL (WINAPI *CtxFn)(HANDLE);
    typedef HRESULT (WINAPI *AwFn)(int);
    typedef BOOL (WINAPI *DpiFn)(void);
    CtxFn ctx;
    AwFn aw;
    DpiFn dpi;
    HMODULE shcore;

    ctx = (CtxFn)GetProcAddress(user, "SetProcessDpiAwarenessContext");
    if (ctx && ctx((HANDLE)(INT_PTR)-4)) /* PER_MONITOR_AWARE_V2 */
        return;

    shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        aw = (AwFn)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (aw && aw(2) == S_OK) /* PROCESS_PER_MONITOR_DPI_AWARE */
            return;
    }

    dpi = (DpiFn)GetProcAddress(user, "SetProcessDPIAware");
    if (dpi) dpi();
}

static void set_app_id(void)
{
    typedef HRESULT (WINAPI *Fn)(const WCHAR *);
    HMODULE sh = LoadLibraryW(L"shell32.dll");
    Fn fn;
    if (!sh) return;
    fn = (Fn)GetProcAddress(sh, "SetCurrentProcessExplicitAppUserModelID");
    if (fn) fn(L"lbarsic.SnapCapture");
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show)
{
    HANDLE mtx;
    WNDCLASSW wc;
    HWND hwnd;
    MSG msg;
    INITCOMMONCONTROLSEX icc;
    int sx, sy;
    (void)prev; (void)cmd; (void)show;

    dpi_aware();
    set_app_id();

    mtx = CreateMutexW(NULL, TRUE, APP_MUTEX);
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND ex = FindWindowW(APP_WCLASS, NULL);
        if (ex) {
            ShowWindow(ex, SW_SHOW);
            SetForegroundWindow(ex);
        }
        return 0;
    }

    OleInitialize(NULL);
    memset(&icc, 0, sizeof(icc));
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    if (!gdip_init(&g_gdip)) {
        MessageBoxW(NULL, L"GDI+ is required (included with Windows XP and later).",
                    APP_TITLE, MB_ICONERROR);
        return 1;
    }

    memset(&g, 0, sizeof(g));
    g.inst = inst;
    settings_load(&g.s);
    wcscpy(g.status, L"Ready");

    g.font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                         DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    if (!g.font)
        g.font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                             DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    g.editBrush = CreateSolidBrush(RGB(51, 51, 51));
    g.iconBig = LoadIconW(inst, MAKEINTRESOURCEW(1));
    g.iconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0);
    if (!g.iconBig) g.iconBig = LoadIcon(NULL, IDI_APPLICATION);

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = g.iconBig;
    wc.lpszClassName = APP_WCLASS;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);

    sx = GetSystemMetrics(SM_CXSCREEN);
    sy = GetSystemMetrics(SM_CYSCREEN);
    hwnd = CreateWindowExW(WS_EX_APPWINDOW, APP_WCLASS, APP_TITLE,
                           WS_POPUP | WS_CLIPCHILDREN | WS_MINIMIZEBOX,
                           (sx - WIN_W) / 2, (sy - WIN_H) / 2, WIN_W, WIN_H,
                           NULL, NULL, inst, NULL);
    if (!hwnd) return 1;

    g.edFolder = make_edit(hwnd, IDC_FOLDER, 0);
    g.edPrefix = make_edit(hwnd, IDC_PREFIX, 0);
    g.edDelay  = make_edit(hwnd, IDC_DELAY, 1);
    g.edQual   = make_edit(hwnd, IDC_QUAL, 1);
    g.edDigits = make_edit(hwnd, IDC_DIGITS, 1);
    g.edNext   = make_edit(hwnd, IDC_NEXT, 1);
    SetWindowTextW(g.edFolder, g.s.folder);
    SetWindowTextW(g.edPrefix, g.s.prefix);
    sync_numbers_out();
    layout_edits();

    ShowWindow(hwnd, g.s.start_minimized ? SW_HIDE : SW_SHOW);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (g.capturing_hotkey) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    GdiplusShutdown(g_gdip);
    DeleteObject(g.font);
    DeleteObject(g.editBrush);
    OleUninitialize();
    return (int)msg.wParam;
}
