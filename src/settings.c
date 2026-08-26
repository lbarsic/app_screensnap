#include "snap.h"

void exe_dir(wchar_t *out, int n)
{
    wchar_t *slash;
    GetModuleFileNameW(NULL, out, n);
    slash = wcsrchr(out, L'\\');
    if (slash)
        *slash = 0;
}

void settings_path(wchar_t *out, int n)
{
    exe_dir(out, n);
    wcsncat(out, L"\\SnipCap.ini", n - (int)wcslen(out) - 1);
}

void settings_defaults(Settings *s)
{
    memset(s, 0, sizeof(*s));
    s->mode = MODE_FULL;
    s->include_cursor = 1;
    s->hide_window = 1;
    s->delay_sec = 0;
    s->hotkey_vk = VK_F6;
    s->hotkey_mod = 0;
    s->format = FMT_PNG;
    s->save_file = 1;
    s->copy_clipboard = 0;
    wcscpy(s->prefix, L"Snap");
    s->use_number = 1;
    s->digits = 3;
    s->next_number = 1;
    s->use_date = 0;
    s->use_time = 0;
    s->sep = SEP_UNDERSCORE;
    s->minimize_tray = 1;
    s->start_minimized = 0;
    s->play_sound = 1;
    s->show_notify = 1;
    s->show_crosshairs = 1;

    exe_dir(s->folder, MAX_PATH);
    wcsncat(s->folder, L"\\Snapshots", MAX_PATH - (int)wcslen(s->folder) - 1);
}

static int ini_int(const wchar_t *path, const wchar_t *key, int def)
{
    return GetPrivateProfileIntW(L"Snap", key, def, path);
}

static void ini_str(const wchar_t *path, const wchar_t *key, wchar_t *out, int n, const wchar_t *def)
{
    GetPrivateProfileStringW(L"Snap", key, def, out, n, path);
}

static void ini_put_int(const wchar_t *path, const wchar_t *key, int v)
{
    wchar_t buf[32];
    wsprintfW(buf, L"%d", v);
    WritePrivateProfileStringW(L"Snap", key, buf, path);
}

void settings_load(Settings *s)
{
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    settings_defaults(s);
    settings_path(path, MAX_PATH);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        exe_dir(path, MAX_PATH);
        wcsncat(path, L"\\Snap_Capture.ini", MAX_PATH - (int)wcslen(path) - 1);
    }

    s->mode = ini_int(path, L"Mode", s->mode);
    if (s->mode < 0 || s->mode > 2) s->mode = MODE_FULL;
    s->include_cursor = ini_int(path, L"Cursor", s->include_cursor) ? 1 : 0;
    s->hide_window = ini_int(path, L"HideWindow", s->hide_window) ? 1 : 0;
    s->delay_sec = ini_int(path, L"Delay", s->delay_sec);
    if (s->delay_sec < 0) s->delay_sec = 0;
    if (s->delay_sec > 100) s->delay_sec = 100;
    s->hotkey_vk = (UINT)ini_int(path, L"HotkeyVk", (int)s->hotkey_vk);
    s->hotkey_mod = (UINT)ini_int(path, L"HotkeyMod", (int)s->hotkey_mod);
    if (s->hotkey_vk == 0) s->hotkey_vk = VK_F6;

    ini_str(path, L"Folder", tmp, MAX_PATH, s->folder);
    if (tmp[0]) lstrcpynW(s->folder, tmp, MAX_PATH);

    s->format = ini_int(path, L"Format", s->format);
    if (s->format < 0 || s->format > 2) s->format = FMT_PNG;
    s->save_file = ini_int(path, L"SaveFile", s->save_file) ? 1 : 0;
    s->copy_clipboard = ini_int(path, L"Clipboard", s->copy_clipboard) ? 1 : 0;
    if (!s->save_file && !s->copy_clipboard)
        s->save_file = 1;

    ini_str(path, L"Prefix", tmp, 64, s->prefix);
    lstrcpynW(s->prefix, tmp, 64);
    sanitize_filename(s->prefix);

    s->use_number = ini_int(path, L"UseNumber", s->use_number) ? 1 : 0;
    s->digits = ini_int(path, L"Digits", s->digits);
    if (s->digits < 1) s->digits = 1;
    if (s->digits > 8) s->digits = 8;
    s->next_number = ini_int(path, L"NextNumber", s->next_number);
    if (s->next_number < 1) s->next_number = 1;
    s->use_date = ini_int(path, L"UseDate", s->use_date) ? 1 : 0;
    s->use_time = ini_int(path, L"UseTime", s->use_time) ? 1 : 0;
    s->sep = ini_int(path, L"Separator", s->sep);
    if (s->sep < 0 || s->sep > 2) s->sep = SEP_UNDERSCORE;

    s->minimize_tray = ini_int(path, L"Tray", s->minimize_tray) ? 1 : 0;
    s->start_minimized = ini_int(path, L"StartMinimized", s->start_minimized) ? 1 : 0;
    s->play_sound = ini_int(path, L"Sound", s->play_sound) ? 1 : 0;
    s->show_notify = ini_int(path, L"Notify", s->show_notify) ? 1 : 0;
    s->show_crosshairs = ini_int(path, L"Crosshairs", s->show_crosshairs) ? 1 : 0;
    s->ui_w = ini_int(path, L"UiWidth", 0);
    s->ui_h = ini_int(path, L"UiHeight", 0);
}

void settings_save(const Settings *s)
{
    wchar_t path[MAX_PATH];
    settings_path(path, MAX_PATH);
    ini_put_int(path, L"Mode", s->mode);
    ini_put_int(path, L"Cursor", s->include_cursor);
    ini_put_int(path, L"HideWindow", s->hide_window);
    ini_put_int(path, L"Delay", s->delay_sec);
    ini_put_int(path, L"HotkeyVk", (int)s->hotkey_vk);
    ini_put_int(path, L"HotkeyMod", (int)s->hotkey_mod);
    WritePrivateProfileStringW(L"Snap", L"Folder", s->folder, path);
    ini_put_int(path, L"Format", s->format);
    ini_put_int(path, L"SaveFile", s->save_file);
    ini_put_int(path, L"Clipboard", s->copy_clipboard);
    WritePrivateProfileStringW(L"Snap", L"Prefix", s->prefix, path);
    ini_put_int(path, L"UseNumber", s->use_number);
    ini_put_int(path, L"Digits", s->digits);
    ini_put_int(path, L"NextNumber", s->next_number);
    ini_put_int(path, L"UseDate", s->use_date);
    ini_put_int(path, L"UseTime", s->use_time);
    ini_put_int(path, L"Separator", s->sep);
    ini_put_int(path, L"Tray", s->minimize_tray);
    ini_put_int(path, L"StartMinimized", s->start_minimized);
    ini_put_int(path, L"Sound", s->play_sound);
    ini_put_int(path, L"Notify", s->show_notify);
    ini_put_int(path, L"Crosshairs", s->show_crosshairs);
    if (s->ui_w > 0)
        ini_put_int(path, L"UiWidth", s->ui_w);
    if (s->ui_h > 0)
        ini_put_int(path, L"UiHeight", s->ui_h);
}

int ensure_dir(const wchar_t *path)
{
    DWORD a;
    if (!path || !path[0]) return 0;
    a = GetFileAttributesW(path);
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY))
        return 1;
    return CreateDirectoryW(path, NULL) ? 1 : 0;
}

void sanitize_filename(wchar_t *s)
{
    wchar_t *p;
    for (p = s; *p; p++) {
        if (wcschr(L"<>:\"/\\|?*", *p))
            *p = L'_';
    }
    while (*s == L' ' || *s == L'.')
        memmove(s, s + 1, (wcslen(s) + 1) * sizeof(wchar_t));
}

void sep_str(int sep, wchar_t *out)
{
    out[0] = (sep == SEP_SPACE) ? L' ' : (sep == SEP_DASH) ? L'-' : L'_';
    out[1] = 0;
}

static void append_part(wchar_t *name, int n, const wchar_t *part, const wchar_t *sep, int *first)
{
    if (!part || !part[0]) return;
    if (!*first)
        wcsncat(name, sep, n - (int)wcslen(name) - 1);
    wcsncat(name, part, n - (int)wcslen(name) - 1);
    *first = 0;
}

void build_filename(const Settings *s, int number, wchar_t *name, int n)
{
    wchar_t sep[2], num[16], dt[16], tm[16];
    SYSTEMTIME st;
    int first = 1;
    const wchar_t *ext = L".png";

    name[0] = 0;
    sep_str(s->sep, sep);
    GetLocalTime(&st);

    append_part(name, n, s->prefix, sep, &first);

    if (s->use_number) {
        wchar_t fmt[16];
        wsprintfW(fmt, L"%%0%dd", s->digits);
        wsprintfW(num, fmt, number);
        append_part(name, n, num, sep, &first);
    }
    if (s->use_date) {
        wsprintfW(dt, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
        append_part(name, n, dt, sep, &first);
    }
    if (s->use_time) {
        wsprintfW(tm, L"%02d-%02d-%02d", st.wHour, st.wMinute, st.wSecond);
        append_part(name, n, tm, sep, &first);
    }
    if (!name[0])
        wcscpy(name, L"Snap");

    if (s->format == FMT_JPEG) ext = L".jpg";
    else if (s->format == FMT_BMP) ext = L".bmp";
    wcsncat(name, ext, n - (int)wcslen(name) - 1);
}

void build_full_path(const Settings *s, int number, wchar_t *out, int n)
{
    wchar_t name[MAX_PATH];
    build_filename(s, number, name, MAX_PATH);
    lstrcpynW(out, s->folder, n);
    wcsncat(out, L"\\", n - (int)wcslen(out) - 1);
    wcsncat(out, name, n - (int)wcslen(out) - 1);
}

int next_free_number(const Settings *s, int start)
{
    wchar_t path[MAX_PATH];
    int n = start < 1 ? 1 : start;
    if (!s->use_number) {
        build_full_path(s, n, path, MAX_PATH);
        if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
            return n;
        /* append (2), (3) handled by caller using number anyway */
        while (n < 1000000) {
            build_full_path(s, n, path, MAX_PATH);
            if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
                return n;
            n++;
        }
        return n;
    }
    while (n < 100000000) {
        build_full_path(s, n, path, MAX_PATH);
        if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
            return n;
        n++;
    }
    return n;
}

void format_hotkey(UINT mod, UINT vk, wchar_t *out, int n)
{
    wchar_t buf[64];
    buf[0] = 0;
    if (mod & MOD_CONTROL) wcscat(buf, L"Ctrl+");
    if (mod & MOD_ALT)     wcscat(buf, L"Alt+");
    if (mod & MOD_SHIFT)   wcscat(buf, L"Shift+");
    if (mod & MOD_WIN)     wcscat(buf, L"Win+");

    if (vk >= VK_F1 && vk <= VK_F24) {
        wchar_t f[8];
        wsprintfW(f, L"F%d", vk - VK_F1 + 1);
        wcscat(buf, f);
    } else if (vk == VK_SNAPSHOT) {
        wcscat(buf, L"PrintScreen");
    } else if (vk == VK_PAUSE) {
        wcscat(buf, L"Pause");
    } else if (vk == VK_INSERT) {
        wcscat(buf, L"Insert");
    } else if (vk == VK_DELETE) {
        wcscat(buf, L"Delete");
    } else if (vk == VK_HOME) {
        wcscat(buf, L"Home");
    } else if (vk == VK_END) {
        wcscat(buf, L"End");
    } else if (vk == VK_PRIOR) {
        wcscat(buf, L"PageUp");
    } else if (vk == VK_NEXT) {
        wcscat(buf, L"PageDown");
    } else if (vk == VK_SPACE) {
        wcscat(buf, L"Space");
    } else if (vk >= 0x30 && vk <= 0x39) {
        wchar_t c[2] = { (wchar_t)vk, 0 };
        wcscat(buf, c);
    } else if (vk >= 0x41 && vk <= 0x5A) {
        wchar_t c[2] = { (wchar_t)vk, 0 };
        wcscat(buf, c);
    } else {
        wchar_t c[16];
        wsprintfW(c, L"Key %u", vk);
        wcscat(buf, c);
    }
    lstrcpynW(out, buf, n);
}
