# Cross-compile a portable 32-bit Windows XP+ executable from Linux.
# Requires: i686-w64-mingw32-gcc (Debian/Ubuntu: mingw-w64)

CC      = i686-w64-mingw32-gcc
WINDRES = i686-w64-mingw32-windres

CFLAGS  = -O2 -Wall -DWINVER=0x0501 -D_WIN32_WINNT=0x0501
LDFLAGS = -mwindows -municode -static-libgcc \
          -Wl,--major-os-version,5,--minor-os-version,1 \
          -Wl,--major-subsystem-version,5,--minor-subsystem-version,1
LIBS    = -lgdiplus -lole32 -luuid -lshlwapi -lshell32 -lcomdlg32 \
          -lgdi32 -luser32 -lcomctl32 -lwinmm -ladvapi32

SRC = src/main.c src/settings.c src/capture.c
OBJ = $(SRC:.c=.o)
RES = src/app.res
OUT = Snap_Capture.exe

.PHONY: all clean icon

all: $(OUT)

icon:
	python3 scripts/generate_icon.py

$(RES): src/app.rc src/app.manifest assets/app.ico
	$(WINDRES) -I. -Isrc src/app.rc -O coff -o $@

src/%.o: src/%.c src/snap.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT): $(OBJ) $(RES)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(RES) $(LIBS)
	i686-w64-mingw32-strip -s $@ || true

clean:
	rm -f $(OBJ) $(RES) $(OUT)
