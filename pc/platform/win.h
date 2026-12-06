#ifndef PC_WIN_H
#define PC_WIN_H

/* Small windows made of standard Windows controls (Controls, Inventory). While one is open the game waits, as it
   does for a menu. Sizes are given at 96 dpi and scaled to the screen. */

#include <windows.h>

typedef struct PC_WIN {
  HWND hwnd, owner;
  HFONT font;
  int dpi;
} PC_WIN;

/* A window of width x height, centered over owner (the game's HWND). cls names the window class of proc. */
void pc_win_open(PC_WIN *w, void *owner, const char *cls, const char *title, int width, int height, WNDPROC proc);
HWND pc_win_add(PC_WIN *w, const char *cls, const char *text, DWORD style, int x, int y, int width, int height, int id);
void pc_win_move(PC_WIN *w, HWND c, int x, int y, int width, int height);

/* Runs the window until it is destroyed. take, if given, sees every message first and returns 1 for one it used. */
void pc_win_run(PC_WIN *w, int (*take)(const MSG *m));

/* A panel (Live status, Flags): a small window beside the game's that stays open while the game runs, never takes the
   keyboard from it, and is hidden in fullscreen or while the game's window is minimized. Ten times a second, while
   shown, tick runs (if given) and the panel is drawn again. settings.ini keeps name (open at the last exit), name_x
   and name_y. */
typedef enum { PC_PANEL_RIGHT, PC_PANEL_BELOW } PC_PANEL_WHERE; /* where it first opens, by the game's window */

typedef struct PC_PANEL {
  const char *name, *title;
  void (*draw)(HDC dc);                                         /* the contents, on a cleared background */
  void (*tick)(void);                                           /* may be NULL */
  int (*more)(HWND w, UINT msg, WPARAM wp, LPARAM lp, LRESULT *r); /* other messages; 1 if it took one; may be NULL */
  HWND hwnd, owner;
  HFONT font, bold;
  int dpi, open, width, height; /* width, height: of the contents, at 96 dpi */
} PC_PANEL;

void pc_panel_init(PC_PANEL *p, void *owner, int width, int height, PC_PANEL_WHERE where); /* opens it as last time */
void pc_panel_toggle(PC_PANEL *p);
void pc_panel_resize(PC_PANEL *p, int height); /* at 96 dpi */
void pc_panel_text(PC_PANEL *p, HDC dc, int x, int y, const char *s);
void pc_panel_fill(PC_PANEL *p, HDC dc, int x, int y, int w, int h, COLORREF c);

#endif
