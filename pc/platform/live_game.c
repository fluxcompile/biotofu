/* What the Live status window shows, read from the running game. Nothing here changes it. */

#include "re2.h"
#include "enemy.h"
#include "status.h"
#include "platform/pc.h"

#include <stdio.h>
#include <string.h>

#define MAX_ENEMIES ((int)(sizeof(G.pEnemy) / sizeof(G.pEnemy[0])))

/* Each enemy slot's most life since its enemy came */
static struct {
  void *em;
  int id, top;
  unsigned room;
} seen[MAX_ENEMIES];

static const char *const routines[] = {"starting", "moving", "hurt", "dying", "in a scene", "hurt by an enemy",
                                       "killed by an enemy", "dead", "special"};

static void enemy_name(int id, char *buf, size_t size) {
  static const struct {
    uchar id;
    const char *name;
  } names[] = {{0x10, "Zombie (thin police)"}, {0x11, "Zombie (Brad)"}, {0x12, "Zombie (citizen)"},
               {0x13, "Zombie (woman)"}, {0x15, "Zombie (lab suit)"}, {0x16, "Zombie (lab coat)"},
               {0x17, "Zombie (rotting)"}, {0x18, "Zombie (man 1)"}, {0x1e, "Zombie (Marvin)"},
               {0x1f, "Zombie (man 2)"}, {0x20, "Zombie dog"}, {0x21, "Crow"},
               {0x22, "Licker"},       {0x23, "Alligator"},       {0x24, "Licker (evolved)"}, {0x25, "Spider"},
               {0x26, "Spider baby"},  {0x27, "G embryo"},        {0x28, "G adult"},      {0x29, "Cockroaches"},
               {0x2a, "Tyrant"},       {0x2b, "Tyrant (lab)"},    {0x2c, "Tyrant (burning)"}, {0x2d, "Wall hands"},
               {0x2e, "Ivy"},          {0x2f, "Ivy arm"},         {0x30, "G (form 1)"},   {0x31, "G (form 2)"},
               {0x33, "G (form 3)"},   {0x34, "G (form 4)"},      {0x36, "G (form 5)"},   {0x37, "G tentacle"},
               {0x39, "Poison ivy"},   {0x3a, "Giant moth"},      {0x3b, "Moth larvae"},  {0x3e, "Arm (scenery)"},
               {0x3f, "Plug (scenery)"}, {0x40, "Chief Irons 1"}, {0x41, "Ada"},          {0x42, "Chief Irons (hurt)"},
               {0x43, "Ada (hurt)"},   {0x44, "Ben 1"},           {0x45, "Sherry"},       {0x46, "Ben 2"},
               {0x47, "Annette 1"},    {0x48, "Kendo"},           {0x49, "Annette (hurt)"}, {0x4a, "Marvin"},
               {0x4b, "Mayor's daughter"}, {0x4f, "Sherry (jacket)"}, {0x50, "Leon"},     {0x51, "Claire"},
               {0x54, "Leon (hurt)"},  {0x55, "Claire (jacket)"}, {0x58, "Leon (extra 1)"}, {0x59, "Claire (extra 1)"},
               {0x5a, "Leon (extra 2)"}, {0x5b, "Claire (extra 2)"}};
  size_t i;

  for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
    if (names[i].id == id) {
      snprintf(buf, size, "%s", names[i].name);
      return;
    }
  }
  if (id >= 0x10 && id < 0x20) {
    snprintf(buf, size, "Zombie");
  } else {
    snprintf(buf, size, id >= 0x40 ? "Character %02X" : "Enemy %02X", id);
  }
}

static void state_name(const ENEMY_WORK *em, char *buf, size_t size) {
  int id = em->Id >= 0x10 && em->Id < 0x20 ? 0x10 : em->Id;
  const PC_MOVE_NAME *n;

  if (em->Routine_0 == RT_MOVE) {
    for (n = pc_move_names; n->name; n++) {
      if (n->id == id && n->move == em->Routine_1) {
        snprintf(buf, size, "%s", n->name);
        return;
      }
    }
    snprintf(buf, size, "moving (%d)", em->Routine_1);
  } else if (em->Routine_0 < sizeof(routines) / sizeof(routines[0])) {
    snprintf(buf, size, "%s", routines[em->Routine_0]);
  } else {
    snprintf(buf, size, "state %d", em->Routine_0);
  }
}

static void scenario(char *buf, size_t size) {
  const char *who = G.Status_flg & STAT_CLAIRE ? "Claire" : "Leon";

  if (G.System_flg & SYS_EX) {
    snprintf(buf, size, "Extreme Battle");
  } else if (G.System_flg & SYS_TOFU) {
    snprintf(buf, size, "The Tofu Survivor");
  } else if (G.System_flg & SYS_SURVIVOR) {
    snprintf(buf, size, "The 4th Survivor");
  } else {
    snprintf(buf, size, "%s %c%s", who, G.Status_flg & STAT_SCENARIO_B ? 'B' : 'A',
             G.System_flg & SYS_EASY ? ", easy" : "");
  }
}

void pc_live_read(PC_LIVE *s) {
  ENEMY_WORK *pl = PLAYER(&G), *em;
  STATUS *pSt = pc_module_sym("St");
  ITEM_DATA *items = pc_module_sym("Item_data_tbl");
  long *play_time = pc_module_sym("Play_time");
  int i, no;

  memset(s, 0, sizeof(*s));
  s->in_game = pc_in_game();
  if (!s->in_game) {
    return;
  }
  scenario(s->scenario, sizeof(s->scenario));
  if (G.Status_flg & STAT_SUB_PLAYER) {
    snprintf(s->player, sizeof(s->player), G.Status_flg & STAT_CLAIRE ? "Sherry" : "Ada");
  } else if (G.System_flg & SYS_TOFU) {
    snprintf(s->player, sizeof(s->player), "Tofu");
  } else if (G.System_flg & SYS_SURVIVOR) {
    snprintf(s->player, sizeof(s->player), "Hunk");
  } else {
    snprintf(s->player, sizeof(s->player), G.Status_flg & STAT_CLAIRE ? "Claire" : "Leon");
  }

  s->life = G.Player_Life;
  s->max_life = G.Player_Max_life;
  /* As the status screen judges it */
  if (G.Player_Poison_timer) {
    s->condition = PC_LIVE_POISON;
  } else if (s->life > s->max_life / 2) {
    s->condition = PC_LIVE_FINE;
  } else if (s->life > 40) {
    s->condition = PC_LIVE_CAUTION;
  } else if (s->life > 20) {
    s->condition = PC_LIVE_CAUTION2;
  } else {
    s->condition = PC_LIVE_DANGER;
  }
  s->x = pl->Pos_x;
  s->y = pl->Pos_y;
  s->z = pl->Pos_z;
  s->facing = (pl->Cdir_y & 0xfff) * 360 / 4096;

  s->room = pc_room_now();
  s->cut = G.Cut_no;
  s->play_time = play_time ? *play_time : 0;
  s->saves = G.Save_cnt;

  s->ammo = -1;
  no = pSt ? pSt->Equip_item_no : 0x80;
  if (no < G.Max_item_num && G.Item_work[no].Id) {
    int id = G.Item_work[no].Id;

    pc_item_name(id, s->weapon, sizeof(s->weapon));
    s->ammo = G.Item_work[no].Num;
    s->percent = items && (items[id].Item_num_col & 0x80);
    s->infinite = id < 32 && (G.Weapon_mugen & 0x80000000U >> id); /* as Flg_ck reads it */
  }

  if ((G.Status_flg & STAT_DOOR_LOAD) || (G.System_flg & (SYS_DOOR | SYS_ROOM_CHG))) {
    return; /* the enemy list is being replaced */
  }
  for (i = 1; i < MAX_ENEMIES; i++) {
    PC_LIVE_ENEMY one = {0}, *e;
    int k, life;

    em = G.pEnemy[i];
    if (!em || !(em->Be_flg & BE_ACTIVE) || em->Id < 0x10) {
      seen[i].em = NULL;
      continue;
    }
    /* Max_life is no maximum for most enemies: the most it has had since it came stands in for it */
    life = em->Life > 0 ? em->Life : 0;
    if (seen[i].em != em || seen[i].id != em->Id || seen[i].room != s->room) {
      seen[i].em = em;
      seen[i].id = em->Id;
      seen[i].room = s->room;
      seen[i].top = 0;
    }
    if (life > seen[i].top) {
      seen[i].top = life;
    }
    one.count = 1;
    one.life = life;
    one.top = seen[i].top;
    one.dead = em->Routine_0 == RT_DEAD || em->Routine_0 == RT_DIE || em->Routine_0 == RT_EM_DIE;
    enemy_name(em->Id, one.name, sizeof(one.name));
    state_name(em, one.state, sizeof(one.state));
    s->num_enemies++;
    /* A swarm is one row per state */
    for (k = 0; k < s->num_rows; k++) {
      e = &s->enemy[k];
      if (e->dead == one.dead && !strcmp(e->name, one.name) && !strcmp(e->state, one.state)) {
        e->count++;
        e->life += one.life;
        e->top += one.top;
        break;
      }
    }
    if (k == s->num_rows && s->num_rows < PC_LIVE_ENEMIES) {
      s->enemy[s->num_rows++] = one;
    }
  }
}
