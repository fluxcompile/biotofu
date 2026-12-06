/* What the windows and cheats ask about the running game. */

#include "re2.h"
#include "os_func.h"
#include "sce.h"
#include "status.h"
#include "platform/pc.h"

#include <stdio.h>

#define ITEM_NAMES 129 /* entries of Item_data_tbl */
#define NAME_OFS 140   /* entries of namelist_ofs */

void pc_room_file(char *name, unsigned room) {
  sprintf(name, "Pl%d/Rdu/ROOM%03X%d.adt", !!(G.Status_flg & STAT_CLAIRE), room, !!(G.Status_flg & STAT_CLAIRE));
}

/* Leon's or Claire's copy of the room is on the disc and can be played. 11C is the end of the survivor modes and
   needs their player. Claire's copies of the other three are unfinished leftovers. */
int pc_room_exists(unsigned room) {
  char name[32];

  if ((room == 0x11c && !(G.System_flg & SYS_SURVIVOR)) ||
      ((G.Status_flg & STAT_CLAIRE) && (room == 0x611 || room == 0x705 || room == 0x707))) {
    return 0;
  }
  pc_room_file(name, room);
  return DVDConvertPathToEntrynum(name) >= 0;
}

/* What the log should record of the game's progress. */
void pc_game_watch(void) {
  static unsigned room;
  static int event, dead;
  int now_event, now_dead;

  if (!pc_in_game()) {
    room = 0;
    event = dead = 0;
    return;
  }
  if (pc_room_now() != room) {
    room ? pc_log("room %03X -> %03X", room, pc_room_now()) : pc_log("in room %03X", pc_room_now());
    room = pc_room_now();
  }
  now_event = !!(G.Status_flg & STAT_EVENT);
  if (now_event != event) {
    pc_log(now_event ? "scene starts, camera %d" : "scene ends, camera %d", G.Cut_no);
    event = now_event;
  }
  now_dead = !!(G.System_flg & SYS_PL_DEAD);
  if (now_dead && !dead) {
    pc_log("the player died");
  }
  dead = now_dead;
}

/* A game is being played: the player is in a room. */
int pc_in_game(void) {
  return pc_module_sym("Game") && G.pRoom && G.pEnemy[0] && (PLAYER(&G)->Be_flg & BE_ACTIVE);
}

unsigned pc_room_now(void) {
  return (G.Stage_no + 1) << 8 | G.Room_no;
}

/* A moment at which the game would let the player open the status screen. */
int pc_game_ready(void) {
  GAME_WORK *pGame = pc_module_sym("Game");

  if (!pc_in_game() || pGame->Doordemo_flg || G.Cut_no != G.Next_cut_no || G.Back_func ||
      (G.Status_flg & (STAT_STATUS_SCREEN | STAT_STATUS_LOCK | STAT_EVENT)) || (G.Stop_flg & STOP_PAD) ||
      PLAYER(&G)->Damage_cnt || (G.System_flg & (SYS_PL_DEAD | SYS_MOVIE | SYS_SAVE))) {
    return 0;
  }
  return 1;
}

/* The game's name of an item into buf of size bytes, with what tells items of the same name apart; "Item 8A" for an id
   the game has no name for. */
void pc_item_name(int id, char *buf, int size) {
  static const struct {
    uchar id;
    const char *text;
  } more[] = {{2, "Leon"}, {3, "Claire"}, {9, "grenade"}, {10, "flame"}, {11, "acid"}, {0x29, "GG"}, {0x2a, "GR"},
              {0x2b, "GB"}, {0x2c, "GGG"}, {0x2d, "GGB"}, {0x2e, "GRB"}};
  ITEM_DATA *pItem = pc_module_sym("Item_data_tbl");
  uchar *pName = pc_module_sym("namelist_data");
  ushort *pOfs = pc_module_sym("namelist_ofs");
  char *p = buf;
  int i, c, len;

  if (size <= 0) {
    return;
  }
  if (id < 0 || id >= ITEM_NAMES || !pItem || !pName || !pOfs) {
    snprintf(buf, size, "Item %02X", id & 0xff);
    return;
  }
  /* Some have a longer name once they were checked. */
  i = pItem[id].Item_attribute;
  if (i >= NAME_OFS - 0x81) {
    i = 0;
  }
  pName += pOfs[i ? i + 0x81 : id];
  for (; *pName != 0xf7 && p < buf + size - 1; pName++) {
    c = *pName;
    *p++ = c == 1                ? '.'
           : c == 58             ? 0x27 /* apostrophe */
           : c == 59             ? '-'
           : c >= 12 && c < 22   ? '0' + c - 12
           : c >= 29 && c < 55   ? 'A' + c - 29
           : c >= 61 && c < 87   ? 'a' + c - 61
                                 : ' ';
  }
  *p = 0;
  len = (int)(p - buf);
  for (i = 0; i < (int)(sizeof(more) / sizeof(more[0])); i++) {
    if (more[i].id == id) {
      snprintf(p, size - len, " (%s)", more[i].text);
    }
  }
}
