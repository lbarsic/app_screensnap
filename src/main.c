#include "snap.h"

#ifndef NOTIFYICONDATA_V2_SIZE
#ifdef _WIN64
#define NOTIFYICONDATA_V2_SIZE 952
#else
#define NOTIFYICONDATA_V2_SIZE 936
#endif
#endif

#define COL_W    640
#define TITLE_H  32
#define PAD_TOP  14
#define PAD_BOT  12
#define CARD_PAD 16
#define ROW_GAP  8
#define CTRL_H   32
#define LAB_H    14
#define SEC_H    16
#define SEC_GAP  6
#define CARD_GAP 12
#define INNER    8
#define STAT_GAP 6
#define STAT_H   18
#define CAP_H    (CARD_PAD + CTRL_H + ROW_GAP + CTRL_H + ROW_GAP + CTRL_H + CARD_PAD)
#define SAVE_H   (CARD_PAD + CTRL_H + ROW_GAP + CTRL_H + ROW_GAP + CTRL_H + CARD_PAD)
#define FILE_H   (CARD_PAD + LAB_H + 4 + CTRL_H + ROW_GAP + CTRL_H + ROW_GAP + 18 + CARD_PAD)
#define OPT_H    (CARD_PAD + CTRL_H + ROW_GAP + CTRL_H + CARD_PAD)
#define WIN_W    720
#define WIN_H    (TITLE_H + PAD_TOP \
                 + SEC_H + SEC_GAP + CAP_H + CARD_GAP \
                 + SEC_H + SEC_GAP + SAVE_H + CARD_GAP \
                 + SEC_H + SEC_GAP + FILE_H + CARD_GAP \
                 + SEC_H + SEC_GAP + OPT_H \
                 + STAT_GAP + STAT_H + PAD_BOT)
#define UI_W_DEF ((WIN_W * 84) / 100)
#define UI_H_DEF ((WIN_H * 84) / 100)
#define UI_W_MIN (WIN_W / 2)
#define UI_H_MIN (WIN_H / 2)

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
    HIT_SDN, HIT_SUP, HIT_DDN, HIT_DUP, HIT_NDN, HIT_NUP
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
    HWND edFolder, edPrefix, edDelay, edDigits, edNext;
    RECT rcClose, rcMin, rcBrowse, rcOpen, rcHotkey;
    RECT rcMode[3], rcFmt[3], rcSep[3];
    RECT rcChk[12];
    RECT rcSpin[8];
    RECT rcTitleBar, rcStatus;
    int dpi;
    int scale;
    int font_px;
} App;

static App g;
static ULONG_PTR g_gdip;

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef WM_GETDPISCALEDSIZE
#define WM_GETDPISCALEDSIZE 0x02E4
#endif
#ifndef WM_NCUAHDRAWCAPTION
#define WM_NCUAHDRAWCAPTION 0x00AE
#endif
#ifndef WM_NCUAHDRAWFRAME
#define WM_NCUAHDRAWFRAME 0x00AF
#endif

static int S(int v)
{
    int sc = g.scale > 0 ? g.scale : (g.dpi > 0 ? g.dpi : 96);
    return MulDiv(v, sc, 96);
}

static int ui_w_dip(void)
{
    int w = g.s.ui_w > 0 ? g.s.ui_w : UI_W_DEF;
    if (w < UI_W_MIN) w = UI_W_MIN;
    if (w > WIN_W * 3) w = WIN_W * 3;
    return w;
}

static int ui_h_dip(void)
{
    int h = g.s.ui_h > 0 ? g.s.ui_h : UI_H_DEF;
    if (h < UI_H_MIN) h = UI_H_MIN;
    if (h > WIN_H * 3) h = WIN_H * 3;
    return h;
}

static int ui_px_w(void)
{
    return MulDiv(ui_w_dip(), g.dpi > 0 ? g.dpi : 96, 96);
}

static int ui_px_h(void)
{
    return MulDiv(ui_h_dip(), g.dpi > 0 ? g.dpi : 96, 96);
}

static void update_scale(HWND hwnd)
{
    RECT cr;
    int sx, sy, ww, hh;
    if (hwnd) {
        GetClientRect(hwnd, &cr);
        ww = cr.right;
        hh = cr.bottom;
    } else {
        ww = ui_px_w();
        hh = ui_px_h();
    }
    if (ww < 1) ww = 1;
    if (hh < 1) hh = 1;
    sx = MulDiv(ww, 96, WIN_W);
    sy = MulDiv(hh, 96, WIN_H);
    g.scale = sx < sy ? sx : sy;
    if (g.scale < 1)
        g.scale = 1;
}

static void remember_ui_size(HWND hwnd)
{
    RECT cr;
    int dpi = g.dpi > 0 ? g.dpi : 96;
    if (!hwnd) return;
    GetClientRect(hwnd, &cr);
    if (cr.right < 32 || cr.bottom < 32) return;
    g.s.ui_w = MulDiv(cr.right, 96, dpi);
    g.s.ui_h = MulDiv(cr.bottom, 96, dpi);
    if (g.s.ui_w < UI_W_MIN) g.s.ui_w = UI_W_MIN;
    if (g.s.ui_h < UI_H_MIN) g.s.ui_h = UI_H_MIN;
}

static int system_dpi(void)
{
    HDC hdc = GetDC(NULL);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(NULL, hdc);
    return dpi > 0 ? dpi : 96;
}

static int monitor_dpi(HMONITOR mon)
{
    typedef HRESULT (WINAPI *Fn)(HMONITOR, int, UINT *, UINT *);
    static Fn fn;
    static int tried;
    UINT x = 96, y = 96;
    if (!tried) {
        HMODULE m = LoadLibraryW(L"shcore.dll");
        if (m)
            fn = (Fn)GetProcAddress(m, "GetDpiForMonitor");
        tried = 1;
    }
    if (fn && mon && fn(mon, 0, &x, &y) == S_OK && x)
        return (int)x;
    return system_dpi();
}

static int window_dpi(HWND hwnd)
{
    typedef UINT (WINAPI *Fn)(HWND);
    static Fn fn;
    static int tried;
    if (!tried) {
        fn = (Fn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
        tried = 1;
    }
    if (fn && hwnd) {
        UINT d = fn(hwnd);
        if (d)
            return (int)d;
    }
    if (hwnd)
        return monitor_dpi(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST));
    return system_dpi();
}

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

static void theme_off(HWND hwnd)
{
    typedef HRESULT (WINAPI *Fn)(HWND, LPCWSTR, LPCWSTR);
    static Fn fn;
    static int tried;
    if (!tried) {
        HMODULE m = LoadLibraryW(L"uxtheme.dll");
        if (m)
            fn = (Fn)GetProcAddress(m, "SetWindowTheme");
        tried = 1;
    }
    if (fn && hwnd)
        fn(hwnd, L"", L"");
}

static void chrome_fix(HWND hwnd)
{
    typedef HRESULT (WINAPI *Fn)(HWND, DWORD, LPCVOID, DWORD);
    static Fn set;
    static int tried;
    int v;
    DWORD none;

    theme_off(hwnd);
    if (!tried) {
        HMODULE m = LoadLibraryW(L"dwmapi.dll");
        if (m)
            set = (Fn)GetProcAddress(m, "DwmSetWindowAttribute");
        tried = 1;
    }
    if (!set || !hwnd)
        return;
    v = 1; /* DWMNCRP_DISABLED */
    set(hwnd, 2, &v, sizeof(v));
    v = 1; /* DWMWA_ALLOW_NCPAINT */
    set(hwnd, 4, &v, sizeof(v));
    v = 1; /* immersive dark mode (19/20) */
    set(hwnd, 20, &v, sizeof(v));
    set(hwnd, 19, &v, sizeof(v));
    none = 0xFFFFFFFE; /* DWMWA_COLOR_NONE */
    set(hwnd, 34, &none, sizeof(none)); /* border */
    set(hwnd, 35, &none, sizeof(none)); /* caption */
}

/* EDIT paints at the top of its HWND. Size the HWND to the font and
   center it in the field so the text sits on the vertical midline. */
static void place(HWND h, const RECT *r, int hpad)
{
    TEXTMETRICW tm;
    HDC hdc;
    HFONT old;
    int fh, top, height, boxh;

    boxh = r->bottom - r->top;
    fh = g.font_px > 0 ? g.font_px : 13;
    hdc = GetDC(h);
    old = (HFONT)SelectObject(hdc, g.font);
    if (GetTextMetricsW(hdc, &tm) && tm.tmHeight > 0)
        fh = tm.tmHeight;
    if (old)
        SelectObject(hdc, old);
    ReleaseDC(h, hdc);

    height = fh + 2;
    if (height > boxh - 2)
        height = boxh - 2;
    if (height < 8)
        height = (boxh > 10) ? boxh - 4 : boxh;
    top = r->top + (boxh - height) / 2;
    SetWindowPos(h, NULL, r->left + hpad, top,
                 (r->right - r->left) - hpad * 2, height, SWP_NOZORDER);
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
    HRGN round, bottom, rgn;
    int rr, w, h;
    GetWindowRect(hwnd, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    if (w < 8 || h < 8)
        return;
    rr = S(16);
    if (rr < 8) rr = 8;
    if (rr * 2 > w) rr = w / 2;
    if (rr * 2 > h) rr = h / 2;
    round = CreateRoundRectRgn(0, 0, w + 1, h + 1, rr, rr);
    /* Square the bottom so the usual bottom-right resize corner is hittable. */
    bottom = CreateRectRgn(0, h - rr, w + 1, h + 1);
    rgn = CreateRectRgn(0, 0, 0, 0);
    CombineRgn(rgn, round, bottom, RGN_OR);
    DeleteObject(round);
    DeleteObject(bottom);
    SetWindowRgn(hwnd, rgn, TRUE);
    chrome_fix(hwnd);
}

static void recreate_font(void)
{
    HFONT f;
    int px = S(13);
    if (px < 8) px = 8;
    g.font_px = px;
    f = CreateFontW(-px, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                    DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    if (!f)
        f = CreateFontW(-px, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                        DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    if (g.font)
        DeleteObject(g.font);
    g.font = f;
    if (g.edFolder) SendMessageW(g.edFolder, WM_SETFONT, (WPARAM)f, TRUE);
    if (g.edPrefix) SendMessageW(g.edPrefix, WM_SETFONT, (WPARAM)f, TRUE);
    if (g.edDelay)  SendMessageW(g.edDelay,  WM_SETFONT, (WPARAM)f, TRUE);
    if (g.edDigits) SendMessageW(g.edDigits, WM_SETFONT, (WPARAM)f, TRUE);
    if (g.edNext)   SendMessageW(g.edNext,   WM_SETFONT, (WPARAM)f, TRUE);
}

static void maybe_recreate_font(void)
{
    int px = S(13);
    if (px < 8) px = 8;
    if (g.font && px == g.font_px)
        return;
    recreate_font();
}

static void apply_dpi(HWND hwnd, int dpi, const RECT *pos)
{
    int x, y, w, h;
    if (dpi < 96)
        dpi = 96;
    g.dpi = dpi;
    if (pos) {
        MONITORINFO mi;
        HMONITOR mon;
        x = pos->left;
        y = pos->top;
        w = pos->right - pos->left;
        h = pos->bottom - pos->top;
        mi.cbSize = sizeof(mi);
        mon = MonitorFromRect(pos, MONITOR_DEFAULTTONEAREST);
        if (GetMonitorInfo(mon, &mi)) {
            if (w > mi.rcWork.right - mi.rcWork.left)
                w = mi.rcWork.right - mi.rcWork.left;
            if (h > mi.rcWork.bottom - mi.rcWork.top)
                h = mi.rcWork.bottom - mi.rcWork.top;
            if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
            if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;
            if (x < mi.rcWork.left) x = mi.rcWork.left;
            if (y < mi.rcWork.top) y = mi.rcWork.top;
        }
        SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        w = ui_px_w();
        h = ui_px_h();
        SetWindowPos(hwnd, NULL, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    update_scale(hwnd);
    maybe_recreate_font();
}

/* Recompute edit positions from current layout constants. */
static void layout_edits(void)
{
    RECT cr, rf, rp, rd, rdig, rnext;
    int col, cw, y, cy, bw, right;
    GetClientRect(g.hwnd, &cr);
    col = (cr.right - S(COL_W)) / 2;
    if (col < S(16)) col = S(16);
    cw = S(COL_W);
    right = col + cw - S(CARD_PAD);

    g.rcTitleBar = R(0, 0, cr.right, S(TITLE_H));
    g.rcClose = R(cr.right - S(46), 0, S(46), S(TITLE_H));
    g.rcMin = R(cr.right - S(92), 0, S(46), S(TITLE_H));

    y = S(TITLE_H) + S(PAD_TOP) + S(SEC_H) + S(SEC_GAP); /* capture card */

    bw = (cw - S(CARD_PAD) * 2 - S(INNER) * 2) / 3;
    cy = y + S(CARD_PAD);
    g.rcMode[0] = R(col + S(CARD_PAD), cy, bw, S(CTRL_H));
    g.rcMode[1] = R(col + S(CARD_PAD) + bw + S(INNER), cy, bw, S(CTRL_H));
    g.rcMode[2] = R(col + S(CARD_PAD) + (bw + S(INNER)) * 2, cy, bw, S(CTRL_H));

    cy += S(CTRL_H) + S(ROW_GAP);
    g.rcChk[0] = R(col + S(CARD_PAD), cy, S(168), S(CTRL_H));
    g.rcChk[1] = R(col + S(CARD_PAD) + S(180), cy, S(280), S(CTRL_H));

    cy += S(CTRL_H) + S(ROW_GAP);
    g.rcHotkey = R(col + S(CARD_PAD) + S(56), cy, S(148), S(CTRL_H));
    {
        int unitw = S(32), plus = S(28), minus = S(28), field = S(52), gap = S(4);
        g.rcSpin[2] = R(right - unitw - plus, cy, plus, S(CTRL_H));
        g.rcSpin[0] = R(right - unitw - plus - gap - field, cy, field, S(CTRL_H));
        g.rcSpin[1] = R(right - unitw - plus - gap - field - gap - minus, cy, minus, S(CTRL_H));
    }
    rd = g.rcSpin[0];

    y += S(CAP_H) + S(CARD_GAP) + S(SEC_H) + S(SEC_GAP); /* save card */
    cy = y + S(CARD_PAD);
    g.rcOpen   = R(right - S(80), cy, S(80), S(CTRL_H));
    g.rcBrowse = R(right - S(80) - S(INNER) - S(84), cy, S(84), S(CTRL_H));
    rf = R(col + S(CARD_PAD), cy, g.rcBrowse.left - S(INNER) - (col + S(CARD_PAD)), S(CTRL_H));

    cy += S(CTRL_H) + S(ROW_GAP);
    bw = S(80);
    g.rcFmt[0] = R(col + S(CARD_PAD), cy, bw, S(CTRL_H));
    g.rcFmt[1] = R(col + S(CARD_PAD) + bw + S(INNER), cy, bw, S(CTRL_H));
    g.rcFmt[2] = R(col + S(CARD_PAD) + (bw + S(INNER)) * 2, cy, bw, S(CTRL_H));

    cy += S(CTRL_H) + S(ROW_GAP);
    g.rcChk[2] = R(col + S(CARD_PAD), cy, S(140), S(CTRL_H));
    g.rcChk[3] = R(col + S(CARD_PAD) + S(156), cy, S(200), S(CTRL_H));

    y += S(SAVE_H) + S(CARD_GAP) + S(SEC_H) + S(SEC_GAP); /* file card */
    cy = y + S(CARD_PAD) + S(LAB_H) + S(4);
    rnext = R(right - S(80), cy, S(80), S(CTRL_H));
    rdig  = R(rnext.left - S(12) - S(56), cy, S(56), S(CTRL_H));
    g.rcChk[4] = R(rdig.left - S(12) - S(92), cy, S(92), S(CTRL_H));
    rp = R(col + S(CARD_PAD), cy, g.rcChk[4].left - S(12) - (col + S(CARD_PAD)), S(CTRL_H));
    g.rcSpin[6] = rdig;
    g.rcSpin[7] = rnext;

    cy += S(CTRL_H) + S(ROW_GAP);
    g.rcChk[5] = R(col + S(CARD_PAD), cy, S(80), S(CTRL_H));
    g.rcChk[6] = R(col + S(CARD_PAD) + S(88), cy, S(80), S(CTRL_H));
    {
        int sx = g.rcChk[6].right + S(14) + S(70);
        g.rcSep[0] = R(sx, cy, S(44), S(CTRL_H));
        g.rcSep[1] = R(sx + S(44) + S(6), cy, S(56), S(CTRL_H));
        g.rcSep[2] = R(sx + S(44) + S(6) + S(56) + S(6), cy, S(40), S(CTRL_H));
    }

    y += S(FILE_H) + S(CARD_GAP) + S(SEC_H) + S(SEC_GAP); /* options card */
    cy = y + S(CARD_PAD);
    memset(&g.rcChk[7], 0, sizeof(g.rcChk[7]));
    g.rcChk[8]  = R(col + S(CARD_PAD), cy, S(176), S(CTRL_H));
    g.rcChk[9]  = R(col + S(CARD_PAD) + S(188), cy, S(140), S(CTRL_H));
    g.rcChk[10] = R(col + S(CARD_PAD) + S(340), cy, S(200), S(CTRL_H));
    cy += S(CTRL_H) + S(ROW_GAP);
    g.rcChk[11] = R(col + S(CARD_PAD), cy, cw - S(CARD_PAD) * 2, S(CTRL_H));

    y += S(OPT_H) + S(STAT_GAP);
    g.rcStatus = R(col, y, cw, S(STAT_H));

    if (g.edFolder) place(g.edFolder, &rf, S(8));
    if (g.edPrefix) place(g.edPrefix, &rp, S(8));
    if (g.edDelay)  place(g.edDelay,  &rd, S(4));
    if (g.edDigits) place(g.edDigits, &rdig, S(4));
    if (g.edNext)   place(g.edNext,   &rnext, S(4));
}

static int hit_test(int x, int y)
{
    int i;
    if (in_rect(&g.rcClose, x, y)) return HIT_CLOSE;
    if (in_rect(&g.rcMin, x, y)) return HIT_MIN;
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
    if (in_rect(&g.rcSpin[1], x, y)) return HIT_SDN;
    if (in_rect(&g.rcSpin[2], x, y)) return HIT_SUP;
    return HIT_NONE;
}

static LRESULT nc_hit(HWND hwnd, LPARAM lp)
{
    POINT pt;
    RECT cr;
    int grip, corner, left, right, top, bottom;

    pt.x = GET_X_LPARAM(lp);
    pt.y = GET_Y_LPARAM(lp);
    ScreenToClient(hwnd, &pt);
    GetClientRect(hwnd, &cr);

    if (in_rect(&g.rcClose, pt.x, pt.y) || in_rect(&g.rcMin, pt.x, pt.y))
        return HTCLIENT;

    grip = S(8);
    if (grip < 8) grip = 8;
    corner = S(18);
    if (corner < 16) corner = 16;

    left = pt.x < grip;
    right = pt.x >= cr.right - grip;
    top = pt.y < grip;
    bottom = pt.y >= cr.bottom - grip;

    if (pt.x >= cr.right - corner && pt.y >= cr.bottom - corner)
        return HTBOTTOMRIGHT;
    if (top && left) return HTTOPLEFT;
    if (top && right) return HTTOPRIGHT;
    if (bottom && left) return HTBOTTOMLEFT;
    if (bottom && right) return HTBOTTOMRIGHT;
    if (left) return HTLEFT;
    if (right) return HTRIGHT;
    if (top) return HTTOP;
    if (bottom) return HTBOTTOM;
    if (pt.y >= 0 && pt.y < S(TITLE_H))
        return HTCAPTION;
    return HTCLIENT;
}

static void draw_check(GpGraphics *gr, const RECT *r, int on, const wchar_t *label)
{
    float box = (float)S(18);
    float x = (float)r->left;
    float y = (float)r->top + ((r->bottom - r->top) - box) / 2.0f;
    fill_round_rect(gr, on ? C_ACCENT : C_ENTRY, x, y, box, box, (float)S(5));
    if (on) {
        GpPen *pen = NULL;
        GdipCreatePen1(0xFFFFFFFF, (float)S(2), UnitPixel, &pen);
        GdipDrawLine(gr, pen, x + box * 0.22f, y + box * 0.50f, x + box * 0.39f, y + box * 0.72f);
        GdipDrawLine(gr, pen, x + box * 0.39f, y + box * 0.72f, x + box * 0.78f, y + box * 0.28f);
        GdipDeletePen(pen);
    } else {
        draw_round_rect(gr, 0xFF555555, 1, x, y, box, box, (float)S(5));
    }
    draw_text(gr, label, x + box + (float)S(8), (float)r->top, (float)(r->right - r->left) - box - (float)S(8),
              (float)(r->bottom - r->top), (float)S(13), 0, C_TEXT, StringAlignmentNear);
}

static void draw_radio(GpGraphics *gr, const RECT *r, int on, const wchar_t *label, int hover)
{
    float x = (float)r->left, y = (float)r->top;
    float w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
    fill_round_rect(gr, hover ? C_GRAYH : C_GRAY, x, y, w, h, (float)S(8));
    {
        GpBrush *b = NULL;
        float d = (float)S(14);
        GdipCreateSolidFill(on ? C_ACCENT : 0xFF6B6B6B, &b);
        GdipFillEllipse(gr, b, x + (float)S(12), y + h / 2 - d / 2, d, d);
        GdipDeleteBrush(b);
        if (on) {
            float d2 = (float)S(6);
            GdipCreateSolidFill(0xFFFFFFFF, &b);
            GdipFillEllipse(gr, b, x + (float)S(12) + (d - d2) / 2, y + h / 2 - d2 / 2, d2, d2);
            GdipDeleteBrush(b);
        }
    }
    draw_text(gr, label, x + (float)S(32), y, w - (float)S(40), h, (float)S(13), 0, C_TEXT, StringAlignmentNear);
}

static void draw_btn(GpGraphics *gr, const RECT *r, const wchar_t *label, ARGB bg, ARGB hover, int is_hover, int radius)
{
    float x = (float)r->left, y = (float)r->top;
    float w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
    fill_round_rect(gr, is_hover ? hover : bg, x, y, w, h, (float)S(radius));
    draw_text(gr, label, x, y, w, h, (float)S(13), 1, C_TEXT, StringAlignmentCenter);
}

static void draw_entry_bg(GpGraphics *gr, const RECT *r)
{
    fill_round_rect(gr, C_ENTRY, (float)r->left, (float)r->top,
                    (float)(r->right - r->left), (float)(r->bottom - r->top), (float)S(8));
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
    int col, cw, y;
    wchar_t hk[64], preview[MAX_PATH], delay_lab[] = L"Delay";
    int i, hover;
    RECT rdig, rnext, rd, rtmp;
    const wchar_t *modes[3] = { L"Full screen", L"Active window", L"Rectangle" };
    const wchar_t *fmts[3] = { L"PNG", L"JPEG", L"BMP" };
    const wchar_t *seps[3] = { L"_", L"space", L"-" };
    const wchar_t *chkl[12] = {
        L"Include cursor", L"Hide window while capturing", L"Save to file",
        L"Copy to clipboard", L"Number", L"Date", L"Time",
        L"", L"Start minimized", L"Play sound",
        L"Show notification", L"Show crosshairs in Rectangle Mode"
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
        GdipFillRectangle(gr, b, 0, 0, (float)cr.right, (float)S(TITLE_H));
        GdipDeleteBrush(b);
        GdipCreateSolidFill(C_DIMLINE, &b);
        GdipFillRectangle(gr, b, 0, (float)(S(TITLE_H) - 1), (float)cr.right, 1);
        GdipDeleteBrush(b);
    }

    col = (cr.right - S(COL_W)) / 2;
    if (col < S(16)) col = S(16);
    cw = S(COL_W);
    hover = g.hover;

    draw_text(gr, APP_TITLE, (float)S(16), 0, (float)S(280), (float)S(TITLE_H), (float)S(13), 1, C_TEXT, StringAlignmentNear);
    {
        GpBrush *b = NULL;
        ARGB mc = hover == HIT_MIN ? C_GRAYH : C_TITLE;
        ARGB cc = hover == HIT_CLOSE ? C_RED : C_TITLE;
        GdipCreateSolidFill(mc, &b);
        GdipFillRectangle(gr, b, (float)g.rcMin.left, 0, (float)S(46), (float)S(TITLE_H));
        GdipDeleteBrush(b);
        GdipCreateSolidFill(cc, &b);
        GdipFillRectangle(gr, b, (float)g.rcClose.left, 0, (float)S(46), (float)S(TITLE_H));
        GdipDeleteBrush(b);
    }
    draw_text(gr, L"–", (float)g.rcMin.left, 0, (float)S(46), (float)S(TITLE_H), (float)S(16), 0, C_MUTED, StringAlignmentCenter);
    draw_text(gr, L"×", (float)g.rcClose.left, 0, (float)S(46), (float)S(TITLE_H), (float)S(16), 0,
              hover == HIT_CLOSE ? C_TEXT : C_MUTED, StringAlignmentCenter);

    /* CAPTURE */
    y = S(TITLE_H) + S(PAD_TOP);
    draw_text(gr, L"CAPTURE", (float)col, (float)y, (float)cw, (float)S(SEC_H), (float)S(11), 1, C_MUTED, StringAlignmentNear);
    y += S(SEC_H) + S(SEC_GAP);
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, (float)S(CAP_H), (float)S(12));
    for (i = 0; i < 3; i++)
        draw_radio(gr, &g.rcMode[i], g.s.mode == i, modes[i], hover == HIT_MODE0 + i);
    draw_check(gr, &g.rcChk[0], g.s.include_cursor, chkl[0]);
    draw_check(gr, &g.rcChk[1], g.s.hide_window, chkl[1]);
    format_hotkey(g.s.hotkey_mod, g.s.hotkey_vk, hk, 64);
    if (g.capturing_hotkey)
        wcscpy(hk, L"Press a key…");
    draw_text(gr, L"Hotkey", (float)(g.rcHotkey.left - S(56)), (float)g.rcHotkey.top,
              (float)S(52), (float)S(CTRL_H), (float)S(12), 0, C_MUTED, StringAlignmentFar);
    draw_btn(gr, &g.rcHotkey, hk, C_GRAY, C_GRAYH, hover == HIT_HOTKEY, 8);
    rd = g.rcSpin[0];
    draw_text(gr, delay_lab, (float)(g.rcSpin[1].left - S(52)), (float)rd.top, (float)S(48), (float)S(CTRL_H), (float)S(12), 0, C_MUTED, StringAlignmentFar);
    draw_spin_btn(gr, &g.rcSpin[1], L"−", hover == HIT_SDN);
    draw_entry_bg(gr, &rd);
    draw_spin_btn(gr, &g.rcSpin[2], L"+", hover == HIT_SUP);
    draw_text(gr, L"sec", (float)g.rcSpin[2].right, (float)rd.top,
              (float)S(32), (float)S(CTRL_H), (float)S(12), 0, C_MUTED, StringAlignmentCenter);

    /* SAVE TO */
    y += S(CAP_H) + S(CARD_GAP);
    draw_text(gr, L"SAVE TO", (float)col, (float)y, (float)cw, (float)S(SEC_H), (float)S(11), 1, C_MUTED, StringAlignmentNear);
    y += S(SEC_H) + S(SEC_GAP);
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, (float)S(SAVE_H), (float)S(12));
    rtmp = R(col + S(CARD_PAD), g.rcBrowse.top,
             g.rcBrowse.left - S(INNER) - (col + S(CARD_PAD)), S(CTRL_H));
    draw_entry_bg(gr, &rtmp);
    draw_btn(gr, &g.rcBrowse, L"Browse…", C_GRAY, C_GRAYH, hover == HIT_BROWSE, 8);
    draw_btn(gr, &g.rcOpen, L"Open", C_GRAY, C_GRAYH, hover == HIT_OPEN, 8);
    for (i = 0; i < 3; i++)
        draw_radio(gr, &g.rcFmt[i], g.s.format == i, fmts[i], hover == HIT_FMT0 + i);
    draw_check(gr, &g.rcChk[2], g.s.save_file, chkl[2]);
    draw_check(gr, &g.rcChk[3], g.s.copy_clipboard, chkl[3]);

    /* FILE NAME */
    y += S(SAVE_H) + S(CARD_GAP);
    draw_text(gr, L"FILE NAME", (float)col, (float)y, (float)cw, (float)S(SEC_H), (float)S(11), 1, C_MUTED, StringAlignmentNear);
    y += S(SEC_H) + S(SEC_GAP);
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, (float)S(FILE_H), (float)S(12));
    rdig = g.rcSpin[6];
    rnext = g.rcSpin[7];
    draw_text(gr, L"Text", (float)(col + S(CARD_PAD)), (float)(rdig.top - S(LAB_H) - S(2)),
              (float)S(80), (float)S(LAB_H), (float)S(11), 0, C_MUTED, StringAlignmentNear);
    rtmp = R(col + S(CARD_PAD), rdig.top, g.rcChk[4].left - S(12) - (col + S(CARD_PAD)), S(CTRL_H));
    draw_entry_bg(gr, &rtmp);
    draw_check(gr, &g.rcChk[4], g.s.use_number, chkl[4]);
    draw_text(gr, L"Digits", (float)rdig.left, (float)(rdig.top - S(LAB_H) - S(2)),
              (float)(rdig.right - rdig.left), (float)S(LAB_H), (float)S(11), 0, C_MUTED, StringAlignmentCenter);
    draw_entry_bg(gr, &rdig);
    draw_text(gr, L"Start From", (float)rnext.left, (float)(rnext.top - S(LAB_H) - S(2)),
              (float)(rnext.right - rnext.left), (float)S(LAB_H), (float)S(11), 0, C_MUTED, StringAlignmentCenter);
    draw_entry_bg(gr, &rnext);
    draw_check(gr, &g.rcChk[5], g.s.use_date, chkl[5]);
    draw_check(gr, &g.rcChk[6], g.s.use_time, chkl[6]);
    draw_text(gr, L"Separator", (float)(g.rcChk[6].right + S(14)), (float)g.rcSep[0].top,
              (float)S(66), (float)S(CTRL_H), (float)S(12), 0, C_MUTED, StringAlignmentNear);
    for (i = 0; i < 3; i++)
        draw_btn(gr, &g.rcSep[i], seps[i],
                 g.s.sep == i ? C_ACCENT : C_GRAY, g.s.sep == i ? C_ACCENTH : C_GRAYH,
                 hover == HIT_SEP0 + i, 8);
    {
        Settings tmp = g.s;
        wchar_t line[MAX_PATH + 16];
        build_filename(&tmp, tmp.next_number, preview, MAX_PATH);
        wsprintfW(line, L"Preview  %s", preview);
        draw_text(gr, line, (float)(col + S(CARD_PAD)), (float)(g.rcChk[5].bottom + S(4)),
                  (float)(cw - S(CARD_PAD) * 2), (float)S(16), (float)S(12), 0, C_MUTED, StringAlignmentNear);
    }

    /* OPTIONS */
    y += S(FILE_H) + S(CARD_GAP);
    draw_text(gr, L"OPTIONS", (float)col, (float)y, (float)cw, (float)S(SEC_H), (float)S(11), 1, C_MUTED, StringAlignmentNear);
    y += S(SEC_H) + S(SEC_GAP);
    fill_round_rect(gr, C_CARD, (float)col, (float)y, (float)cw, (float)S(OPT_H), (float)S(12));
    for (i = 8; i < 12; i++)
        draw_check(gr, &g.rcChk[i], *chk_ptr(i), chkl[i]);

    draw_text(gr, g.status, (float)g.rcStatus.left, (float)g.rcStatus.top,
              (float)(g.rcStatus.right - g.rcStatus.left), (float)S(STAT_H),
              (float)S(12), 0, C_MUTED, StringAlignmentCenter);

    {
        GpPen *pen = NULL;
        float x = (float)cr.right - 3.0f, y = (float)cr.bottom - 3.0f;
        int k, step = S(4);
        if (step < 3) step = 3;
        GdipCreatePen1(0xFF6B6B6B, 1.5f, UnitPixel, &pen);
        for (k = 0; k < 3; k++) {
            float o = (float)((k + 1) * step);
            GdipDrawLine(gr, pen, x - o, y, x, y - o);
        }
        GdipDeletePen(pen);
    }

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
    lstrcpynW(nid.szTip, L"SnipCap", 128);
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
        if (!save_bitmap(bmp, path, g.s.format)) {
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
    balloon(L"SnipCap", msg);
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
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                             (num ? (ES_NUMBER | ES_CENTER) : ES_AUTOHSCROLL),
                             0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g.inst, NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)g.font, TRUE);
    SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
    theme_off(h);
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
        read_edits();
        settings_save(&g.s);
        DestroyWindow(g.hwnd);
        break;
    case HIT_MIN:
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
        {
            int d = window_dpi(hwnd);
            if (d != g.dpi && d >= 96)
                apply_dpi(hwnd, d, NULL);
        }
        update_scale(hwnd);
        maybe_recreate_font();
        apply_round_rgn(hwnd);
        chrome_fix(hwnd);
        layout_edits();
        add_tray();
        register_hk();
        return 0;
    case WM_GETDPISCALEDSIZE: {
        SIZE *sz = (SIZE *)lp;
        int dpi = (int)wp;
        if (dpi < 96) dpi = 96;
        sz->cx = MulDiv(ui_w_dip(), dpi, 96);
        sz->cy = MulDiv(ui_h_dip(), dpi, 96);
        return TRUE;
    }
    case WM_DPICHANGED: {
        apply_dpi(hwnd, (int)HIWORD(wp), (const RECT *)lp);
        apply_round_rgn(hwnd);
        layout_edits();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        int dpi = g.dpi > 0 ? g.dpi : 96;
        MONITORINFO mi;
        HMONITOR mon;
        mmi->ptMinTrackSize.x = MulDiv(UI_W_MIN, dpi, 96);
        mmi->ptMinTrackSize.y = MulDiv(UI_H_MIN, dpi, 96);
        if (hwnd) {
            mi.cbSize = sizeof(mi);
            mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            if (GetMonitorInfo(mon, &mi)) {
                mmi->ptMaxTrackSize.x = mi.rcWork.right - mi.rcWork.left;
                mmi->ptMaxTrackSize.y = mi.rcWork.bottom - mi.rcWork.top;
            }
        }
        return 0;
    }
    case WM_NCHITTEST:
        return nc_hit(hwnd, lp);
    case WM_NCCALCSIZE:
        return 0;
    case WM_NCACTIVATE:
        /* lParam -1: apply active state without painting the default frame. */
        DefWindowProcW(hwnd, msg, wp, (LPARAM)-1);
        return TRUE;
    case WM_NCPAINT:
        return 0;
    case WM_NCUAHDRAWCAPTION:
    case WM_NCUAHDRAWFRAME:
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_SIZE:
        update_scale(hwnd);
        maybe_recreate_font();
        apply_round_rgn(hwnd);
        layout_edits();
        return 0;
    case WM_EXITSIZEMOVE:
        remember_ui_size(hwnd);
        settings_save(&g.s);
        return 0;
    case WM_MOUSEMOVE: {
        int h = hit_test(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (h != g.hover) {
            g.hover = h;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (h == HIT_BROWSE || h == HIT_OPEN ||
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
        if (h == HIT_NONE && y < S(TITLE_H)) {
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
        remember_ui_size(hwnd);
        settings_save(&g.s);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 2);
        UnregisterHotKey(hwnd, HOTKEY_ID);
        del_tray();
        read_edits();
        remember_ui_size(hwnd);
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
    if (fn) fn(L"lbarsic.SnipCap");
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
    /* Previous first-run defaults were 70% of 720x812 / 720x768. Treat those
       as unset so this build's 84% default is used until the user resizes. */
    if (g.s.ui_w == (720 * 7) / 10 &&
        (g.s.ui_h == (812 * 7) / 10 ||
         g.s.ui_h == (768 * 7) / 10 ||
         g.s.ui_h == (760 * 7) / 10)) {
        g.s.ui_w = 0;
        g.s.ui_h = 0;
    }
    wcscpy(g.status, L"Ready");
    {
        POINT pt;
        GetCursorPos(&pt);
        g.dpi = monitor_dpi(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST));
        if (g.dpi < 96) g.dpi = 96;
    }
    update_scale(NULL);
    recreate_font();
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

    {
        POINT pt;
        MONITORINFO mi;
        int ww = ui_px_w(), hh = ui_px_h(), x, y;
        GetCursorPos(&pt);
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi)) {
            sx = mi.rcWork.right - mi.rcWork.left;
            sy = mi.rcWork.bottom - mi.rcWork.top;
            if (ww > sx) ww = sx;
            if (hh > sy) hh = sy;
            x = mi.rcWork.left + (sx - ww) / 2;
            y = mi.rcWork.top + (sy - hh) / 2;
        } else {
            sx = GetSystemMetrics(SM_CXSCREEN);
            sy = GetSystemMetrics(SM_CYSCREEN);
            x = (sx - ww) / 2;
            y = (sy - hh) / 2;
        }
        hwnd = CreateWindowExW(WS_EX_APPWINDOW, APP_WCLASS, APP_TITLE,
                               WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN | WS_MINIMIZEBOX,
                               x, y, ww, hh,
                               NULL, NULL, inst, NULL);
    }
    if (!hwnd) return 1;

    g.edFolder = make_edit(hwnd, IDC_FOLDER, 0);
    g.edPrefix = make_edit(hwnd, IDC_PREFIX, 0);
    g.edDelay  = make_edit(hwnd, IDC_DELAY, 1);
    g.edDigits = make_edit(hwnd, IDC_DIGITS, 1);
    g.edNext   = make_edit(hwnd, IDC_NEXT, 1);
    SetWindowTextW(g.edFolder, g.s.folder);
    SetWindowTextW(g.edPrefix, g.s.prefix);
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif
    SendMessageW(g.edPrefix, EM_SETCUEBANNER, TRUE, (LPARAM)L"Prefix");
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
