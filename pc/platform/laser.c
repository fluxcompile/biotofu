/* The laser sight: while the player aims, a line from the gun hand to the enemy the game aims at, else to the first
   wall ahead. Read from the game when a picture is shown; nothing here changes it. */

#include "re2.h"
#include "enemy.h"
#include "player.h"
#include "platform/pc.h"

#include <math.h>

#define WEAPON_OUT 5  /* Routine_1 in RT_MOVE */
#define HAND 11       /* the body part that holds the gun */
#define REACH 20000   /* how far the beam goes with nothing in the way */
#define NEAR_Z 64     /* the beam is cut where it comes this close to the camera */
#define AIM_SLOPE 0.5 /* height change per unit of distance when aiming up or down */

int pc_cheat_laser;

typedef struct {
  float x, y, z;
} POINT3;

static const MATRIX *ws;                                                  /* the room camera's world-to-screen matrix */
static ulong (*ck_line)(VECTOR *pV1, VECTOR *pV2, ulong Att, ulong Flg); /* Sca_ck_line: is a wall in the way */

static POINT3 to_camera(POINT3 p) {
  const MATRIX *m = ws;
  POINT3 c;

  c.x = (m->m[0][0] * p.x + m->m[0][1] * p.y + m->m[0][2] * p.z) / 4096 + m->t[0];
  c.y = (m->m[1][0] * p.x + m->m[1][1] * p.y + m->m[1][2] * p.z) / 4096 + m->t[1];
  c.z = (m->m[2][0] * p.x + m->m[2][1] * p.y + m->m[2][2] * p.z) / 4096 + m->t[2];
  return c;
}

/* As the game projects: 320 x 240 around (160, 120), then doubled to the picture */
static void to_screen(POINT3 c, float h, float *x, float *y) {
  *x = 2 * (160 + h * c.x / c.z);
  *y = 2 * (120 + h * c.y / c.z);
}

/* How far toward `to` the beam gets before a wall, by halving. */
static POINT3 first_wall(POINT3 from, POINT3 to) {
  VECTOR a = {(long)from.x, (long)from.y, (long)from.z}, b;
  float lo = 0, hi = 1, t;
  int i;

  b.vx = (long)to.x, b.vy = (long)to.y, b.vz = (long)to.z;
  if (!ck_line(&a, &b, 0x80, 1)) {
    return to;
  }
  for (i = 0; i < 14; i++) {
    t = (lo + hi) / 2;
    b.vx = (long)(from.x + (to.x - from.x) * t);
    b.vy = (long)(from.y + (to.y - from.y) * t);
    b.vz = (long)(from.z + (to.z - from.z) * t);
    if (ck_line(&a, &b, 0x80, 1)) {
      hi = t;
    } else {
      lo = t;
    }
  }
  to.x = from.x + (to.x - from.x) * lo;
  to.y = from.y + (to.y - from.y) * lo;
  to.z = from.z + (to.z - from.z) * lo;
  return to;
}

/* The beam on the picture (EFB_W x EFB_H); 0 if none now. */
int pc_laser_line(float *x0, float *y0, float *x1, float *y1) {
  ENEMY_WORK *pl = PLAYER(&G), *em;
  POINT3 from, to, a, b;
  float angle, h, t;

  if (!pc_cheat_laser || !pc_in_game() || !G.pRoom || pl->Routine_0 != RT_MOVE || pl->Routine_1 != WEAPON_OUT ||
      !(pl->Status_flg & ACT_AIM_MASK) || !pl->pSin_parts_ptr ||
      (G.Status_flg & (STAT_EVENT | STAT_DOOR_LOAD)) || (G.System_flg & (SYS_DOOR | SYS_MOVIE | SYS_ROOM_CHG))) {
    return 0;
  }
  ws = pc_module_sym("GsWSMATRIX");
  ck_line = (ulong(*)(VECTOR *, VECTOR *, ulong, ulong))pc_module_sym("Sca_ck_line");
  if (!ws || !ck_line) {
    return 0;
  }
  from.x = pl->pSin_parts_ptr[HAND].Workm.t[0];
  from.y = pl->pSin_parts_ptr[HAND].Workm.t[1];
  from.z = pl->pSin_parts_ptr[HAND].Workm.t[2];
  em = pl->pEnemy_ptr;
  if (em && em != pl && (em->Be_flg & BE_ACTIVE) && em->Life >= 0 && em->pSin_parts_ptr) {
    /* where the game's shot check aims */
    to.x = em->Atd[0].X;
    to.y = em->pSin_parts_ptr[em->Neck_no].Workm.t[1];
    to.z = em->Atd[0].Z;
  } else {
    angle = pl->Cdir_y * (float)(2 * M_PI / 4096);
    to.x = from.x + REACH * cosf(angle);
    to.z = from.z - REACH * sinf(angle);
    to.y = from.y;
    if (pl->Status_flg & ACT_AIM_UP) {
      to.y -= REACH * AIM_SLOPE;
    } else if (pl->Status_flg & ACT_AIM_DOWN) {
      to.y += REACH * AIM_SLOPE;
    }
    to = first_wall(from, to);
  }

  a = to_camera(from);
  b = to_camera(to);
  if (a.z < NEAR_Z && b.z < NEAR_Z) {
    return 0;
  }
  if (a.z < NEAR_Z || b.z < NEAR_Z) {
    POINT3 *n = a.z < NEAR_Z ? &a : &b, *f = a.z < NEAR_Z ? &b : &a;

    t = (NEAR_Z - f->z) / (n->z - f->z);
    n->x = f->x + (n->x - f->x) * t;
    n->y = f->y + (n->y - f->y) * t;
    n->z = NEAR_Z;
  }
  h = G.pRoom->pRcut[G.Cut_no].ViewR >> 7;
  to_screen(a, h, x0, y0);
  to_screen(b, h, x1, y1);
  return 1;
}
