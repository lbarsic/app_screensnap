#ifndef SNAP_H
#define SNAP_H

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0501
#define WINVER       0x0501
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <ole2.h>
#include <mmsystem.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APP_TITLE        L"SnipCap"
#define APP_MUTEX        L"Local\\lbarsic.SnipCap"
#define APP_WCLASS       L"SnipCapMain"
#define APP_OCLASS       L"SnipCapOverlay"
#define HOTKEY_ID        1
#define WM_TRAY          (WM_APP + 1)
#define WM_APP_CAPTURE   (WM_APP + 2)
#define TRAY_ID          1

#define MODE_FULL  0
#define MODE_WIN   1
#define MODE_RECT  2

#define FMT_PNG    0
#define FMT_JPEG   1
#define FMT_BMP    2

#define SEP_UNDERSCORE 0
#define SEP_SPACE      1
#define SEP_DASH       2

typedef struct Settings {
    int  mode;
    int  include_cursor;
    int  hide_window;
    int  delay_sec;
    UINT hotkey_vk;
    UINT hotkey_mod;

    wchar_t folder[MAX_PATH];
    int  format;
    int  save_file;
    int  copy_clipboard;

    wchar_t prefix[64];
    int  use_number;
    int  digits;
    int  next_number;
    int  use_date;
    int  use_time;
    int  sep;

    int  minimize_tray;
    int  start_minimized;
    int  play_sound;
    int  show_notify;
    int  show_crosshairs;

    /* Client size in 96-DPI DIPs. 0 = first-run default (70% of design). */
    int  ui_w;
    int  ui_h;
} Settings;

void settings_defaults(Settings *s);
void settings_path(wchar_t *out, int n);
void settings_load(Settings *s);
void settings_save(const Settings *s);

void exe_dir(wchar_t *out, int n);
int  ensure_dir(const wchar_t *path);
void sanitize_filename(wchar_t *s);
void sep_str(int sep, wchar_t *out);
void build_filename(const Settings *s, int number, wchar_t *name, int n);
void build_full_path(const Settings *s, int number, wchar_t *out, int n);
int  next_free_number(const Settings *s, int start);
void format_hotkey(UINT mod, UINT vk, wchar_t *out, int n);

int  capture_rect(const RECT *r, int include_cursor, HBITMAP *out);
int  capture_virtual_screen(int include_cursor, HBITMAP *out);
int  capture_window(HWND hwnd, int include_cursor, HBITMAP *out);
HWND top_visible_window(HWND exclude);
int  save_bitmap(HBITMAP hbmp, const wchar_t *path, int format);
int  copy_clipboard(HWND owner, HBITMAP hbmp);
void play_capture_sound(void);

int  overlay_pick_rect(HINSTANCE inst, int crosshairs, RECT *out);

/* GDI+ (flat C API) */
typedef int GpStatus;
typedef void GpGraphics;
typedef void GpPen;
typedef void GpBrush;
typedef void GpPath;
typedef void GpFont;
typedef void GpFontFamily;
typedef void GpStringFormat;
typedef void GpImage;
typedef void GpBitmap;
typedef DWORD ARGB;

typedef struct { float X, Y, Width, Height; } GpRectF;

typedef struct {
    UINT32 GdiplusVersion;
    void  *DebugEventCallback;
    BOOL   SuppressBackgroundThread;
    BOOL   SuppressExternalCodecs;
} GdiplusStartupInput;

#ifndef EncoderParameterValueTypeLong
#define EncoderParameterValueTypeLong 4
#endif

typedef struct {
    GUID  Guid;
    ULONG NumberOfValues;
    ULONG Type;
    void *Value;
} GpEncoderParameter;

typedef struct {
    UINT Count;
    GpEncoderParameter Parameter[1];
} GpEncoderParameters;

#define GpOk 0
#define SmoothingModeAntiAlias 4
#define UnitPixel 2
#define FontStyleRegular 0
#define FontStyleBold 1
#define StringAlignmentNear 0
#define StringAlignmentCenter 1
#define StringAlignmentFar 2
#define FillModeAlternate 0
#define CompositingModeSourceOver 0
#define CompositingModeSourceCopy 1
#define PixelFormat32bppARGB 0x26200A
#define PixelFormat32bppPARGB 0xE200B
#define TextRenderingHintClearTypeGridFit 5
#define TextRenderingHintAntiAlias 4

#ifdef _WIN64
#define GDIPCALL
#else
#define GDIPCALL __stdcall
#endif

GpStatus GDIPCALL GdiplusStartup(ULONG_PTR *t, const GdiplusStartupInput *in, void *out);
void     GDIPCALL GdiplusShutdown(ULONG_PTR t);
GpStatus GDIPCALL GdipCreateFromHDC(HDC hdc, GpGraphics **g);
GpStatus GDIPCALL GdipDeleteGraphics(GpGraphics *g);
GpStatus GDIPCALL GdipSetSmoothingMode(GpGraphics *g, int mode);
GpStatus GDIPCALL GdipSetTextRenderingHint(GpGraphics *g, int hint);
GpStatus GDIPCALL GdipSetCompositingMode(GpGraphics *g, int mode);
GpStatus GDIPCALL GdipCreateSolidFill(ARGB c, GpBrush **b);
GpStatus GDIPCALL GdipDeleteBrush(GpBrush *b);
GpStatus GDIPCALL GdipCreatePen1(ARGB c, float w, int unit, GpPen **p);
GpStatus GDIPCALL GdipDeletePen(GpPen *p);
GpStatus GDIPCALL GdipSetPenLineJoin(GpPen *p, int join);
GpStatus GDIPCALL GdipFillRectangle(GpGraphics *g, GpBrush *b, float x, float y, float w, float h);
GpStatus GDIPCALL GdipDrawRectangle(GpGraphics *g, GpPen *p, float x, float y, float w, float h);
GpStatus GDIPCALL GdipDrawLine(GpGraphics *g, GpPen *p, float x1, float y1, float x2, float y2);
GpStatus GDIPCALL GdipFillEllipse(GpGraphics *g, GpBrush *b, float x, float y, float w, float h);
GpStatus GDIPCALL GdipDrawEllipse(GpGraphics *g, GpPen *p, float x, float y, float w, float h);
GpStatus GDIPCALL GdipCreatePath(int mode, GpPath **p);
GpStatus GDIPCALL GdipDeletePath(GpPath *p);
GpStatus GDIPCALL GdipAddPathArc(GpPath *p, float x, float y, float w, float h, float start, float sweep);
GpStatus GDIPCALL GdipClosePathFigure(GpPath *p);
GpStatus GDIPCALL GdipFillPath(GpGraphics *g, GpBrush *b, GpPath *p);
GpStatus GDIPCALL GdipDrawPath(GpGraphics *g, GpPen *pen, GpPath *p);
GpStatus GDIPCALL GdipCreateFontFamilyFromName(const WCHAR *n, void *col, GpFontFamily **f);
GpStatus GDIPCALL GdipDeleteFontFamily(GpFontFamily *f);
GpStatus GDIPCALL GdipGetGenericFontFamilySansSerif(GpFontFamily **f);
GpStatus GDIPCALL GdipCreateFont(const GpFontFamily *f, float size, int style, int unit, GpFont **font);
GpStatus GDIPCALL GdipDeleteFont(GpFont *f);
GpStatus GDIPCALL GdipCreateStringFormat(int flags, LANGID lang, GpStringFormat **sf);
GpStatus GDIPCALL GdipDeleteStringFormat(GpStringFormat *sf);
GpStatus GDIPCALL GdipSetStringFormatAlign(GpStringFormat *sf, int a);
GpStatus GDIPCALL GdipSetStringFormatLineAlign(GpStringFormat *sf, int a);
GpStatus GDIPCALL GdipDrawString(GpGraphics *g, const WCHAR *s, int len, const GpFont *font,
                                 const GpRectF *layout, const GpStringFormat *sf, const GpBrush *b);
GpStatus GDIPCALL GdipCreateBitmapFromHBITMAP(HBITMAP hb, HPALETTE pal, GpBitmap **bm);
GpStatus GDIPCALL GdipCreateBitmapFromScan0(int w, int h, int stride, int fmt, BYTE *scan0, GpBitmap **bm);
GpStatus GDIPCALL GdipGetImageGraphicsContext(GpImage *img, GpGraphics **g);
GpStatus GDIPCALL GdipDisposeImage(GpImage *img);
GpStatus GDIPCALL GdipSaveImageToFile(GpImage *img, const WCHAR *path, const CLSID *clsid,
                                      const GpEncoderParameters *params);
GpStatus GDIPCALL GdipSaveImageToStream(GpImage *img, void *stream, const CLSID *clsid,
                                        const GpEncoderParameters *params);

int  gdip_init(ULONG_PTR *token);
void fill_round_rect(GpGraphics *g, ARGB color, float x, float y, float w, float h, float r);
void draw_round_rect(GpGraphics *g, ARGB color, float width, float x, float y, float w, float h, float r);
void draw_text(GpGraphics *g, const wchar_t *s, float x, float y, float w, float h,
               float size, int bold, ARGB color, int align);

#endif
