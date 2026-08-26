# SnipCap

A portable Windows app that takes screen snapshots with a hotkey.

Works on **Windows XP through Windows 11**. One `.exe`, no install, no extra runtimes.

---

## Download

**[SnipCap.exe](https://github.com/lbarsic/app_screensnap/releases/latest/download/SnipCap.exe)**

Double-click to run.

Or grab it from the [Releases](https://github.com/lbarsic/app_screensnap/releases) page.

---

## How to Use the App

1. Copy `SnipCap.exe` anywhere (USB drive, desktop, folder).
2. Double-click to run.
3. Pick a **save folder**, the **filename text/number**, and a **hotkey** (default **F6**).
4. Press the hotkey to save a snapshot.
5. The title-bar **–** sends the app to the tray. **×** quits.

The window opens a bit smaller than the design size the first time. Drag the bottom-right corner (or any edge) to resize; that size is remembered.

Settings are stored in `SnipCap.ini` next to the executable. Nothing is written to the registry.

Snapshots default to a `Snapshots` folder next to the exe.

### Capture
- Full screen, active window, or a dragged rectangle (Esc or right-click cancels)
- Include the mouse cursor
- Hide this window while capturing
- Delay in seconds
- Hotkey (click the key button, then press a combination)

### Save
- **Save to file** and/or **Copy to clipboard** — at least one must stay on
- Folder, with Browse and Open
- PNG, JPEG, or BMP

### File name
Each file name is built from the pieces you enable, in order:

`Text` + `Number` + `Date` + `Time`

Example with text `Snap`, number `001`, separator `_`:

`Snap_001.png`

Existing files are never overwritten — the number increases automatically.

### Options
- Start minimized
- Play sound after capture
- Notification with the saved file name
- Show crosshairs in Rectangle Mode

The tray icon is always available: left-click to show the window, right-click for Capture Now / Show / Exit.

---

## Notes

- The `.exe` is a native 32-bit Windows program. It runs on 32-bit XP and on 64-bit Windows (including Windows 11) without installing anything.
- GDI+ (`gdiplus.dll`) is used to save PNG/JPEG. It ships with Windows XP and later.
- Antivirus tools sometimes flag unsigned portable apps. That is a false positive; add an exclusion if needed.

---

## For developers (optional)

Source is in this repo if you want to change or rebuild the app. You do **not** need this to use it.

On Linux with MinGW-w64:

```bash
python3 scripts/generate_icon.py
make
```

On Windows with MinGW-w64 on PATH: double-click `build.bat`.

Output is `SnipCap.exe` in this folder.
