#include "snap.h"

static const CLSID EncoderPng  = {0x557CF406,0x1A04,0x11D3,{0x9A,0x73,0x00,0x00,0xF8,0x1E,0xF3,0x2E}};
static const CLSID EncoderJpeg = {0x557CF401,0x1A04,0x11D3,{0x9A,0x73,0x00,0x00,0xF8,0x1E,0xF3,0x2E}};
static const CLSID EncoderBmp  = {0x557CF400,0x1A04,0x11D3,{0x9A,0x73,0x00,0x00,0xF8,0x1E,0xF3,0x2E}};
static const GUID  EncoderQuality = {0x1D5BE4B5,0xFA4A,0x452D,{0x9C,0xDD,0x5D,0xB3,0x51,0x05,0xE7,0xEB}};

int gdip_init(ULONG_PTR *token)
{
    GdiplusStartupInput in;
    memset(&in, 0, sizeof(in));
    in.GdiplusVersion = 1;
    return GdiplusStartup(token, &in, NULL) == GpOk;
}

static void add_round_rect(GpPath *p, float x, float y, float w, float h, float r)
{
    if (r < 0.5f) r = 0.5f;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    GdipAddPathArc(p, x,         y,         r * 2, r * 2, 180, 90);
    GdipAddPathArc(p, x + w - r * 2, y,         r * 2, r * 2, 270, 90);
    GdipAddPathArc(p, x + w - r * 2, y + h - r * 2, r * 2, r * 2,   0, 90);
    GdipAddPathArc(p, x,         y + h - r * 2, r * 2, r * 2,  90, 90);
    GdipClosePathFigure(p);
}

void fill_round_rect(GpGraphics *g, ARGB color, float x, float y, float w, float h, float r)
{
    GpPath *path = NULL;
    GpBrush *br = NULL;
    if (w < 1 || h < 1) return;
    GdipCreatePath(FillModeAlternate, &path);
    add_round_rect(path, x, y, w, h, r);
    GdipCreateSolidFill(color, &br);
    GdipFillPath(g, br, path);
    GdipDeleteBrush(br);
    GdipDeletePath(path);
}

void draw_round_rect(GpGraphics *g, ARGB color, float width, float x, float y, float w, float h, float r)
{
    GpPath *path = NULL;
    GpPen *pen = NULL;
    if (w < 1 || h < 1) return;
    GdipCreatePath(FillModeAlternate, &path);
    add_round_rect(path, x, y, w, h, r);
    GdipCreatePen1(color, width, UnitPixel, &pen);
    GdipSetPenLineJoin(pen, 2); /* round */
    GdipDrawPath(g, pen, path);
    GdipDeletePen(pen);
    GdipDeletePath(path);
}

void draw_text(GpGraphics *g, const wchar_t *s, float x, float y, float w, float h,
               float size, int bold, ARGB color, int align)
{
    GpFontFamily *fam = NULL;
    GpFont *font = NULL;
    GpStringFormat *sf = NULL;
    GpBrush *br = NULL;
    GpRectF rc;
    if (!s) return;
    rc.X = x; rc.Y = y; rc.Width = w; rc.Height = h;
    if (GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &fam) != GpOk || !fam) {
        if (GdipCreateFontFamilyFromName(L"Tahoma", NULL, &fam) != GpOk || !fam)
            GdipGetGenericFontFamilySansSerif(&fam);
    }
    if (!fam) return;
    GdipCreateFont(fam, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel, &font);
    GdipCreateStringFormat(0, LANG_NEUTRAL, &sf);
    GdipSetStringFormatAlign(sf, align);
    GdipSetStringFormatLineAlign(sf, StringAlignmentCenter);
    GdipCreateSolidFill(color, &br);
    GdipDrawString(g, s, -1, font, &rc, sf, br);
    GdipDeleteBrush(br);
    GdipDeleteStringFormat(sf);
    GdipDeleteFont(font);
    GdipDeleteFontFamily(fam);
}

typedef struct {
    RECT r;
    int any;
} MonitorUnion;

static BOOL CALLBACK union_monitors(HMONITOR mon, HDC hdc, LPRECT rc, LPARAM lp)
{
    MONITORINFO mi;
    MonitorUnion *u = (MonitorUnion *)lp;
    (void)hdc;
    (void)rc;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfo(mon, &mi))
        return TRUE;
    if (!u->any) {
        u->r = mi.rcMonitor;
        u->any = 1;
    } else {
        if (mi.rcMonitor.left   < u->r.left)   u->r.left   = mi.rcMonitor.left;
        if (mi.rcMonitor.top    < u->r.top)    u->r.top    = mi.rcMonitor.top;
        if (mi.rcMonitor.right  > u->r.right)  u->r.right  = mi.rcMonitor.right;
        if (mi.rcMonitor.bottom > u->r.bottom) u->r.bottom = mi.rcMonitor.bottom;
    }
    return TRUE;
}

static void virtual_origin(int *x, int *y, int *w, int *h)
{
    MonitorUnion u;
    memset(&u, 0, sizeof(u));
    EnumDisplayMonitors(NULL, NULL, union_monitors, (LPARAM)&u);
    if (u.any) {
        *x = u.r.left;
        *y = u.r.top;
        *w = u.r.right - u.r.left;
        *h = u.r.bottom - u.r.top;
    } else {
        *x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        *y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        *w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        *h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    }
    if (*w <= 0) *w = GetSystemMetrics(SM_CXSCREEN);
    if (*h <= 0) *h = GetSystemMetrics(SM_CYSCREEN);
}

#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif

static int window_frame_rect(HWND hwnd, RECT *r)
{
    typedef HRESULT (WINAPI *DwmAttrFn)(HWND, DWORD, PVOID, DWORD);
    static DwmAttrFn fn;
    static int tried;

    if (!tried) {
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm)
            fn = (DwmAttrFn)GetProcAddress(dwm, "DwmGetWindowAttribute");
        tried = 1;
    }
    if (fn && fn(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, r, sizeof(*r)) == S_OK) {
        if (r->right > r->left && r->bottom > r->top)
            return 1;
    }
    return GetWindowRect(hwnd, r);
}

static void blit_cursor(HDC hdc, int ox, int oy)
{
    CURSORINFO ci;
    ICONINFO ii;
    ci.cbSize = sizeof(ci);
    if (!GetCursorInfo(&ci) || ci.flags != CURSOR_SHOWING || !ci.hCursor)
        return;
    memset(&ii, 0, sizeof(ii));
    if (GetIconInfo(ci.hCursor, &ii)) {
        DrawIconEx(hdc,
                   ci.ptScreenPos.x - ox - (int)ii.xHotspot,
                   ci.ptScreenPos.y - oy - (int)ii.yHotspot,
                   ci.hCursor, 0, 0, 0, NULL, DI_NORMAL);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
    } else {
        DrawIconEx(hdc, ci.ptScreenPos.x - ox, ci.ptScreenPos.y - oy,
                   ci.hCursor, 0, 0, 0, NULL, DI_NORMAL);
    }
}

int capture_rect(const RECT *r, int include_cursor, HBITMAP *out)
{
    HDC scr, mem;
    HBITMAP dib, old;
    BITMAPINFO bmi;
    void *bits;
    int x, y, w, h;

    x = r->left;
    y = r->top;
    w = r->right - r->left;
    h = r->bottom - r->top;
    if (w < 1 || h < 1) return 0;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    scr = GetDC(NULL);
    mem = CreateCompatibleDC(scr);
    dib = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dib) {
        DeleteDC(mem);
        ReleaseDC(NULL, scr);
        return 0;
    }
    old = (HBITMAP)SelectObject(mem, dib);
    BitBlt(mem, 0, 0, w, h, scr, x, y, SRCCOPY);
    if (include_cursor)
        blit_cursor(mem, x, y);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(NULL, scr);
    *out = dib;
    return 1;
}

int capture_virtual_screen(int include_cursor, HBITMAP *out)
{
    RECT r;
    int x, y, w, h;
    virtual_origin(&x, &y, &w, &h);
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    return capture_rect(&r, include_cursor, out);
}

int capture_window(HWND hwnd, int include_cursor, HBITMAP *out)
{
    RECT r;
    if (!hwnd || !IsWindow(hwnd)) return 0;
    if (IsIconic(hwnd))
        ShowWindow(hwnd, SW_RESTORE);
    window_frame_rect(hwnd, &r);
    return capture_rect(&r, include_cursor, out);
}

HWND top_visible_window(HWND exclude)
{
    HWND w = GetForegroundWindow();
    if (w && w != exclude && IsWindowVisible(w) && GetWindow(w, GW_OWNER) == NULL)
        return w;
    w = GetTopWindow(NULL);
    while (w) {
        if (w != exclude && IsWindowVisible(w) && GetWindow(w, GW_OWNER) == NULL) {
            LONG ex = GetWindowLong(w, GWL_EXSTYLE);
            if (!(ex & WS_EX_TOOLWINDOW) && GetWindowTextLengthW(w) > 0)
                return w;
        }
        w = GetWindow(w, GW_HWNDNEXT);
    }
    return GetDesktopWindow();
}

int save_bitmap(HBITMAP hbmp, const wchar_t *path, int format)
{
    GpBitmap *bm = NULL;
    const CLSID *clsid = &EncoderPng;
    GpEncoderParameters params;
    ULONG quality = 90; /* GDI+ "high" — typical Windows screenshot quality */
    GpStatus st;

    if (GdipCreateBitmapFromHBITMAP(hbmp, NULL, &bm) != GpOk || !bm)
        return 0;

    if (format == FMT_JPEG) clsid = &EncoderJpeg;
    else if (format == FMT_BMP) clsid = &EncoderBmp;

    if (format == FMT_JPEG) {
        params.Count = 1;
        params.Parameter[0].Guid = EncoderQuality;
        params.Parameter[0].NumberOfValues = 1;
        params.Parameter[0].Type = EncoderParameterValueTypeLong;
        params.Parameter[0].Value = &quality;
        st = GdipSaveImageToFile((GpImage *)bm, path, clsid, &params);
    } else {
        st = GdipSaveImageToFile((GpImage *)bm, path, clsid, NULL);
    }
    GdipDisposeImage((GpImage *)bm);
    return st == GpOk;
}

static HGLOBAL png_hglobal(HBITMAP hbmp)
{
    GpBitmap *bm = NULL;
    IStream *stm = NULL;
    HGLOBAL hg = NULL, copy = NULL;
    LARGE_INTEGER zero;
    ULARGE_INTEGER end;
    SIZE_T sz;
    void *src, *dst;

    if (GdipCreateBitmapFromHBITMAP(hbmp, NULL, &bm) != GpOk || !bm)
        return NULL;
    if (CreateStreamOnHGlobal(NULL, TRUE, &stm) != S_OK || !stm) {
        GdipDisposeImage((GpImage *)bm);
        return NULL;
    }
    if (GdipSaveImageToStream((GpImage *)bm, stm, &EncoderPng, NULL) != GpOk) {
        stm->lpVtbl->Release(stm);
        GdipDisposeImage((GpImage *)bm);
        return NULL;
    }
    GdipDisposeImage((GpImage *)bm);
    zero.QuadPart = 0;
    if (stm->lpVtbl->Seek(stm, zero, STREAM_SEEK_END, &end) != S_OK) {
        stm->lpVtbl->Release(stm);
        return NULL;
    }
    sz = (SIZE_T)end.QuadPart;
    if (sz < 8 || stm->lpVtbl->Seek(stm, zero, STREAM_SEEK_SET, NULL) != S_OK ||
        GetHGlobalFromStream(stm, &hg) != S_OK || !hg) {
        stm->lpVtbl->Release(stm);
        return NULL;
    }
    copy = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sz);
    src = GlobalLock(hg);
    dst = copy ? GlobalLock(copy) : NULL;
    if (src && dst)
        memcpy(dst, src, sz);
    if (src) GlobalUnlock(hg);
    if (dst) GlobalUnlock(copy);
    stm->lpVtbl->Release(stm);
    if (!src || !dst) {
        if (copy) GlobalFree(copy);
        return NULL;
    }
    return copy;
}

int copy_clipboard(HWND owner, HBITMAP hbmp)
{
    BITMAP bm;
    BITMAPINFO bmi;
    HDC hdc, srcdc, dstdc;
    HBITMAP ddb = NULL, oldsrc, olddst;
    HGLOBAL hdib = NULL, hpng = NULL;
    unsigned char *dest;
    int stride, imgsize, i;
    UINT cf_png;

    if (!hbmp || !GetObject(hbmp, sizeof(bm), &bm) || bm.bmWidth < 1 || bm.bmHeight < 1)
        return 0;

    stride = ((bm.bmWidth * 24 + 31) / 32) * 4;
    imgsize = stride * bm.bmHeight;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = bm.bmWidth;
    bmi.bmiHeader.biHeight = bm.bmHeight; /* bottom-up — required by CF_DIB consumers */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    hdc = GetDC(NULL);
    hdib = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE,
                       sizeof(BITMAPINFOHEADER) + (SIZE_T)imgsize);
    if (!hdib) {
        ReleaseDC(NULL, hdc);
        return 0;
    }
    dest = (unsigned char *)GlobalLock(hdib);
    memcpy(dest, &bmi.bmiHeader, sizeof(BITMAPINFOHEADER));
    if (!GetDIBits(hdc, hbmp, 0, bm.bmHeight, dest + sizeof(BITMAPINFOHEADER),
                   &bmi, DIB_RGB_COLORS)) {
        GlobalUnlock(hdib);
        GlobalFree(hdib);
        ReleaseDC(NULL, hdc);
        return 0;
    }
    GlobalUnlock(hdib);

    srcdc = CreateCompatibleDC(hdc);
    dstdc = CreateCompatibleDC(hdc);
    ddb = CreateCompatibleBitmap(hdc, bm.bmWidth, bm.bmHeight);
    oldsrc = (HBITMAP)SelectObject(srcdc, hbmp);
    olddst = (HBITMAP)SelectObject(dstdc, ddb);
    BitBlt(dstdc, 0, 0, bm.bmWidth, bm.bmHeight, srcdc, 0, 0, SRCCOPY);
    SelectObject(srcdc, oldsrc);
    SelectObject(dstdc, olddst);
    DeleteDC(srcdc);
    DeleteDC(dstdc);
    ReleaseDC(NULL, hdc);

    hpng = png_hglobal(hbmp);

    for (i = 0; i < 10; i++) {
        if (OpenClipboard(owner))
            break;
        Sleep(20);
    }
    if (i >= 10) {
        GlobalFree(hdib);
        if (ddb) DeleteObject(ddb);
        if (hpng) GlobalFree(hpng);
        return 0;
    }

    EmptyClipboard();
    if (SetClipboardData(CF_DIB, hdib))
        hdib = NULL;
    if (ddb && SetClipboardData(CF_BITMAP, ddb))
        ddb = NULL;
    cf_png = RegisterClipboardFormatW(L"PNG");
    if (hpng && cf_png && SetClipboardData(cf_png, hpng))
        hpng = NULL;
    CloseClipboard();

    if (hdib) GlobalFree(hdib);
    if (ddb) DeleteObject(ddb);
    if (hpng) GlobalFree(hpng);
    return 1;
}

void play_capture_sound(void)
{
    PlaySoundW(L"SystemNotification", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP);
}

/* ── Region overlay ──────────────────────────────────────────────────────── */

typedef struct Overlay {
    HWND hwnd;
    int vx, vy, vw, vh;
    int dragging, done, ok;
    int x0, y0, x1, y1;
    int mx, my;
    int crosshairs;
    BYTE *bits;
    int stride;
    GpBitmap *bmp;
    HINSTANCE inst;
} Overlay;

static Overlay g_ov;

static void ov_norm_rect(RECT *r)
{
    int l = g_ov.x0 < g_ov.x1 ? g_ov.x0 : g_ov.x1;
    int t = g_ov.y0 < g_ov.y1 ? g_ov.y0 : g_ov.y1;
    int rt = g_ov.x0 > g_ov.x1 ? g_ov.x0 : g_ov.x1;
    int b = g_ov.y0 > g_ov.y1 ? g_ov.y0 : g_ov.y1;
    r->left = l; r->top = t; r->right = rt; r->bottom = b;
}

static void ov_paint(void)
{
    GpGraphics *g = NULL;
    GpBrush *dim = NULL, *clear = NULL;
    GpPen *pen = NULL, *hair = NULL;
    POINT pt;
    SIZE sz;
    POINT src;
    BLENDFUNCTION bf;
    HDC hdcScreen, hdcMem;
    HBITMAP dib, old;
    BITMAPINFO bmi;
    void *dibits;
    RECT sel;
    int has_sel;

    if (!g_ov.bmp) return;
    GdipGetImageGraphicsContext((GpImage *)g_ov.bmp, &g);
    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
    GdipSetCompositingMode(g, CompositingModeSourceCopy);
    GdipCreateSolidFill(0x99000000, &dim);
    GdipFillRectangle(g, dim, 0, 0, (float)g_ov.vw, (float)g_ov.vh);
    GdipDeleteBrush(dim);

    has_sel = g_ov.dragging || g_ov.ok;
    if (has_sel) {
        ov_norm_rect(&sel);
        if (sel.right - sel.left > 1 && sel.bottom - sel.top > 1) {
            GdipCreateSolidFill(0x00000000, &clear);
            GdipFillRectangle(g, clear, (float)sel.left, (float)sel.top,
                              (float)(sel.right - sel.left), (float)(sel.bottom - sel.top));
            GdipDeleteBrush(clear);
            GdipSetCompositingMode(g, CompositingModeSourceOver);
            GdipCreatePen1(0xFF3B82F6, 2.0f, UnitPixel, &pen);
            GdipDrawRectangle(g, pen, (float)sel.left + 1, (float)sel.top + 1,
                              (float)(sel.right - sel.left - 2), (float)(sel.bottom - sel.top - 2));
            GdipDeletePen(pen);
        }
    }

    GdipSetCompositingMode(g, CompositingModeSourceOver);
    if (g_ov.crosshairs) {
        GdipCreatePen1(0xCC60A5FA, 1.0f, UnitPixel, &hair);
        GdipDrawLine(g, hair, (float)g_ov.mx, 0, (float)g_ov.mx, (float)g_ov.vh);
        GdipDrawLine(g, hair, 0, (float)g_ov.my, (float)g_ov.vw, (float)g_ov.my);
        GdipDeletePen(hair);
    }

    /* size label */
    if (g_ov.dragging) {
        wchar_t lab[64];
        ov_norm_rect(&sel);
        wsprintfW(lab, L"%d × %d", sel.right - sel.left, sel.bottom - sel.top);
        fill_round_rect(g, 0xE11E293B, (float)g_ov.mx + 16, (float)g_ov.my + 16, 96, 28, 8);
        draw_text(g, lab, (float)g_ov.mx + 16, (float)g_ov.my + 16, 96, 28, 12, 1, 0xFFFFFFFF, StringAlignmentCenter);
    }

    GdipDeleteGraphics(g);

    hdcScreen = GetDC(NULL);
    hdcMem = CreateCompatibleDC(hdcScreen);
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_ov.vw;
    bmi.bmiHeader.biHeight = -g_ov.vh;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    dib = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &dibits, NULL, 0);
    if (dib && dibits && g_ov.bits) {
        memcpy(dibits, g_ov.bits, (size_t)g_ov.stride * g_ov.vh);
        old = (HBITMAP)SelectObject(hdcMem, dib);
        pt.x = g_ov.vx; pt.y = g_ov.vy;
        sz.cx = g_ov.vw; sz.cy = g_ov.vh;
        src.x = 0; src.y = 0;
        bf.BlendOp = AC_SRC_OVER;
        bf.BlendFlags = 0;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        UpdateLayeredWindow(g_ov.hwnd, hdcScreen, &pt, &sz, hdcMem, &src, 0, &bf, ULW_ALPHA);
        SelectObject(hdcMem, old);
    }
    if (dib) DeleteObject(dib);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
}

static LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_LBUTTONDOWN:
        g_ov.dragging = 1;
        g_ov.x0 = g_ov.x1 = GET_X_LPARAM(lp);
        g_ov.y0 = g_ov.y1 = GET_Y_LPARAM(lp);
        SetCapture(hwnd);
        ov_paint();
        return 0;
    case WM_MOUSEMOVE:
        g_ov.mx = GET_X_LPARAM(lp);
        g_ov.my = GET_Y_LPARAM(lp);
        if (g_ov.dragging) {
            g_ov.x1 = g_ov.mx;
            g_ov.y1 = g_ov.my;
        }
        ov_paint();
        return 0;
    case WM_LBUTTONUP:
        if (g_ov.dragging) {
            g_ov.x1 = GET_X_LPARAM(lp);
            g_ov.y1 = GET_Y_LPARAM(lp);
            g_ov.dragging = 0;
            ReleaseCapture();
            {
                RECT s;
                ov_norm_rect(&s);
                if (s.right - s.left >= 4 && s.bottom - s.top >= 4) {
                    g_ov.ok = 1;
                    g_ov.done = 1;
                    DestroyWindow(hwnd);
                } else {
                    ov_paint();
                }
            }
        }
        return 0;
    case WM_RBUTTONDOWN:
    case WM_KEYDOWN:
        if (msg == WM_RBUTTONDOWN || wp == VK_ESCAPE) {
            g_ov.ok = 0;
            g_ov.done = 1;
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_DESTROY:
        g_ov.done = 1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int overlay_pick_rect(HINSTANCE inst, int crosshairs, RECT *out)
{
    WNDCLASSW wc;
    MSG msg;
    POINT cur;

    memset(&g_ov, 0, sizeof(g_ov));
    g_ov.inst = inst;
    g_ov.crosshairs = crosshairs;
    virtual_origin(&g_ov.vx, &g_ov.vy, &g_ov.vw, &g_ov.vh);
    GetCursorPos(&cur);
    g_ov.mx = cur.x - g_ov.vx;
    g_ov.my = cur.y - g_ov.vy;

    g_ov.stride = g_ov.vw * 4;
    g_ov.bits = (BYTE *)calloc((size_t)g_ov.stride * g_ov.vh, 1);
    if (!g_ov.bits) return 0;
    if (GdipCreateBitmapFromScan0(g_ov.vw, g_ov.vh, g_ov.stride,
                                  PixelFormat32bppPARGB, g_ov.bits, &g_ov.bmp) != GpOk) {
        free(g_ov.bits);
        return 0;
    }

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = OverlayProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_CROSS);
    wc.lpszClassName = APP_OCLASS;
    RegisterClassW(&wc);

    g_ov.hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        APP_OCLASS, L"", WS_POPUP,
        g_ov.vx, g_ov.vy, g_ov.vw, g_ov.vh,
        NULL, NULL, inst, NULL);
    if (!g_ov.hwnd) {
        GdipDisposeImage((GpImage *)g_ov.bmp);
        free(g_ov.bits);
        return 0;
    }
    ShowWindow(g_ov.hwnd, SW_SHOW);
    SetForegroundWindow(g_ov.hwnd);
    SetFocus(g_ov.hwnd);
    ov_paint();

    while (!g_ov.done && GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_ov.ok) {
        RECT s;
        ov_norm_rect(&s);
        out->left = s.left + g_ov.vx;
        out->top = s.top + g_ov.vy;
        out->right = s.right + g_ov.vx;
        out->bottom = s.bottom + g_ov.vy;
    }

    if (g_ov.bmp) GdipDisposeImage((GpImage *)g_ov.bmp);
    free(g_ov.bits);
    g_ov.bmp = NULL;
    g_ov.bits = NULL;
    return g_ov.ok;
}
