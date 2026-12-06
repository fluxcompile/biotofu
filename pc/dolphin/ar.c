/* Auxiliary RAM. */

#include "os_types.h"
#include "platform/pc.h"

#include <string.h>

#define ARAM_SIZE 0x1000000

static uchar aram[ARAM_SIZE];

/* User data starts after the first 16 KB, as on the console. */
ulong ARInit(ulong *stack, ulong num) {
  return 0x4000;
}

ulong ARGetSize(void) {
  return ARAM_SIZE;
}

void ARQInit(void) {
}

void ARQReset(void) {
}

void ARQPostRequest(ARQ_REQUEST *req, ulong owner, ulong type, ulong prio, ulong src, ulong dst, ulong size,
                    void (*cb)(ulong req)) {
  ulong ofs = type == 0 ? dst : src;

  if (ofs > ARAM_SIZE || size > ARAM_SIZE - ofs) {
    pc_fatal("ARAM transfer outside: 0x%lx size 0x%lx", ofs, size);
  }
  if (type == 0) {
    memcpy(aram + ofs, (void *)src, size);
  } else {
    memcpy((void *)dst, aram + ofs, size);
  }
  if (cb) {
    cb((ulong)req);
  }
}
