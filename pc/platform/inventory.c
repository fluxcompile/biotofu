/* The Inventory window (Cheats > Inventory): the places as the status screen shows them, two to a row, and what is in
   the chosen one. A large weapon fills its row. Items are kept in the game's order: large weapons first, the rest after
   them with no gaps. */

#include "platform/pc.h"
#include "platform/win.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

enum { ID_SLOT = 100, ID_ITEM = 200, ID_AMOUNT, ID_APPLY, ID_EMPTY, ID_SIDE_PACK };

#define MAX_SLOTS 10
#define PAD 12
#define SLOT_W 190
#define SLOT_H 54
#define GAP 6
#define GRID_W (2 * SLOT_W + GAP)
#define GRID_H (5 * SLOT_H + 4 * GAP)
#define PANEL_X (PAD + GRID_W + 16)
#define PANEL_W 240

static PC_WIN win;
static HWND slot_btn[MAX_SLOTS], heading, combo, amount, side_pack, status;
static int sel, shown_item;
static char allowed[PC_ITEMS + 1];

/* The place an item starts at: the left one for a large weapon. */
static int start_of(int no) {
  int id, num, size, pid, pnum, psize;

  pc_inv_get(no, &id, &num, &size);
  if (size == 2 && no > 0) {
    pc_inv_get(no - 1, &pid, &pnum, &psize);
    if (psize == 1) {
      return no - 1;
    }
  }
  return no;
}

static void place(int no, int wide) {
  pc_win_move(&win, slot_btn[no], PAD + (no & 1) * (SLOT_W + GAP), PAD + (no >> 1) * (SLOT_H + GAP),
              wide ? GRID_W : SLOT_W, SLOT_H);
}

static void show_selected(void) {
  char text[64];
  int id, num, size, eq = pc_inv_equipped();

  pc_inv_get(sel, &id, &num, &size);
  snprintf(text, sizeof(text), "Place %d%s", sel + 1, eq >= 0 && start_of(eq) == sel ? " (equipped)" : "");
  SetWindowTextA(heading, text);
  SendMessageA(combo, CB_SETCURSEL, id, 0);
  shown_item = id;
  snprintf(text, sizeof(text), "%d", num);
  SetWindowTextA(amount, id ? text : "");
}

static void refresh(void) {
  char name[48], text[96];
  int n = pc_inv_slots(), eq = pc_inv_equipped(), i, id, num, size;

  if (eq >= 0) {
    eq = start_of(eq);
  }
  for (i = 0; i < MAX_SLOTS; i++) {
    HWND b = slot_btn[i];

    pc_inv_get(i, &id, &num, &size);
    ShowWindow(b, SW_SHOW);
    EnableWindow(b, i < n);
    place(i, 0);
    if (i >= n) {
      SetWindowTextA(b, "(needs the side pack)");
      continue;
    }
    if (start_of(i) != i) {
      ShowWindow(b, SW_HIDE); /* the right half of a large weapon */
      continue;
    }
    if (size == 1 && !(i & 1)) {
      place(i, 1);
    }
    if (!id) {
      snprintf(text, sizeof(text), "%d   (empty)", i + 1);
    } else {
      pc_item_name(id, name, sizeof(name));
      snprintf(text, sizeof(text), "%d   %s\nx%d%s", i + 1, name, num, i == eq ? "   (equipped)" : "");
    }
    SetWindowTextA(b, text);
  }
  if (sel >= n) {
    sel = 0;
  }
  sel = start_of(sel);
  for (i = 0; i < MAX_SLOTS; i++) {
    SendMessageA(slot_btn[i], BM_SETCHECK, i == sel ? BST_CHECKED : BST_UNCHECKED, 0);
  }
  SendMessageA(side_pack, BM_SETCHECK, n > 8 ? BST_CHECKED : BST_UNCHECKED, 0);
  show_selected();
}

static void apply(int empty) {
  char text[16], name[48];
  int id = empty ? 0 : (int)SendMessageA(combo, CB_GETCURSEL, 0, 0), num, at;

  GetWindowTextA(amount, text, sizeof(text));
  num = atoi(text);
  if (id < 0) {
    id = 0;
  }
  if (id && num < 1) {
    num = 1;
  }
  if (num > 255) {
    num = 255;
  }
  switch (pc_inv_set(sel, id, id ? num : 0, &at)) {
  case PC_INV_OK:
    sel = at;
    if (id) {
      pc_item_name(id, name, sizeof(name));
      SetWindowTextA(status, name);
    } else {
      SetWindowTextA(status, "Emptied.");
    }
    break;
  case PC_INV_EQUIPPED:
    SetWindowTextA(status, "The weapon in your hands can only get a new amount. Unequip it to change it.");
    break;
  case PC_INV_FULL:
    SetWindowTextA(status, "No room for it. A large weapon takes a whole row.");
    break;
  case PC_INV_NO_WEAPON:
    SetWindowTextA(status, "The other character's weapon: the game has no data for it here.");
    break;
  default:
    SetWindowTextA(status, "That can't go there.");
    break;
  }
  refresh();
}

/* An item of the list; the weapons the character has no data for are gray. */
static void draw_item(const DRAWITEMSTRUCT *d) {
  char text[64] = "";
  int on = (d->itemState & ODS_SELECTED) != 0, ok = (int)d->itemID > PC_ITEMS || allowed[d->itemID];
  RECT r = d->rcItem;

  if ((int)d->itemID < 0) {
    return;
  }
  SendMessageA(d->hwndItem, CB_GETLBTEXT, d->itemID, (LPARAM)text);
  FillRect(d->hDC, &r, GetSysColorBrush(on && ok ? COLOR_HIGHLIGHT : COLOR_WINDOW));
  SetBkMode(d->hDC, TRANSPARENT);
  SetTextColor(d->hDC, GetSysColor(!ok ? COLOR_GRAYTEXT : on ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
  r.left += MulDiv(3, win.dpi, 96);
  DrawTextA(d->hDC, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
  if (on && ok && (d->itemState & ODS_FOCUS)) {
    DrawFocusRect(d->hDC, &d->rcItem);
  }
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  int id = LOWORD(wp);

  switch (msg) {
  case WM_COMMAND:
    if (id >= ID_SLOT && id < ID_SLOT + MAX_SLOTS && HIWORD(wp) == BN_CLICKED) {
      sel = id - ID_SLOT;
      SetWindowTextA(status, "");
      refresh();
    } else if (id == ID_ITEM && HIWORD(wp) == CBN_SELCHANGE) {
      char text[16];
      int item = (int)SendMessageA(combo, CB_GETCURSEL, 0, 0), step = item > shown_item ? 1 : -1;

      while (item > 0 && item <= PC_ITEMS && !allowed[item]) {
        item += step;
      }
      if (item < 0 || item > PC_ITEMS) {
        item = shown_item;
      }
      if (item != (int)SendMessageA(combo, CB_GETCURSEL, 0, 0)) {
        SendMessageA(combo, CB_SETCURSEL, item, 0);
        SetWindowTextA(status, "Grayed weapons are the other character's: the game has no data for them here.");
      }
      shown_item = item;

      GetWindowTextA(amount, text, sizeof(text));
      if (atoi(text) < 1) {
        SetWindowTextA(amount, "1");
      }
    } else if (id == ID_APPLY) {
      apply(0);
    } else if (id == ID_EMPTY) {
      apply(1);
    } else if (id == ID_SIDE_PACK && HIWORD(wp) == BN_CLICKED) {
      int on = SendMessageA(side_pack, BM_GETCHECK, 0, 0) == BST_CHECKED;

      if (!pc_inv_side_pack(on)) {
        SetWindowTextA(status, "Empty places 9 and 10 first.");
      } else {
        SetWindowTextA(status,
                       on ? "Ten places, as with the side pack." : "Eight places. The side pack can be found again.");
      }
      refresh();
    } else if (id == IDCANCEL) {
      DestroyWindow(w);
    }
    return 0;
  case WM_MEASUREITEM:
    if (wp == ID_ITEM) {
      MEASUREITEMSTRUCT *m = (MEASUREITEMSTRUCT *)lp;
      HDC dc = GetDC(w);
      HFONT old = SelectObject(dc, win.font);
      TEXTMETRICA tm;

      GetTextMetricsA(dc, &tm);
      SelectObject(dc, old);
      ReleaseDC(w, dc);
      m->itemHeight = tm.tmHeight + MulDiv(4, win.dpi, 96);
      return TRUE;
    }
    break;
  case WM_DRAWITEM:
    if (wp == ID_ITEM) {
      draw_item((DRAWITEMSTRUCT *)lp);
      return TRUE;
    }
    break;
  case WM_CLOSE:
    DestroyWindow(w);
    return 0;
  }
  return DefWindowProcA(w, msg, wp, lp);
}

void pc_inventory_window(void *owner) {
  char name[48], text[64];
  int i, y;

  for (i = 0; i <= PC_ITEMS; i++) {
    allowed[i] = (char)pc_inv_allowed(i);
  }
  pc_win_open(&win, owner, "BioTofuInventory", "Inventory", PANEL_X + PANEL_W + PAD, PAD + GRID_H + PAD, proc);
  for (i = 0; i < MAX_SLOTS; i++) {
    slot_btn[i] = pc_win_add(&win, "BUTTON", "", WS_TABSTOP | BS_RADIOBUTTON | BS_PUSHLIKE | BS_MULTILINE | BS_LEFT,
                             0, 0, SLOT_W, SLOT_H, ID_SLOT + i);
  }
  y = PAD;
  heading = pc_win_add(&win, "STATIC", "", 0, PANEL_X, y, PANEL_W, 20, 0);
  y += 26;
  pc_win_add(&win, "STATIC", "Item", 0, PANEL_X, y, PANEL_W, 18, 0);
  y += 20;
  combo = pc_win_add(&win, "COMBOBOX", "", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, PANEL_X, y, PANEL_W, 300,
                     ID_ITEM);
  SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) "(empty)");
  for (i = 1; i <= PC_ITEMS; i++) {
    pc_item_name(i, name, sizeof(name));
    snprintf(text, sizeof(text), "%02X  %s", i, name);
    SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)text);
  }
  SendMessageA(combo, CB_SETMINVISIBLE, 20, 0);
  y += 34;
  pc_win_add(&win, "STATIC", "Amount (1 to 255)", 0, PANEL_X, y, PANEL_W, 18, 0);
  y += 20;
  amount = pc_win_add(&win, "EDIT", "", WS_TABSTOP | WS_BORDER | ES_NUMBER, PANEL_X, y, 80, 24, ID_AMOUNT);
  SendMessageA(amount, EM_SETLIMITTEXT, 3, 0);
  y += 34;
  pc_win_add(&win, "BUTTON", "Put it there", WS_TABSTOP | BS_DEFPUSHBUTTON, PANEL_X, y, 115, 28, ID_APPLY);
  pc_win_add(&win, "BUTTON", "Empty the place", WS_TABSTOP | BS_PUSHBUTTON, PANEL_X + 125, y, 115, 28,
                         ID_EMPTY);
  y += 40;
  side_pack = pc_win_add(&win, "BUTTON", "Side pack (10 places)", WS_TABSTOP | BS_AUTOCHECKBOX, PANEL_X, y, PANEL_W, 24,
                         ID_SIDE_PACK);
  y += 30;
  status = pc_win_add(&win, "STATIC", "Click a place to change it.", 0, PANEL_X, y, PANEL_W,
                      PAD + GRID_H - 28 - 8 - y, 0);
  pc_win_add(&win, "BUTTON", "Close", WS_TABSTOP | BS_PUSHBUTTON, PANEL_X + PANEL_W - 90, PAD + GRID_H - 28, 90, 28,
             IDCANCEL);
  sel = 0;
  refresh();
  pc_win_run(&win, NULL);
}
