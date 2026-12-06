/* Small windows made of standard Windows controls: see win.h. */

#include "platform/win.h"
#include "platform/pc.h"

#include <stdio.h>
#include <string.h>

#define S(v) MulDiv(v, w->dpi, 96)
#define P(v) MulDiv(v, p->dpi, 96)
#define REFRESH_MS 100
#define PANEL_STYLE (WS_POPUP | WS_CAPTION | WS_SYSMENU)
#define PANEL_EX (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)
#define PANEL_GAP 8 /* between a panel and the game's window */

static int screen_dpi(void) {
  HDC dc = GetDC(NULL);
  int dpi = GetDeviceCaps(dc, LOGPIXELSY);

  ReleaseDC(NULL, dc);
  return dpi;
}

/* The font Windows uses in message boxes. */
static HFONT ui_font(int weight) {
  NONCLIENTMETRICSA ncm = {sizeof(ncm)};

  SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
  ncm.lfMessageFont.lfWeight = weight;
  return CreateFontIndirectA(&ncm.lfMessageFont);
}

void pc_win_open(PC_WIN *w, void *owner, const char *cls, const char *title, int width, int height, WNDPROC proc) {
  const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU, ex = WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT;
  WNDCLASSA wc = {0};
  RECT r = {0}, o;

  w->owner = owner;
  w->dpi = screen_dpi();
  if (!GetClassInfoA(GetModuleHandleA(NULL), cls, &wc)) {
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = cls;
    RegisterClassA(&wc);
  }
  w->font = ui_font(FW_NORMAL);
  r.right = S(width);
  r.bottom = S(height);
  AdjustWindowRectEx(&r, style, FALSE, ex);
  GetWindowRect(w->owner, &o);
  w->hwnd = CreateWindowExA(ex, cls, title, style, (o.left + o.right - (r.right - r.left)) / 2,
                            (o.top + o.bottom - (r.bottom - r.top)) / 2, r.right - r.left, r.bottom - r.top, w->owner,
                            NULL, GetModuleHandleA(NULL), NULL);
}

HWND pc_win_add(PC_WIN *w, const char *cls, const char *text, DWORD style, int x, int y, int width, int height, int id) {
  HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(width), S(height), w->hwnd,
                           (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);

  SendMessageA(c, WM_SETFONT, (WPARAM)w->font, FALSE);
  return c;
}

void pc_win_move(PC_WIN *w, HWND c, int x, int y, int width, int height) {
  SetWindowPos(c, NULL, S(x), S(y), S(width), S(height), SWP_NOZORDER | SWP_NOACTIVATE);
}

void pc_win_run(PC_WIN *w, int (*take)(const MSG *m)) {
  MSG m;
  int ret = 1;

  EnableWindow(w->owner, FALSE);
  ShowWindow(w->hwnd, SW_SHOW);
  while (IsWindow(w->hwnd) && (ret = GetMessageA(&m, NULL, 0, 0)) > 0) {
    if ((take && take(&m)) || IsDialogMessageA(w->hwnd, &m)) {
      continue;
    }
    TranslateMessage(&m);
    DispatchMessageA(&m);
  }
  if (ret == 0) {
    PostQuitMessage((int)m.wParam); /* for the game's own loop */
  }
  EnableWindow(w->owner, TRUE);
  SetForegroundWindow(w->owner);
  DeleteObject(w->font);
  w->hwnd = NULL;
}

/* Panels */

static void panel_paint(PC_PANEL *p) {
  PAINTSTRUCT ps;
  RECT r;
  HDC dc = BeginPaint(p->hwnd, &ps), mem = CreateCompatibleDC(dc);
  HBITMAP bmp, old;

  GetClientRect(p->hwnd, &r);
  bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
  old = SelectObject(mem, bmp);
  FillRect(mem, &r, GetSysColorBrush(COLOR_WINDOW));
  SetBkMode(mem, TRANSPARENT);
  SetTextColor(mem, GetSysColor(COLOR_WINDOWTEXT));
  SelectObject(mem, p->font);
  p->draw(mem);
  BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
  SelectObject(mem, old);
  DeleteObject(bmp);
  DeleteDC(mem);
  EndPaint(p->hwnd, &ps);
}

static void panel_refresh(PC_PANEL *p) {
  int want = p->open && !pc_video_fullscreen() && IsWindowVisible(p->owner) && !IsIconic(p->owner);

  if (want != !!IsWindowVisible(p->hwnd)) {
    ShowWindow(p->hwnd, want ? SW_SHOWNOACTIVATE : SW_HIDE);
  }
  if (want) {
    if (p->tick) {
      p->tick();
    }
    InvalidateRect(p->hwnd, NULL, FALSE);
  }
}

static void panel_save_place(PC_PANEL *p) {
  char key[32];
  RECT r;

  if (GetWindowRect(p->hwnd, &r)) {
    snprintf(key, sizeof(key), "%s_x", p->name);
    pc_setting_set_int(key, r.left);
    snprintf(key, sizeof(key), "%s_y", p->name);
    pc_setting_set_int(key, r.top);
  }
}

static LRESULT CALLBACK panel_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  PC_PANEL *p = (PC_PANEL *)GetWindowLongPtrA(w, GWLP_USERDATA);
  LRESULT r = 0;

  if (msg == WM_NCCREATE) {
    p = ((CREATESTRUCTA *)lp)->lpCreateParams;
    p->hwnd = w;
    SetWindowLongPtrA(w, GWLP_USERDATA, (LONG_PTR)p);
  }
  if (!p) {
    return DefWindowProcA(w, msg, wp, lp);
  }
  if (p->more && p->more(w, msg, wp, lp, &r)) {
    return r;
  }
  switch (msg) {
  case WM_TIMER:
    panel_refresh(p);
    return 0;
  case WM_PAINT:
    panel_paint(p);
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_EXITSIZEMOVE:
    panel_save_place(p);
    return 0;
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;
  case WM_CTLCOLORSTATIC:
    SetBkColor((HDC)wp, GetSysColor(COLOR_WINDOW));
    return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
  case WM_CLOSE:
    pc_panel_toggle(p);
    return 0;
  }
  return DefWindowProcA(w, msg, wp, lp);
}

/* Where it was last time, if that is still on a screen; else beside the game's window. */
static void panel_place(PC_PANEL *p, PC_PANEL_WHERE where, int w, int *x, int *y) {
  char kx[32], ky[32];
  RECT o, area;
  POINT pt;

  GetWindowRect(p->owner, &o);
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
  if (where == PC_PANEL_BELOW) {
    *x = o.left;
    *y = o.bottom + PANEL_GAP;
  } else {
    *x = o.right + PANEL_GAP;
    *y = o.top;
    if (*x + w > area.right && o.left - w - PANEL_GAP >= area.left) { /* no room on the right: on the left */
      *x = o.left - w - PANEL_GAP;
    }
  }
  snprintf(kx, sizeof(kx), "%s_x", p->name);
  snprintf(ky, sizeof(ky), "%s_y", p->name);
  pt.x = pc_setting_int(kx, *x);
  pt.y = pc_setting_int(ky, *y);
  if (MonitorFromPoint(pt, MONITOR_DEFAULTTONULL)) {
    *x = pt.x;
    *y = pt.y;
  }
}

void pc_panel_init(PC_PANEL *p, void *owner, int width, int height, PC_PANEL_WHERE where) {
  WNDCLASSA wc = {0};
  RECT r = {0};
  int x, y;

  p->owner = owner;
  if (!owner) {
    return;
  }
  p->dpi = screen_dpi();
  p->font = ui_font(FW_NORMAL);
  p->bold = ui_font(FW_BOLD);
  p->width = width;
  p->height = height;
  if (!GetClassInfoA(GetModuleHandleA(NULL), "BioTofuPanel", &wc)) {
    wc.lpfnWndProc = panel_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "BioTofuPanel";
    RegisterClassA(&wc);
  }
  r.right = P(width);
  r.bottom = P(height);
  AdjustWindowRectEx(&r, PANEL_STYLE, FALSE, PANEL_EX);
  panel_place(p, where, r.right - r.left, &x, &y);
  if (!CreateWindowExA(PANEL_EX, "BioTofuPanel", p->title, PANEL_STYLE, x, y, r.right - r.left, r.bottom - r.top,
                       p->owner, NULL, GetModuleHandleA(NULL), p)) {
    p->hwnd = NULL;
    return;
  }
  SetTimer(p->hwnd, 1, REFRESH_MS, NULL);
  if (pc_setting_int(p->name, 0)) {
    pc_panel_toggle(p);
  }
}

void pc_panel_toggle(PC_PANEL *p) {
  if (!p->hwnd) {
    return;
  }
  p->open = !p->open;
  pc_setting_set_int(p->name, p->open);
  if (!p->open) {
    panel_save_place(p);
  }
  panel_refresh(p);
}

void pc_panel_resize(PC_PANEL *p, int height) {
  RECT r = {0, 0, P(p->width), P(height)};

  if (height == p->height) {
    return;
  }
  p->height = height;
  AdjustWindowRectEx(&r, PANEL_STYLE, FALSE, PANEL_EX);
  SetWindowPos(p->hwnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void pc_panel_text(PC_PANEL *p, HDC dc, int x, int y, const char *s) {
  TextOutA(dc, P(x), P(y), s, (int)strlen(s));
}

void pc_panel_fill(PC_PANEL *p, HDC dc, int x, int y, int w, int h, COLORREF c) {
  RECT r = {P(x), P(y), P(x + w), P(y + h)};

  SetDCBrushColor(dc, c);
  FillRect(dc, &r, GetStockObject(DC_BRUSH));
}
