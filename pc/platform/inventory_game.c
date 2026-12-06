/* The inventory as the Inventory window changes it. */

#include "re2.h"
#include "os_func.h"
#include "status.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#define SIDE_PACK 0x3f           /* item flag: the side pack was picked up */
#define NO_EQUIP 0x80
#define LARGE(id) ((id) >= 14 && (id) < 19)
#define ST_SLOT_SPECIAL 10 /* the place under the item list, for the lockpick */
#define WEAPON_LAST 19
#define STAND_IN_SIZE 8192 /* the file of a weapon a character never gets is a stand-in shorter than this */

typedef struct INV_ENTRY { /* an item of the inventory, while it is packed again */
  int id, num, large, eq;
} INV_ENTRY;

/* The inventory: places 0 to 7, or 9 with the side pack, in rows of two. A large weapon fills a row: Size 1 on the left,
   2 on the right. */

/* The status screen open on its first menu or on the item list, with no command chosen: it shows the inventory as it
   is each frame, so the inventory can be changed under it. */
static STATUS *status_idle(void) {
  STATUS *pSt = pc_module_sym("St");

  if (!pc_in_game() || !pSt || !(G.Status_flg & STAT_STATUS_SCREEN) || pSt->St_type != 0 || pSt->Main_rtn != 1 ||
      !(pSt->Sub_rtn0 == 2 || (pSt->Sub_rtn0 == 3 && pSt->Sub_rtn1 == 0))) {
    return NULL;
  }
  return pSt;
}

/* Keeps the status screen's cursor on a place that holds an item's first half. */
static void fix_cursor(void) {
  STATUS *pSt = status_idle();
  int c;

  if (!pSt) {
    return;
  }
  c = pSt->Icursol_main;
  if (c != ST_SLOT_SPECIAL && c >= G.Max_item_num) {
    c = 0;
  }
  if (c > 0 && c != ST_SLOT_SPECIAL && G.Item_work[c].Size == 2) {
    c--;
  }
  pSt->Icursol_main = c;
}

int pc_inv_open(void) {
  return pc_game_ready() || status_idle() != NULL;
}

int pc_inv_slots(void) {
  return G.Max_item_num;
}

void pc_inv_get(int no, int *id, int *num, int *size) {
  *id = G.Item_work[no].Id;
  *num = G.Item_work[no].Num;
  *size = G.Item_work[no].Size;
}

/* The place of the item in the player's hands, -1 for none. */
int pc_inv_equipped(void) {
  STATUS *pSt = pc_module_sym("St");

  return pSt && pSt->Equip_item_no != NO_EQUIP ? pSt->Equip_item_no : -1;
}

/* The game keeps the inventory packed: large weapons in the top rows, the other items after them with no gaps between.
   Using an item up closes its gap by moving everything after it up one place, so an item anywhere else would end up
   split across two rows.
   Writes the entries back in the game's order and moves the equipped place along. Returns the new place of entry at. */
static int inv_pack(INV_ENTRY *e, int n, int at) {
  ITEM_WORK *w = G.Item_work;
  STATUS *pSt = pc_module_sym("St");
  int pass, i, p = 0, at_place = 0, eq_place = NO_EQUIP;

  memset(w, 0, G.Max_item_num * sizeof(w[0]));
  for (pass = 1; pass >= 0; pass--) {
    for (i = 0; i < n; i++) {
      if (e[i].large != pass) {
        continue;
      }
      if (i == at) {
        at_place = p;
      }
      if (e[i].eq) {
        eq_place = p;
      }
      w[p].Id = e[i].id;
      w[p].Num = e[i].num;
      if (e[i].large) {
        w[p].Size = 1;
        w[p + 1] = w[p];
        w[++p].Size = 2;
      }
      p++;
    }
  }
  if (pSt && pSt->Equip_item_no != NO_EQUIP) {
    if (pSt->Equip_set_no == pSt->Equip_item_no) {
      pSt->Equip_set_no = eq_place;
    }
    pSt->Equip_item_no = eq_place;
  }
  return at_place;
}

/* Whether item id can be put in the inventory: for a weapon, whether the player has a file for it, named as Plw_load
   names it. The weapons a character never gets have only a short stand-in file, which would break the game once the
   weapon is in hand. */
int pc_inv_allowed(int id) {
  static const char costume[] = "bcdef";
  char name[40];
  DVDFileInfo fi;
  int who = PL->Id, c = '0';

  if (id < ITEM_KNIFE || id > WEAPON_LAST) {
    return 1;
  }
  if ((who & 1) && who <= 10) {
    c = '1';
  } else if (who >= 11 && who <= 15) {
    c = costume[who - 11];
  }
  if ((who == 8 || who == 10) && id == ITEM_HANDGUN_LEON) {
    c = '8';
  }
  sprintf(name, "pl%c/pld/pl0%cw%02x.plw", PL_SCENARIO_CHAR, c, id);
  if (DVDConvertPathToEntrynum(name) < 0 || !DVDOpen(name, &fi)) {
    return 0;
  }
  DVDClose(&fi);
  return fi.length >= STAND_IN_SIZE;
}

/* Puts num of item id (0 = nothing) in place no, in place of what is there. *at gets the place it ends up in. */
int pc_inv_set(int no, int id, int num, int *at) {
  ITEM_WORK *w = G.Item_work;
  INV_ENTRY e[10];
  int n = 0, eq = pc_inv_equipped(), i, target = -1, used = 0;

  *at = no;
  if (no < 0 || no >= G.Max_item_num || id < 0 || id > PC_ITEMS) {
    return PC_INV_BAD;
  }
  for (i = 0; i < G.Max_item_num; i++) {
    if (!w[i].Id || (w[i].Size == 2 && i > 0 && w[i - 1].Size == 1)) {
      continue;
    }
    e[n].id = w[i].Id;
    e[n].num = w[i].Num;
    e[n].large = w[i].Size == 1 && i + 1 < G.Max_item_num;
    e[n].eq = eq == i || (e[n].large && eq == i + 1);
    if (i == no || (e[n].large && i + 1 == no)) {
      target = n;
    }
    n++;
  }
  if (target >= 0 && e[target].eq) {
    if (id != e[target].id) {
      return PC_INV_EQUIPPED;
    }
    e[target].num = num;
  } else if (target >= 0 && !id) {
    memmove(&e[target], &e[target + 1], (n - target - 1) * sizeof(e[0]));
    n--;
    target = -1;
  } else if (id) {
    if (!pc_inv_allowed(id)) {
      return PC_INV_NO_WEAPON;
    }
    if (target < 0) {
      target = n++;
    }
    e[target].id = id;
    e[target].num = num;
    e[target].large = LARGE(id);
    e[target].eq = 0;
  }
  for (i = 0; i < n; i++) {
    used += e[i].large ? 2 : 1;
  }
  if (used > G.Max_item_num) {
    return PC_INV_FULL;
  }
  i = inv_pack(e, n, target);
  *at = target >= 0 ? i : no;
  fix_cursor();
  return PC_INV_OK;
}

/* Turning it off needs the last row empty, and makes the side pack lie where it was found again. */
int pc_inv_side_pack(int on) {
  void (*flg_on)(ulong *, ulong) = pc_module_sym("Flg_on");
  void (*flg_off)(ulong *, ulong) = pc_module_sym("Flg_off");

  if (!flg_on || !flg_off) {
    return 0;
  }
  if (on) {
    flg_on(G.Item_flg, SIDE_PACK);
    G.Max_item_num = 10;
    return 1;
  }
  if (G.Item_work[8].Id || G.Item_work[9].Id) {
    return 0;
  }
  flg_off(G.Item_flg, SIDE_PACK);
  G.Max_item_num = 8;
  fix_cursor();
  return 1;
}
