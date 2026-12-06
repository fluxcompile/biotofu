/* The console's built-in font. The console keeps it in ROM, so Windows draws a replacement: code page 1252 only. */

#include "types.h"
#include "platform/pc.h"

#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define CELL 24
#define COLS 16
#define ROWS 14
#define SHEET_W (CELL * COLS)
#define SHEET_H ((CELL * ROWS + 7) & ~7) /* whole 8x8 blocks */

/* OSFontHeader */
typedef struct FONT_HDR {
  ushort fontType, firstChar, lastChar, invalChar, ascent, descent, width, leading, cellWidth, cellHeight;
  ulong sheetSize;
  ushort sheetFormat, sheetColumn, sheetRow, sheetWidth, sheetHeight;
} FONT_HDR;

static uchar sheet[SHEET_W * SHEET_H / 2] __attribute__((aligned(32))); /* 4-bit intensity, 8x8 blocks */
static long widths[256];

static void font_make(void) {
  BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), SHEET_W, -SHEET_H, 1, 32, BI_RGB}};
  ulong *pix;
  HDC dc = CreateCompatibleDC(NULL);
  HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&pix, NULL, 0);
  HFONT font = CreateFontA(-18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, VARIABLE_PITCH | FF_SWISS, "Arial");
  int c, x, y;

  SelectObject(dc, bmp);
  SelectObject(dc, font);
  SetTextColor(dc, RGB(255, 255, 255));
  SetBkMode(dc, TRANSPARENT);
  for (c = 0x20; c < 0x100; c++) {
    char s = c;
    SIZE size;
    RECT cell;

    GetTextExtentPoint32A(dc, &s, 1, &size);
    widths[c] = min(size.cx + 1, CELL);
    cell.left = (c - 0x20) % COLS * CELL + 1; /* an empty border, so that neighbors don't show when filtered */
    cell.top = (c - 0x20) / COLS * CELL + 1;
    cell.right = cell.left + CELL - 2;
    cell.bottom = cell.top + CELL - 4;
    ExtTextOutA(dc, cell.left, cell.top, ETO_CLIPPED, &cell, &s, 1, NULL);
  }
  GdiFlush();
  for (y = 0; y < SHEET_H; y++) {
    for (x = 0; x < SHEET_W; x++) {
      uchar v = (pix[y * SHEET_W + x] & 0xFF) >> 4;

      sheet[(y / 8 * (SHEET_W / 8) + x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2] |= x & 1 ? v : v << 4;
    }
  }
  DeleteDC(dc);
  DeleteObject(bmp);
  DeleteObject(font);
}

ushort OSGetFontEncode(void) {
  return 0; /* ANSI */
}

long OSInitFont(FONT_HDR *f) {
  if (!widths[' ']) {
    font_make();
  }
  memset(f, 0, sizeof(*f));
  f->firstChar = 0x20;
  f->lastChar = 0xFF;
  f->invalChar = 0x20;
  f->ascent = 20;
  f->descent = 4;
  f->width = f->leading = f->cellWidth = f->cellHeight = CELL;
  f->sheetSize = sizeof(sheet);
  f->sheetFormat = 0;
  f->sheetColumn = COLS;
  f->sheetRow = ROWS;
  f->sheetWidth = SHEET_W;
  f->sheetHeight = SHEET_H;
  return 1;
}

char *OSGetFontWidth(char *str, long *width) {
  *width = widths[(uchar)*str];
  return str + 1;
}

char *OSGetFontTexture(char *str, void **image, long *x, long *y, long *width) {
  int c = (uchar)*str < 0x20 ? 0 : (uchar)*str - 0x20;

  *image = sheet;
  *x = c % COLS * CELL;
  *y = c / COLS * CELL;
  return OSGetFontWidth(str, width);
}
