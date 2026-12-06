/* The cheats, and --room: what the menu and the command line change in the running game. */

#include "re2.h"
#include "sce.h"
#include "status.h"
#include "sub.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#define SCE_DOOR_AOT 0x3b    /* 32 bytes; the door's data at 14 */
#define SCE_DOOR_AOT_4P 0x68 /* 40 bytes, the area as four corners; the door's data at 22 */
#define ROOM_FILE_MAX 0x400000
#define INFINITE_AMMO 0x7fffd000 /* every weapon but the gatling gun, whose infinite ammo is a reward the game keeps */

static unsigned wanted; /* room to go to as soon as the game is ready, 0 = none */
static IN_DOOR_WORK door;
static struct { /* doors found that lead to a room */
  unsigned room;
  IN_DOOR_WORK in;
} entries[64];
static int num_entries;

static ulong enemies_kept[2][8]; /* the enemy flags before "No enemies", given back when it is turned off */
static int have_enemies_kept;

int pc_cheat_no_damage, pc_cheat_clock_stopped, pc_cheat_skip_doors, pc_cheat_no_enemies, pc_cheat_fast_scenes, pc_cheat_ribbons;

/* A room was asked for and the game is not there yet. */
int pc_cheat_going(void) {
  return wanted != 0;
}

/* Where the player comes in: a door of another room that leads there. Its data has the place, the direction, the
   floor and the camera, as when the player walks through it. Room scripts set doors with two commands. */

/* A door command at p, checked closely because the whole room file is searched, not only its scripts. */
static const IN_DOOR_WORK *door_at(const uchar *p, const uchar *end) {
  const IN_DOOR_WORK *in;
  ushort w, d;

  if (*p == SCE_DOOR_AOT && p + 32 <= end) {
    in = (const IN_DOOR_WORK *)(p + 14);
    memcpy(&w, p + 10, 2), memcpy(&d, p + 12, 2);
  } else if (*p == SCE_DOOR_AOT_4P && p + 40 <= end) {
    in = (const IN_DOOR_WORK *)(p + 22);
    w = d = 1;
  } else {
    return NULL;
  }
  if (p[1] >= 32 || p[2] != 1 || !w || !d || w > 30000 || d > 30000 || in->Next_stage % 9 > 6 ||
      in->Next_room >= 0x30 || in->Next_cut >= 32 || in->Next_nfloor >= 16) {
    return NULL;
  }
  return in;
}

static unsigned door_target(const IN_DOOR_WORK *in) {
  return (in->Next_stage % 9 + 1) << 8 | in->Next_room;
}

/* Searches the rooms of the same stage first, then all. 0 if no door leads there. */
static int find_entry(unsigned room, IN_DOOR_WORK *out) {
  char name[32];
  uchar *buf, *p;
  unsigned from;
  long n;
  int i, pass;

  for (i = 0; i < num_entries; i++) {
    if (entries[i].room == room) {
      *out = entries[i].in;
      return 1;
    }
  }
  if (!(buf = SDL_malloc(ROOM_FILE_MAX))) {
    return 0;
  }
  for (pass = 0; pass < 2; pass++) {
    for (from = 0x100; from <= 0x8ff; from++) {
      if (from == room || (from >> 8 == room >> 8) == pass || !pc_room_exists(from)) {
        continue;
      }
      pc_room_file(name, from);
      n = Adt_load(name, buf, LOAD_MODE);
      for (p = buf; n > 0 && p < buf + n; p++) {
        const IN_DOOR_WORK *in = door_at(p, buf + n);

        if (in && door_target(in) == room) {
          *out = *in;
          if (num_entries < (int)SDL_arraysize(entries)) {
            entries[num_entries].room = room;
            entries[num_entries++].in = *in;
          }
          SDL_free(buf);
          return 1;
        }
      }
    }
  }
  SDL_free(buf);
  return 0;
}

void pc_cheat_goto(unsigned room) {
  wanted = room;
}

/* Full health, and poison cured as a blue herb cures it. */
void pc_cheat_heal(void) {
  PLAYER(&G)->Life = PLAYER(&G)->Max_life;
  G.Player_Poison_timer = 0;
}

void pc_cheat_unlock(void) {
  memset(G.Key_flg, 0xff, sizeof(G.Key_flg));
}

/* The game's own switch for the countdown: it stops and leaves the screen, and goes on from the same time once
   cleared. */
int pc_cheat_countdown_stopped(void) {
  return (G.Status_flg & STAT_TIMER_OFF) != 0;
}

void pc_cheat_countdown_stop(int on) {
  if (on) {
    G.Status_flg |= STAT_TIMER_OFF;
  } else {
    G.Status_flg &= ~STAT_TIMER_OFF;
  }
}

/* A door's animation then runs as fast as the machine can and is not shown. */
int pc_cheat_door_rush(void) {
  return pc_cheat_skip_doors && pc_in_game() && (G.System_flg & SYS_DOOR);
}

/* How many times as fast as normal the game runs: during a scene the script goes on as usual, only sooner. */
int pc_cheat_speed(void) {
  return pc_cheat_fast_scenes && pc_in_game() && (G.Status_flg & STAT_EVENT) && !(G.System_flg & SYS_MOVIE) ? 4 : 1;
}

/* Takes back the play time of the last retrace; a bigger change, such as loading a game, is kept. */
static void hold_clock(void) {
  static long last;
  long *play_time = pc_module_sym("Play_time");
  long step;

  if (!play_time) {
    return;
  }
  step = *play_time - last;
  if (pc_cheat_clock_stopped && step > 0 && step <= 4) {
    *play_time = last;
  }
  last = *play_time;
}

/* Infinite ammo is saved with the game. */
int pc_cheat_ammo(void) {
  return (G.Weapon_mugen & INFINITE_AMMO) == INFINITE_AMMO;
}

void pc_cheat_ammo_set(int on) {
  if (on) {
    G.Weapon_mugen |= INFINITE_AMMO;
  } else {
    G.Weapon_mugen &= ~INFINITE_AMMO;
  }
}

/* 0 = not now */
int pc_cheat_itembox(void) {
  GAME_WORK *pGame = pc_module_sym("Game");
  STATUS *pSt = pc_module_sym("St");

  if (!pc_game_ready() || !pSt) {
    return 0;
  }
  pGame->Stop_bak = G.Stop_flg;
  G.Stop_flg |= STOP_ALL;
  pSt->St_type = 1; /* item box */
  G.Status_flg |= STAT_STATUS_SCREEN | STAT_STATUS_LOCK;
  pGame->Doordemo_flg = 1;
  return 1;
}

/* The save count the results screen shows, back to none. */
int pc_cheat_save_count_reset(void) {
  if (!pc_in_game()) {
    return 0;
  }
  G.Save_cnt = 0;
  return 1;
}

/* The save screen, with the name of the last typewriter used. 0 = not now */
int pc_cheat_save(void) {
  GAME_WORK *pGame = pc_module_sym("Game");

  if (!pc_game_ready()) {
    return 0;
  }
  pGame->Stop_bak = G.Stop_flg;
  G.Stop_flg |= STOP_ALL;
  G.System_flg |= SYS_SAVE;
  pGame->Doordemo_flg = 1;
  return 1;
}

/* Room scripts leave out an enemy whose flag is on: the game sets it when the enemy is killed. Enemy_flg is used in the
   first three stages, Enemy_flg2 after them and in the survivor modes. Enemies whose script gives no flag still come. */
static int all_enemies_gone(void) {
  int i;

  for (i = 0; i < 8; i++) {
    if (G.Enemy_flg[i] != ~0UL || G.Enemy_flg2[i] != ~0UL) {
      return 0;
    }
  }
  return 1;
}

static void hold_enemies(void) {
  if (!pc_cheat_no_enemies || !pc_in_game()) {
    return;
  }
  if (!have_enemies_kept || !all_enemies_gone()) { /* turned on, or another game was loaded since */
    memcpy(enemies_kept[0], G.Enemy_flg, sizeof(G.Enemy_flg));
    memcpy(enemies_kept[1], G.Enemy_flg2, sizeof(G.Enemy_flg2));
    have_enemies_kept = 1;
  }
  memset(G.Enemy_flg, 0xff, sizeof(G.Enemy_flg));
  memset(G.Enemy_flg2, 0xff, sizeof(G.Enemy_flg2));
}

/* Turned off, the flags are as they were before, unless another game was loaded meanwhile. Enemies killed while it
   was on, in the room where it was turned on, come back with them. */
void pc_cheat_no_enemies_set(int on) {
  if (!on && have_enemies_kept && all_enemies_gone()) {
    memcpy(G.Enemy_flg, enemies_kept[0], sizeof(G.Enemy_flg));
    memcpy(G.Enemy_flg2, enemies_kept[1], sizeof(G.Enemy_flg2));
  }
  have_enemies_kept = 0;
  pc_cheat_no_enemies = on;
  hold_enemies();
}

/* Every retrace. */
void pc_cheat_run(void) {
  GAME_WORK *pGame;

  if (pc_cheat_no_damage && pc_in_game()) {
    pc_cheat_heal();
  }
  hold_enemies();
  hold_clock();
  pGame = pc_module_sym("Game");
  if (wanted && pGame && !pGame->Doordemo_flg) {
    pc_log("Go to room %03X", wanted);
    if (!find_entry(wanted, &door)) {
      pc_log("no door leads to room %03X: the player starts at its origin", wanted);
      memset(&door, 0, sizeof(door));
    }
    door.Next_stage = (wanted >> 8) - 1;
    door.Next_room = wanted & 0xff;
    pc_cheat_heal();
    G.pSce_aot_on = &door;
    G.Stop_flg |= STOP_ALL;
    pGame->Doordemo_flg = 1;
    wanted = 0;
  }
}
