/* Video timing. A retrace happens every 1/59.94 s; its callbacks run from pc_poll, between two steps of the game. */

#include "gx_types.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>

#define RETRACE_NS 16683350

unsigned pc_retrace;
int pc_black = 1;
static void (*pre_cb)(ulong);
static void (*post_cb)(ulong);
static Uint64 next_retrace;
static int in_poll;
VI_DATA HSD_VIData;

static void retrace(void) {
  pc_retrace++;
  pc_video_events();
  if (pc_video_window()) {
    pc_menu_run();
    pc_script_run();
    pc_cheat_run();
    pc_flags_run();
    pc_game_watch();
  }
  pc_settings_save();
  if (pre_cb) {
    pre_cb(pc_retrace);
  }
  if (post_cb) {
    post_cb(pc_retrace);
  }
  pc_threads_retrace();
  pc_sound_retrace();
}

static void poll(void) {
  Uint64 now;

  if (in_poll) {
    return;
  }
  in_poll = 1;
  pc_dvd_callbacks();
  if (!pc_fast && !pc_cheat_door_rush()) {
    now = SDL_GetTicksNS();
    if (next_retrace == 0 || now > next_retrace + 8 * (Uint64)RETRACE_NS) {
      next_retrace = now; /* first time, or after a long stop: don't try to catch up */
    }
    while (now >= next_retrace) {
      next_retrace += RETRACE_NS / pc_cheat_speed();
      retrace();
    }
  }
  pc_sound_run();
  in_poll = 0;
}

void pc_poll(void) {
  if (pc_int_off()) {
    return;
  }
  if (!pc_thread_is_main()) {
    pc_thread_poll();
    return;
  }
  poll();
}

void pc_idle(void) {
  int i, fast = pc_fast || pc_cheat_door_rush();

  if (!pc_thread_is_main()) {
    pc_thread_wait();
    return;
  }
  if (in_poll) {
    return;
  }
  /* Enough steps for a movie picture or two, but a retrace must not wait for them. */
  for (i = 0; i < 100 && pc_threads_idle(); i++) {
    if (!fast && SDL_GetTicksNS() >= next_retrace) {
      break;
    }
  }
  if (fast) {
    in_poll = 1;
    retrace();
    in_poll = 0;
  } else {
    SDL_DelayNS(500000);
  }
  poll();
}

void pc_sleep(unsigned ms) {
  unsigned end = pc_retrace + ms * 60 / 1000 + 1;

  while ((int)(end - pc_retrace) > 0) {
    if (in_poll && pc_thread_is_main()) {
      return; /* a callback can't wait */
    }
    pc_idle();
  }
}

void VIInit(void) {
}

/* The game waits by comparing the count with an earlier one. */
ulong VIGetRetraceCount(void) {
  static ulong last = -1;

  pc_poll();
  if (pc_retrace == last) {
    pc_idle();
  }
  last = pc_retrace;
  return last;
}

void VIWaitForRetrace(void) {
  ulong t = pc_retrace;

  while (pc_retrace == t) {
    pc_idle();
  }
}

void VISetBlack(long black) {
  pc_black = black != 0;
}

ulong VIGetNextField(void) {
  return pc_retrace & 1;
}

ulong VIGetTvFormat(void) {
  return 0; /* NTSC */
}

/* The library's side of it. */
void HSD_VISetUserPreRetraceCallback(void (*cb)(ulong)) {
  pre_cb = cb;
}

void HSD_VISetUserPostRetraceCallback(void (*cb)(ulong)) {
  post_cb = cb;
}

void HSD_VISetBlack(long black) {
  HSD_VIData.black = black;
  pc_black = black != 0;
}

void HSD_VISetConfigure(GXRenderModeObj *rmode) {
  HSD_VIData.rmode = *rmode;
}

long HSD_VIGetEFBDrawEnable(void) {
  return 1;
}

void HSD_VISetEFBDrawDone(void) {
}

void HSD_VISetXFBDrawDone(void) {
}

void HSD_VICopyXFBAsync(long pass) {
  gx_present(HSD_VIData.update_clr);
}
