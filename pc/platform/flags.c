/* The Flags window (View > Flags): every flag of the game's main groups as a square, filled when the flag is on. A
   square that just changed glows for a few seconds; one that an item spot or a door lock of the room uses has a green
   frame. Pointing at a square tells its number and what it is for; with "Allow changing flags" ticked, the pointer
   is a hand over a square and a click toggles it on or off. It stays beside the game's window, never takes the
   keyboard from it, and is hidden in fullscreen.
   settings.ini: flags (open at the last exit), flags_x, flags_y. */

#include "platform/pc.h"
#include "platform/win.h"

#include <stdio.h>
#include <string.h>

#define PAD 10
#define LABEL 70
#define CELL 9 /* a square and the gap after it */
#define BYTE_GAP 3
#define GRID (32 * CELL + 3 * BYTE_GAP)
#define COLUMN (LABEL + GRID)
#define GROUP_GAP 7
#define LINE 18
#define GLOW 180 /* retraces a change glows */
#define WIDTH (PAD + COLUMN + 2 * PAD + COLUMN + PAD)
#define S(v) MulDiv(v, panel.dpi, 96)

enum { ID_EDIT = 1 };

static void draw(HDC dc);
static int more(HWND w, UINT msg, WPARAM wp, LPARAM lp, LRESULT *r);

static PC_PANEL panel = {"flags", "Flags", draw, NULL, more};
static HWND edit_box;
static int grid_h;
static int hover_g = -1, hover_bit;
static struct {
  int x, y; /* the group's first square, at 96 dpi */
} place_of[16];

static const COLORREF off_color = RGB(222, 222, 222), on_color = RGB(40, 100, 200), glow_color = RGB(255, 140, 0),
                      room_color = RGB(0, 150, 60);

int pc_flags_open(void) {
  return panel.open;
}

/* Two columns of groups, about as tall as each other. */
static void lay_out(void) {
  int g, number, bits, total = 0, y = PAD, x = PAD, left = 0;

  for (g = 0; g < pc_flags_groups(); g++) {
    pc_flags_group(g, &number, &bits);
    total += bits / 32;
  }
  for (g = 0; g < pc_flags_groups(); g++) {
    pc_flags_group(g, &number, &bits);
    if (x == PAD && left >= total / 2) {
      x = PAD + COLUMN + 2 * PAD;
      y = PAD;
    }
    if (x == PAD) {
      left += bits / 32;
    }
    place_of[g].x = x + LABEL;
    place_of[g].y = y;
    y += (bits / 32 * CELL > LINE - 4 ? bits / 32 * CELL : LINE - 4) + GROUP_GAP; /* at least the label */
    if (y > grid_h) {
      grid_h = y;
    }
  }
}

static int cell_x(int g, int bit) {
  int col = bit % 32;

  return place_of[g].x + col * CELL + col / 8 * BYTE_GAP;
}

static int cell_y(int g, int bit) {
  return place_of[g].y + bit / 32 * CELL;
}

/* The square under a point of the client area, at 96 dpi. */
static int hit(int x, int y, int *bit) {
  int g, number, bits, b;

  for (g = 0; g < pc_flags_groups(); g++) {
    pc_flags_group(g, &number, &bits);
    for (b = 0; b < bits; b++) {
      int cx = cell_x(g, b), cy = cell_y(g, b);

      if (x >= cx && x < cx + CELL && y >= cy && y < cy + CELL) {
        *bit = b;
        return g;
      }
    }
  }
  return -1;
}

static COLORREF mix(COLORREF a, COLORREF b, int part, int of) {
  return RGB((GetRValue(a) * (of - part) + GetRValue(b) * part) / of,
             (GetGValue(a) * (of - part) + GetGValue(b) * part) / of,
             (GetBValue(a) * (of - part) + GetBValue(b) * part) / of);
}

static void frame(HDC dc, int x, int y, int w, int h, COLORREF c) {
  RECT r = {S(x), S(y), S(x + w), S(y + h)};
  HBRUSH b = GetStockObject(DC_BRUSH);

  SetDCBrushColor(dc, c);
  FrameRect(dc, &r, b);
  if (panel.dpi >= 144) {
    InflateRect(&r, -1, -1);
    FrameRect(dc, &r, b);
  }
}

static void text(HDC dc, int x, int y, const char *s) {
  pc_panel_text(&panel, dc, x, y, s);
}

static void square(HDC dc, int g, int bit, int in_game) {
  int on = in_game && pc_flags_get(g, bit);
  unsigned when = pc_flags_changed(g, bit), age = pc_retrace - when;
  COLORREF c = on ? on_color : off_color;

  if (in_game && when && age < GLOW) {
    c = mix(glow_color, c, age, GLOW);
  }
  pc_panel_fill(&panel, dc, cell_x(g, bit), cell_y(g, bit), CELL - 1, CELL - 1, c);
}

/* Drawn after every square, which would cover part of it. */
static void square_frame(HDC dc, int g, int bit, int in_game) {
  int x = cell_x(g, bit) - 1, y = cell_y(g, bit) - 1;
  char what[96];

  if (in_game) {
    pc_flags_what(g, bit, what, sizeof(what));
    if (what[0]) {
      frame(dc, x, y, CELL + 1, CELL + 1, room_color);
    }
  }
  if (g == hover_g && bit == hover_bit) {
    frame(dc, x, y, CELL + 1, CELL + 1, RGB(0, 0, 0));
  }
}

/* The flag that changed last, for the status line when the mouse is elsewhere. */
static int last_change(int *bit) {
  int g, number, bits, b, best = -1;
  unsigned best_age = ~0U;

  for (g = 0; g < pc_flags_groups(); g++) {
    pc_flags_group(g, &number, &bits);
    for (b = 0; b < bits; b++) {
      unsigned when = pc_flags_changed(g, b);

      if (when && pc_retrace - when < best_age) {
        best_age = pc_retrace - when;
        best = g;
        *bit = b;
      }
    }
  }
  return best;
}

static void describe(char *s, size_t size, int g, int bit, const char *lead) {
  int number, bits;
  const char *name = pc_flags_group(g, &number, &bits);
  unsigned when = pc_flags_changed(g, bit);
  int n = snprintf(s, size, "%s%s %d:%d %s", lead, name, number, bit, pc_flags_get(g, bit) ? "on" : "off");

  if (when && n > 0 && (size_t)n < size) {
    unsigned secs = (pc_retrace - when) / 60;

    if (secs < 60) {
      snprintf(s + n, size - n, ", changed %u s ago", secs);
    } else {
      snprintf(s + n, size - n, ", changed %u min ago", secs / 60);
    }
  }
}

static void draw(HDC dc) {
  int g, b, number, bits, in_game = pc_in_game(), y = grid_h, last_bit = 0, last;
  char s[128], what[96];

  for (g = 0; g < pc_flags_groups(); g++) {
    const char *name = pc_flags_group(g, &number, &bits);
    SIZE size;

    SelectObject(dc, panel.bold);
    text(dc, place_of[g].x - LABEL, place_of[g].y - 4, name);
    GetTextExtentPoint32A(dc, name, (int)strlen(name), &size);
    SelectObject(dc, panel.font);
    SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    snprintf(s, sizeof(s), "%d", number);
    TextOutA(dc, S(place_of[g].x - LABEL + 4) + size.cx, S(place_of[g].y - 4), s, (int)strlen(s));
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    for (b = 0; b < bits; b++) {
      square(dc, g, b, in_game);
    }
  }
  for (g = 0; g < pc_flags_groups(); g++) {
    pc_flags_group(g, &number, &bits);
    for (b = 0; b < bits; b++) {
      square_frame(dc, g, b, in_game);
    }
  }

  if (!in_game) {
    text(dc, PAD, y, "Not in a game right now.");
    return;
  }
  what[0] = 0;
  if (hover_g >= 0) {
    describe(s, sizeof(s), hover_g, hover_bit, "");
    pc_flags_what(hover_g, hover_bit, what, sizeof(what));
  } else if ((last = last_change(&last_bit)) >= 0) {
    describe(s, sizeof(s), last, last_bit, "Last change: ");
    pc_flags_what(last, last_bit, what, sizeof(what));
  } else {
    snprintf(s, sizeof(s), "Point at a square to see what it is.");
  }
  text(dc, PAD, y, s);
  if (what[0]) {
    SetTextColor(dc, room_color);
    text(dc, PAD, y + LINE, what);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
  }
}

static int can_change(void) {
  return pc_in_game() && SendMessageA(edit_box, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

static void point(LPARAM lp) {
  int bit = 0, g = hit(MulDiv((short)LOWORD(lp), 96, panel.dpi), MulDiv((short)HIWORD(lp), 96, panel.dpi), &bit);

  if (g != hover_g || bit != hover_bit) {
    hover_g = g;
    hover_bit = bit;
    InvalidateRect(panel.hwnd, NULL, FALSE);
  }
}

/* The mouse: pointing at a square, and clicking one when changes are allowed. */
static int more(HWND w, UINT msg, WPARAM wp, LPARAM lp, LRESULT *r) {
  switch (msg) {
  case WM_SETCURSOR:
    if ((HWND)wp == w && LOWORD(lp) == HTCLIENT) {
      POINT p;
      int bit = 0, over;

      GetCursorPos(&p);
      ScreenToClient(w, &p);
      over = hit(MulDiv(p.x, 96, panel.dpi), MulDiv(p.y, 96, panel.dpi), &bit) >= 0;
      SetCursor(LoadCursor(NULL, over && can_change() ? IDC_HAND : IDC_ARROW));
      *r = TRUE;
      return 1;
    }
    return 0;
  case WM_MOUSEMOVE: {
    TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, w, 0};

    TrackMouseEvent(&t);
    point(lp);
    return 1;
  }
  case WM_MOUSELEAVE:
    hover_g = -1;
    InvalidateRect(w, NULL, FALSE);
    return 1;
  case WM_LBUTTONDOWN:
    point(lp);
    if (hover_g >= 0 && can_change()) {
      pc_flags_flip(hover_g, hover_bit);
      InvalidateRect(w, NULL, FALSE);
    }
    return 1;
  }
  return 0;
}

void pc_flags_init(void *window) {
  lay_out();
  pc_panel_init(&panel, window, WIDTH, grid_h + 2 * LINE + 26 + PAD, PC_PANEL_BELOW);
  if (!panel.hwnd) {
    return;
  }
  edit_box = CreateWindowExA(0, "BUTTON", "Allow changing flags (a click toggles a flag on or off)",
                             WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, S(PAD), S(grid_h + 2 * LINE + 2), S(380), S(20),
                             panel.hwnd, (HMENU)(INT_PTR)ID_EDIT, GetModuleHandleA(NULL), NULL);
  SendMessageA(edit_box, WM_SETFONT, (WPARAM)panel.font, FALSE);
}

void pc_flags_toggle(void) {
  pc_panel_toggle(&panel);
}
