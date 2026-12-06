/* What the command line schedules by retrace (--press, --room, --key, --shot, --stop), done when its retrace comes. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

#define MAX_EVENTS 512

typedef enum { PRESS, ROOM, KEY, SHOT, STOP } KIND;

static struct {
  KIND kind;
  unsigned at, len, value; /* len: retraces a press lasts; value: its buttons, or the room */
  const char *text;        /* the key, or the picture's file */
  int done;
} events[MAX_EVENTS];
static int num_events;

static void add(KIND kind, unsigned at, unsigned len, unsigned value, const char *text) {
  if (num_events == MAX_EVENTS) {
    pc_fatal("more than %d events on the command line", MAX_EVENTS);
  }
  events[num_events].kind = kind;
  events[num_events].at = at;
  events[num_events].len = len;
  events[num_events].value = value;
  events[num_events++].text = text;
}

void pc_script_press(unsigned at, unsigned len, unsigned buttons) {
  add(PRESS, at, len, buttons, NULL);
}

void pc_script_room(unsigned at, unsigned room) {
  add(ROOM, at, 0, room, NULL);
}

void pc_script_key(unsigned at, const char *name) {
  add(KEY, at, 0, 0, name);
}

void pc_script_shot(unsigned at, const char *path) {
  add(SHOT, at, 0, 0, path);
}

void pc_script_stop(unsigned at) {
  add(STOP, at, 0, 0, NULL);
}

static void push_key(const char *name) {
  SDL_Event e = {0};

  e.type = SDL_EVENT_KEY_DOWN;
  e.key.scancode = SDL_GetScancodeFromName(name);
  e.key.key = SDL_GetKeyFromScancode(e.key.scancode, SDL_KMOD_NONE, false);
  e.key.down = 1;
  e.key.windowID = SDL_GetWindowID(pc_video_window());
  SDL_PushEvent(&e);
  e.type = SDL_EVENT_KEY_UP;
  e.key.down = 0;
  SDL_PushEvent(&e);
}

/* Every retrace. Rooms go one at a time, in the order given: the next waits until the game is in the last one. */
void pc_script_run(void) {
  int i, room_taken = pc_cheat_going();

  for (i = 0; i < num_events; i++) {
    if (events[i].done || pc_retrace < events[i].at) {
      continue;
    }
    switch (events[i].kind) {
    case ROOM:
      if (!room_taken) {
        pc_cheat_goto(events[i].value);
        events[i].done = room_taken = 1;
      }
      break;
    case KEY:
      push_key(events[i].text);
      events[i].done = 1;
      break;
    case STOP:
      SDL_Quit();
      exit(0);
    default: /* presses are read with the pad, pictures taken when one is shown */
      break;
    }
  }
}

/* The buttons that presses hold down now. */
unsigned pc_script_buttons(void) {
  unsigned buttons = 0;
  int i;

  for (i = 0; i < num_events; i++) {
    if (events[i].kind == PRESS && pc_retrace - events[i].at < events[i].len) {
      buttons |= events[i].value;
    }
  }
  return buttons;
}

/* A picture to save now, NULL if none; each is given once. */
const char *pc_script_shot_due(void) {
  int i;

  for (i = 0; i < num_events; i++) {
    if (events[i].kind == SHOT && !events[i].done && pc_retrace >= events[i].at) {
      events[i].done = 1;
      return events[i].text;
    }
  }
  return NULL;
}
