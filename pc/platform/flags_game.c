/* What the Flags window shows: the game's flag groups, numbered as room scripts number them (group:bit), when each
   flag last changed, and what the room's item spots and doors say a flag is for. Every retrace compares the flags with
   the retrace before, from the moment a game is running, whether or not the window is open. Only pc_flags_flip
   changes the game. */

#include "re2.h"
#include "sce.h"
#include "platform/pc.h"

#include <stdio.h>
#include <string.h>

#define AOT_DOOR 1
#define AOT_ITEM 2
#define DOOR_KEY_LOCK 0x80
#define DOOR_KEY_FLG 0x3f
#define DOOR_KEY_UNLOCK 0xfe
#define DOOR_KEY_INSIDE 0xff
#define KEY_GROUP 31

typedef struct ITEM_AOT { /* SCE_AOT.Data of an item spot, little-endian like the machine */
  short Id;
  ushort Num;
  ushort Flg;
  uchar Om_no, Free;
} ITEM_AOT;

static const struct {
  const char *name;
  int group;
  ulong *p;
  int words;
} groups[] = {
    {"Scenario", 3, G.Scenario_flg, 8}, {"Common", 4, G.Common_flg, 8}, {"Room", 5, G.Room_flg, 2},
    {"Enemy", 6, G.Enemy_flg, 8},       {"Enemy2", 7, G.Enemy_flg2, 8}, {"Item", 8, G.Item_flg, 8},
    {"Item2", 34, G.Item_flg2, 4},      {"Map", 9, G.Map_flg, 7},       {"Map_o", 35, &G.Map_o_flg, 1},
    {"Key", KEY_GROUP, G.Key_flg, 2},   {"Use", 10, G.Use_flg, 4},      {"Zapping", 29, G.Zapping_flg, 2},
};
#define NUM_GROUPS ((int)(sizeof(groups) / sizeof(groups[0])))
#define MAX_BITS (8 * 32)

static ulong old[NUM_GROUPS][MAX_BITS / 32];
static unsigned changed[NUM_GROUPS][MAX_BITS]; /* pc_retrace of the last change, 0 none */
static int synced;
#define LOG_EACH 8   /* more changes at once in a group, as when a room clears its flags, are logged as a count */
#define LOG_QUIET 300 /* retraces; a flag that keeps changing (a flicker) is logged once, until it rests this long */

int pc_flags_groups(void) {
  return NUM_GROUPS;
}

const char *pc_flags_group(int g, int *number, int *bits) {
  *number = groups[g].group;
  *bits = groups[g].words * 32;
  return groups[g].name;
}

int pc_flags_get(int g, int bit) {
  return !!(groups[g].p[bit >> 5] & 0x80000000U >> (bit & 31));
}

unsigned pc_flags_changed(int g, int bit) {
  return changed[g][bit];
}

void pc_flags_flip(int g, int bit) {
  if (pc_in_game()) {
    groups[g].p[bit >> 5] ^= 0x80000000U >> (bit & 31);
  }
}

void pc_flags_run(void) {
  int g, w, b, n;

  if (!pc_in_game()) {
    synced = 0;
    return;
  }
  for (g = 0; g < NUM_GROUPS; g++) {
    int bits[LOG_EACH];

    n = 0;
    for (w = 0; w < groups[g].words; w++) {
      ulong x = groups[g].p[w] ^ old[g][w];

      for (b = 0; synced && x && b < 32; b++) {
        int bit = w * 32 + b;

        if (!(x & 0x80000000U >> b)) {
          continue;
        }
        if (!changed[g][bit] || pc_retrace - changed[g][bit] >= LOG_QUIET) {
          if (n < LOG_EACH) {
            bits[n] = bit;
          }
          n++;
        }
        changed[g][bit] = pc_retrace;
      }
    }
    if (n > LOG_EACH) {
      pc_log("flags %s: %d changed", groups[g].name, n);
    }
    for (b = 0; n <= LOG_EACH && b < n; b++) {
      pc_log("flag %s %d %s", groups[g].name, bits[b], pc_flags_get(g, bits[b]) ? "on" : "off");
    }
    memcpy(old[g], groups[g].p, groups[g].words * sizeof(ulong));
  }
  synced = 1;
}

void pc_flags_log(void) {
  char line[8 * 9 + 1];
  int g, w, any;

  for (g = 0; g < NUM_GROUPS; g++) {
    for (w = any = 0; w < groups[g].words; w++) {
      snprintf(line + w * 9, sizeof(line) - w * 9, " %08lx", groups[g].p[w]);
      any |= groups[g].p[w] != 0;
    }
    if (any) {
      pc_log("  flags %s:%s", groups[g].name, line);
    }
  }
}

/* The room's script areas, as Sce_at_check goes through them. */
static SCE_AOT *aot(int n) {
  int i, j;

  for (i = j = 0; i < G.nSce_aot && j < 32; j++) {
    if (G.Sce_aot[j] && i++ == n) {
      return (SCE_AOT *)G.Sce_aot[j];
    }
  }
  return NULL;
}

static void *aot_data(SCE_AOT *a) {
  return a->Type & SAT_4P ? (void *)&a->Data[4] : (void *)a->Data;
}

/* What the current room says about a flag; "" if nothing. */
void pc_flags_what(int g, int bit, char *buf, int size) {
  ulong *item_flg = G.Stage_no >= 4 ? G.Item_flg2 : G.Item_flg;
  char name[40];
  SCE_AOT *a;
  int n;

  buf[0] = 0;
  if (groups[g].p != item_flg && groups[g].group != KEY_GROUP) {
    return;
  }
  if (!pc_in_game() || (G.Status_flg & STAT_DOOR_LOAD)) {
    return;
  }
  for (n = 0; (a = aot(n)); n++) {
    if (a->Id == AOT_ITEM && groups[g].p == item_flg) {
      ITEM_AOT *it = aot_data(a);

      if (it->Flg == bit) {
        pc_item_name((uchar)it->Id, name, sizeof(name));
        snprintf(buf, size, "%s, in this room", name);
        return;
      }
    } else if (a->Id == AOT_DOOR && groups[g].group == KEY_GROUP) {
      IN_DOOR_WORK *d = aot_data(a);

      if ((d->Key_id & DOOR_KEY_LOCK) && (d->Key_id & DOOR_KEY_FLG) == bit) {
        if (d->Key_type == DOOR_KEY_UNLOCK || d->Key_type == DOOR_KEY_INSIDE) {
          snprintf(name, sizeof(name), "%s",
                   d->Key_type == DOOR_KEY_INSIDE ? "locked from the other side" : "unlocks when tried");
        } else {
          pc_item_name(d->Key_type, name, sizeof(name));
        }
        snprintf(buf, size, "the lock of the door to room %X%02X (%s)", d->Next_stage + 1, d->Next_room, name);
        return;
      }
    }
  }
}
