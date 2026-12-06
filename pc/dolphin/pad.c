/* Controller port. */

#include "types.h"
#include "platform/pc.h"

#include <string.h>

typedef struct PADStatus {
  ushort button;
  signed char stickX, stickY, substickX, substickY;
  uchar triggerLeft, triggerRight, analogA, analogB;
  signed char err;
} PADStatus;

#define PAD_ERR_NO_CONTROLLER -1 /* only the first port has one */

long PADInit(void) {
  return 1;
}

long PADReset(ulong mask) {
  return 1;
}

long PADRecalibrate(ulong mask) {
  return 1;
}

void PADControlMotor(long chan, ulong cmd) {
}

ulong PADRead(PADStatus *st) {
  PC_PAD p;

  pc_input_read(&p);
  memset(st, 0, sizeof(*st) * 4);
  st[0].button = p.buttons;
  st[0].stickX = p.x;
  st[0].stickY = p.y;
  st[0].substickX = p.cx;
  st[0].substickY = p.cy;
  st[0].triggerLeft = p.l;
  st[0].triggerRight = p.r;
  st[1].err = st[2].err = st[3].err = PAD_ERR_NO_CONTROLLER;
  return 0;
}
