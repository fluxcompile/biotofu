/* Controls: which key and which gamepad button stand for each GameCube button. They are kept in settings.ini as
   key_NAME and pad_NAME, and changed in the Controls window (Settings > Controls). */

#include "platform/pc.h"
#include "platform/win.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { BUTTON, STICK_UP, STICK_DOWN, STICK_LEFT, STICK_RIGHT, TRIGGER_L, TRIGGER_R };
enum { ID_DEFAULTS = 10, ID_KEY = 100, ID_PAD = 200, TIMER = 1 }; /* the Controls window */

#define FIXED -2 /* a row whose gamepad side is always a stick or trigger */
#define NONE SDL_GAMEPAD_BUTTON_INVALID
#define RESET_COMBO (PAD_B | PAD_X | PAD_START)

typedef struct BINDING {
  const char *label; /* the GameCube button */
  const char *name;  /* in settings.ini */
  const char *use;   /* what it does in the game, button type A */
  int kind;
  unsigned bit;
  SDL_Scancode def_key;
  int def_pad; /* an SDL_GamepadButton, NONE or FIXED */
  SDL_Scancode key;
  int pad;
} BINDING;

static BINDING rows[] = {
  {"D-pad up", "up", "Walk forward, aim up", BUTTON, PAD_UP, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
  {"D-pad down", "down", "Step back, aim down", BUTTON, PAD_DOWN, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
  {"D-pad left", "left", "Turn left", BUTTON, PAD_LEFT, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
  {"D-pad right", "right", "Turn right", BUTTON, PAD_RIGHT, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
  {"Stick up", "stick_up", "Same as the D-pad", STICK_UP, 0, SDL_SCANCODE_W, FIXED},
  {"Stick down", "stick_down", "", STICK_DOWN, 0, SDL_SCANCODE_S, FIXED},
  {"Stick left", "stick_left", "", STICK_LEFT, 0, SDL_SCANCODE_A, FIXED},
  {"Stick right", "stick_right", "", STICK_RIGHT, 0, SDL_SCANCODE_D, FIXED},
  {"A", "a", "Action, shoot while aiming, confirm", BUTTON, PAD_A, SDL_SCANCODE_X, SDL_GAMEPAD_BUTTON_SOUTH},
  {"B", "b", "Run (with forward), cancel", BUTTON, PAD_B, SDL_SCANCODE_Z, SDL_GAMEPAD_BUTTON_WEST},
  {"X", "x", "", BUTTON, PAD_X, SDL_SCANCODE_C, SDL_GAMEPAD_BUTTON_EAST},
  {"Y", "y", "Status screen", BUTTON, PAD_Y, SDL_SCANCODE_V, SDL_GAMEPAD_BUTTON_NORTH},
  {"L", "l", "", TRIGGER_L, 0, SDL_SCANCODE_Q, FIXED},
  {"R", "r", "Aim", TRIGGER_R, 0, SDL_SCANCODE_E, FIXED},
  {"Z", "z", "Map", BUTTON, PAD_Z, SDL_SCANCODE_TAB, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
  {"Start", "start", "Options, skip scenes and movies", BUTTON, PAD_START, SDL_SCANCODE_RETURN,
   SDL_GAMEPAD_BUTTON_START},
};
#define NUM_ROWS ((int)SDL_arraysize(rows))

static int loaded;
static PC_WIN win; /* the Controls window */
static HWND status, key_btn[NUM_ROWS], pad_btn[NUM_ROWS];
static int capture = -1, capture_pad;
static unsigned held; /* gamepad buttons that were down when the wait began */

static void load(void) {
  char name[32];
  const char *v;
  int i;

  loaded = 1;
  for (i = 0; i < NUM_ROWS; i++) {
    BINDING *b = &rows[i];

    b->key = b->def_key;
    b->pad = b->def_pad;
    snprintf(name, sizeof(name), "key_%s", b->name);
    if ((v = pc_setting(name))) {
      if (strcmp(v, "none") == 0) {
        b->key = SDL_SCANCODE_UNKNOWN;
      } else if (SDL_GetScancodeFromName(v) != SDL_SCANCODE_UNKNOWN) {
        b->key = SDL_GetScancodeFromName(v);
      }
    }
    snprintf(name, sizeof(name), "pad_%s", b->name);
    if (b->pad != FIXED && (v = pc_setting(name))) {
      if (strcmp(v, "none") == 0) {
        b->pad = NONE;
      } else if (SDL_GetGamepadButtonFromString(v) != NONE) {
        b->pad = SDL_GetGamepadButtonFromString(v);
      }
    }
  }
}

/* Writes every row, so the file shows the whole layout. */
static void save(void) {
  char name[32];
  int i;

  for (i = 0; i < NUM_ROWS; i++) {
    BINDING *b = &rows[i];

    snprintf(name, sizeof(name), "key_%s", b->name);
    pc_setting_set(name, b->key ? SDL_GetScancodeName(b->key) : "none");
    if (b->pad != FIXED) {
      snprintf(name, sizeof(name), "pad_%s", b->name);
      pc_setting_set(name, b->pad == NONE ? "none" : SDL_GetGamepadStringForButton(b->pad));
    }
  }
}

void pc_controls_read(PC_PAD *p, SDL_Gamepad *pad) {
  static int asked;
  const bool *keys = SDL_GetKeyboardState(NULL);
  unsigned from_pad = 0;
  int i;

  if (!loaded) {
    load();
  }
  for (i = 0; i < NUM_ROWS; i++) {
    BINDING *b = &rows[i];

    if (!((keys && b->key && keys[b->key]) || (pad && b->pad >= 0 && SDL_GetGamepadButton(pad, b->pad)))) {
      continue;
    }
    switch (b->kind) {
    case BUTTON:
      p->buttons |= b->bit;
      if (pad && b->pad >= 0 && SDL_GetGamepadButton(pad, b->pad)) {
        from_pad |= b->bit;
      }
      break;
    case STICK_UP:
      p->y += 100;
      break;
    case STICK_DOWN:
      p->y -= 100;
      break;
    case STICK_LEFT:
      p->x -= 100;
      break;
    case STICK_RIGHT:
      p->x += 100;
      break;
    case TRIGGER_L:
      p->l += 200;
      break;
    case TRIGGER_R:
      p->r += 200;
      break;
    }
  }
  /* B, X and Start held together reset the game. On a keyboard that is easily done by mistake, so the game doesn't see
     it from there; the player is asked instead. */
  if ((p->buttons & RESET_COMBO) == RESET_COMBO && (from_pad & RESET_COMBO) != RESET_COMBO) {
    p->buttons &= ~PAD_START;
    if (!asked) {
      asked = 1;
      pc_menu_ask_reset();
    }
  } else {
    asked = 0;
  }
}

/* Windows reports a key by its scan code (set 1); SDL names keys by USB usage. */
static SDL_Scancode from_windows(LPARAM lp) {
  static const SDL_Scancode plain[0x59] = {
    [0x01] = SDL_SCANCODE_ESCAPE, [0x02] = SDL_SCANCODE_1, [0x03] = SDL_SCANCODE_2, [0x04] = SDL_SCANCODE_3,
    [0x05] = SDL_SCANCODE_4, [0x06] = SDL_SCANCODE_5, [0x07] = SDL_SCANCODE_6, [0x08] = SDL_SCANCODE_7,
    [0x09] = SDL_SCANCODE_8, [0x0A] = SDL_SCANCODE_9, [0x0B] = SDL_SCANCODE_0, [0x0C] = SDL_SCANCODE_MINUS,
    [0x0D] = SDL_SCANCODE_EQUALS, [0x0E] = SDL_SCANCODE_BACKSPACE, [0x0F] = SDL_SCANCODE_TAB,
    [0x10] = SDL_SCANCODE_Q, [0x11] = SDL_SCANCODE_W, [0x12] = SDL_SCANCODE_E, [0x13] = SDL_SCANCODE_R,
    [0x14] = SDL_SCANCODE_T, [0x15] = SDL_SCANCODE_Y, [0x16] = SDL_SCANCODE_U, [0x17] = SDL_SCANCODE_I,
    [0x18] = SDL_SCANCODE_O, [0x19] = SDL_SCANCODE_P, [0x1A] = SDL_SCANCODE_LEFTBRACKET,
    [0x1B] = SDL_SCANCODE_RIGHTBRACKET, [0x1C] = SDL_SCANCODE_RETURN, [0x1D] = SDL_SCANCODE_LCTRL,
    [0x1E] = SDL_SCANCODE_A, [0x1F] = SDL_SCANCODE_S, [0x20] = SDL_SCANCODE_D, [0x21] = SDL_SCANCODE_F,
    [0x22] = SDL_SCANCODE_G, [0x23] = SDL_SCANCODE_H, [0x24] = SDL_SCANCODE_J, [0x25] = SDL_SCANCODE_K,
    [0x26] = SDL_SCANCODE_L, [0x27] = SDL_SCANCODE_SEMICOLON, [0x28] = SDL_SCANCODE_APOSTROPHE,
    [0x29] = SDL_SCANCODE_GRAVE, [0x2A] = SDL_SCANCODE_LSHIFT, [0x2B] = SDL_SCANCODE_BACKSLASH,
    [0x2C] = SDL_SCANCODE_Z, [0x2D] = SDL_SCANCODE_X, [0x2E] = SDL_SCANCODE_C, [0x2F] = SDL_SCANCODE_V,
    [0x30] = SDL_SCANCODE_B, [0x31] = SDL_SCANCODE_N, [0x32] = SDL_SCANCODE_M, [0x33] = SDL_SCANCODE_COMMA,
    [0x34] = SDL_SCANCODE_PERIOD, [0x35] = SDL_SCANCODE_SLASH, [0x36] = SDL_SCANCODE_RSHIFT,
    [0x37] = SDL_SCANCODE_KP_MULTIPLY, [0x38] = SDL_SCANCODE_LALT, [0x39] = SDL_SCANCODE_SPACE,
    [0x3A] = SDL_SCANCODE_CAPSLOCK, [0x3B] = SDL_SCANCODE_F1, [0x3C] = SDL_SCANCODE_F2, [0x3D] = SDL_SCANCODE_F3,
    [0x3E] = SDL_SCANCODE_F4, [0x3F] = SDL_SCANCODE_F5, [0x40] = SDL_SCANCODE_F6, [0x41] = SDL_SCANCODE_F7,
    [0x42] = SDL_SCANCODE_F8, [0x43] = SDL_SCANCODE_F9, [0x44] = SDL_SCANCODE_F10,
    [0x45] = SDL_SCANCODE_NUMLOCKCLEAR, [0x46] = SDL_SCANCODE_SCROLLLOCK, [0x47] = SDL_SCANCODE_KP_7,
    [0x48] = SDL_SCANCODE_KP_8, [0x49] = SDL_SCANCODE_KP_9, [0x4A] = SDL_SCANCODE_KP_MINUS,
    [0x4B] = SDL_SCANCODE_KP_4, [0x4C] = SDL_SCANCODE_KP_5, [0x4D] = SDL_SCANCODE_KP_6,
    [0x4E] = SDL_SCANCODE_KP_PLUS, [0x4F] = SDL_SCANCODE_KP_1, [0x50] = SDL_SCANCODE_KP_2,
    [0x51] = SDL_SCANCODE_KP_3, [0x52] = SDL_SCANCODE_KP_0, [0x53] = SDL_SCANCODE_KP_PERIOD,
    [0x56] = SDL_SCANCODE_NONUSBACKSLASH, [0x57] = SDL_SCANCODE_F11, [0x58] = SDL_SCANCODE_F12,
  };
  static const struct {
    unsigned char code;
    SDL_Scancode sc;
  } extended[] = {
    {0x1C, SDL_SCANCODE_KP_ENTER}, {0x1D, SDL_SCANCODE_RCTRL},  {0x35, SDL_SCANCODE_KP_DIVIDE},
    {0x37, SDL_SCANCODE_PRINTSCREEN}, {0x38, SDL_SCANCODE_RALT}, {0x47, SDL_SCANCODE_HOME},
    {0x48, SDL_SCANCODE_UP},       {0x49, SDL_SCANCODE_PAGEUP}, {0x4B, SDL_SCANCODE_LEFT},
    {0x4D, SDL_SCANCODE_RIGHT},    {0x4F, SDL_SCANCODE_END},    {0x50, SDL_SCANCODE_DOWN},
    {0x51, SDL_SCANCODE_PAGEDOWN}, {0x52, SDL_SCANCODE_INSERT}, {0x53, SDL_SCANCODE_DELETE},
    {0x5B, SDL_SCANCODE_LGUI},     {0x5C, SDL_SCANCODE_RGUI},   {0x5D, SDL_SCANCODE_APPLICATION},
  };
  unsigned code = (lp >> 16) & 0xFF;
  unsigned i;

  if (lp & (1 << 24)) {
    for (i = 0; i < SDL_arraysize(extended); i++) {
      if (extended[i].code == code) {
        return extended[i].sc;
      }
    }
    return SDL_SCANCODE_UNKNOWN;
  }
  return code < SDL_arraysize(plain) ? plain[code] : SDL_SCANCODE_UNKNOWN;
}

/* The Controls window. While it is open the game waits, as it does for a menu. Clicking a key or gamepad entry waits
   for the next key or button; one that another row has already is swapped with it. */

static const char *key_text(SDL_Scancode sc) {
  return sc ? SDL_GetScancodeName(sc) : "(none)";
}

/* Xbox names, as in the README. */
static const char *pad_text(const BINDING *b) {
  if (b->pad == FIXED) {
    return b->kind == TRIGGER_L ? "Left trigger" : b->kind == TRIGGER_R ? "Right trigger" : "Left stick";
  }
  switch (b->pad) {
  case NONE: return "(none)";
  case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
  case SDL_GAMEPAD_BUTTON_EAST: return "B";
  case SDL_GAMEPAD_BUTTON_WEST: return "X";
  case SDL_GAMEPAD_BUTTON_NORTH: return "Y";
  case SDL_GAMEPAD_BUTTON_BACK: return "Back";
  case SDL_GAMEPAD_BUTTON_START: return "Start";
  case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "Left stick click";
  case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "Right stick click";
  case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "Left shoulder";
  case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "Right shoulder";
  case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad up";
  case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad down";
  case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad left";
  case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad right";
  }
  return SDL_GetGamepadStringForButton(b->pad);
}

static void show_row(int i) {
  SetWindowTextA(key_btn[i], capture == i && !capture_pad ? "Press a key..." : key_text(rows[i].key));
  SetWindowTextA(pad_btn[i], capture == i && capture_pad ? "Press a button..." : pad_text(&rows[i]));
}

static void say(const char *fmt, ...) {
  char buf[256];
  va_list ap;

  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  SetWindowTextA(status, buf);
}

static unsigned buttons_down(SDL_Gamepad *g) {
  unsigned down = 0;
  int b;

  SDL_UpdateGamepads();
  for (b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && b < 32; b++) {
    if (b != SDL_GAMEPAD_BUTTON_GUIDE && SDL_GetGamepadButton(g, b)) {
      down |= 1u << b;
    }
  }
  return down;
}

static void stop_wait(void) {
  int i = capture;

  capture = -1;
  KillTimer(win.hwnd, TIMER);
  if (i >= 0) {
    show_row(i);
  }
}

static void wait_for(int i, int pad) {
  stop_wait();
  if (pad) {
    if (!pc_video_gamepad()) {
      say("No gamepad is connected.");
      return;
    }
    held = buttons_down(pc_video_gamepad());
    SetTimer(win.hwnd, TIMER, 20, NULL);
  }
  capture = i;
  capture_pad = pad;
  show_row(i);
  say("Press a %s for %s. Esc cancels, Backspace sets none.", pad ? "gamepad button" : "key", rows[i].label);
}

static void bind_key(int i, SDL_Scancode sc) {
  SDL_Scancode old = rows[i].key;
  int j;

  stop_wait();
  rows[i].key = sc;
  say("%s: %s.", rows[i].label, key_text(sc));
  for (j = 0; j < NUM_ROWS; j++) {
    if (j != i && sc && rows[j].key == sc) {
      rows[j].key = old;
      show_row(j);
      say("%s: %s. %s had it and now has %s.", rows[i].label, key_text(sc), rows[j].label, key_text(old));
      break;
    }
  }
  show_row(i);
  save();
}

static void bind_pad(int i, int pad) {
  int old = rows[i].pad, j;

  stop_wait();
  rows[i].pad = pad;
  say("%s: %s.", rows[i].label, pad_text(&rows[i]));
  for (j = 0; j < NUM_ROWS; j++) {
    if (j != i && pad != NONE && rows[j].pad == pad) {
      rows[j].pad = old;
      show_row(j);
      say("%s: %s. %s had it and now has %s.", rows[i].label, pad_text(&rows[i]), rows[j].label, pad_text(&rows[j]));
      break;
    }
  }
  show_row(i);
  save();
}

/* Keys go to whichever control has the focus, so they are taken from the message loop. 1 = taken */
static int take_key(const MSG *m) {
  SDL_Scancode sc;

  if (capture < 0) {
    return 0;
  }
  if (m->message == WM_KEYUP || m->message == WM_SYSKEYUP || m->message == WM_CHAR || m->message == WM_SYSCHAR) {
    return 1;
  }
  if (m->message != WM_KEYDOWN && m->message != WM_SYSKEYDOWN) {
    return 0;
  }
  sc = from_windows(m->lParam);
  if (sc == SDL_SCANCODE_ESCAPE) {
    stop_wait();
    say("");
  } else if (sc == SDL_SCANCODE_BACKSPACE) {
    if (capture_pad) {
      bind_pad(capture, NONE);
    } else {
      bind_key(capture, SDL_SCANCODE_UNKNOWN);
    }
  } else if (capture_pad) {
    /* only a gamepad button will do */
  } else if (sc == SDL_SCANCODE_F11) {
    say("F11 is kept for fullscreen. Choose another key.");
  } else if (sc == SDL_SCANCODE_LALT || sc == SDL_SCANCODE_RALT) {
    say("Alt is kept for the menu bar. Choose another key.");
  } else if (sc == SDL_SCANCODE_LCTRL || sc == SDL_SCANCODE_RCTRL) {
    say("Ctrl is kept for the shortcuts (Help > Window keys). Choose another key.");
  } else if (sc == SDL_SCANCODE_UNKNOWN) {
    say("That key can't be used. Choose another one.");
  } else {
    bind_key(capture, sc);
  }
  return 1;
}

static void poll_pad(void) {
  SDL_Gamepad *g = pc_video_gamepad();
  unsigned down, pressed;

  if (capture < 0 || !capture_pad) {
    return;
  }
  if (!g) {
    stop_wait();
    say("The gamepad was disconnected.");
    return;
  }
  down = buttons_down(g);
  held &= down;
  pressed = down & ~held;
  if (pressed) {
    bind_pad(capture, __builtin_ctz(pressed)); /* the lowest one */
  }
}

static void restore_defaults(void) {
  int i;

  stop_wait();
  for (i = 0; i < NUM_ROWS; i++) {
    rows[i].key = rows[i].def_key;
    rows[i].pad = rows[i].def_pad;
    show_row(i);
  }
  save();
  say("The default controls are back.");
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  int id = LOWORD(wp);

  switch (msg) {
  case WM_COMMAND:
    if (HIWORD(wp) != BN_CLICKED) {
      break;
    }
    if (id >= ID_PAD && id < ID_PAD + NUM_ROWS) {
      wait_for(id - ID_PAD, 1);
    } else if (id >= ID_KEY && id < ID_KEY + NUM_ROWS) {
      wait_for(id - ID_KEY, 0);
    } else if (id == ID_DEFAULTS) {
      restore_defaults();
    } else if (id == IDCANCEL) {
      DestroyWindow(w);
    }
    return 0;
  case WM_TIMER:
    poll_pad();
    return 0;
  case WM_CLOSE:
    DestroyWindow(w);
    return 0;
  case WM_DESTROY:
    KillTimer(w, TIMER);
    return 0;
  }
  return DefWindowProcA(w, msg, wp, lp);
}

void pc_controls_window(void *owner) {
  const int pad = 12, gap = 8, row_h = 26, w_label = 90, w_key = 140, w_pad = 150, w_use = 250;
  const int x_key = pad + w_label + gap, x_pad = x_key + w_key + gap, x_use = x_pad + w_pad + gap;
  const int width = x_use + w_use + pad;
  int i, y = pad + 24 + NUM_ROWS * row_h + gap;

  if (!loaded) {
    load();
  }
  pc_win_open(&win, owner, "BioTofuControls", "Controls", width, y + 20 + 10 + 28 + pad, proc);
  pc_win_add(&win, "STATIC", "GameCube", 0, pad, pad, w_label, 20, 0);
  pc_win_add(&win, "STATIC", "Keyboard", 0, x_key, pad, w_key, 20, 0);
  pc_win_add(&win, "STATIC", "Gamepad (Xbox names)", 0, x_pad, pad, w_pad, 20, 0);
  pc_win_add(&win, "STATIC", "In the game (button type A)", 0, x_use, pad, w_use, 20, 0);
  for (i = 0; i < NUM_ROWS; i++) {
    int ry = pad + 24 + i * row_h;

    pc_win_add(&win, "STATIC", rows[i].label, SS_CENTERIMAGE, pad, ry, w_label, 24, 0);
    key_btn[i] = pc_win_add(&win, "BUTTON", "", WS_TABSTOP | BS_PUSHBUTTON, x_key, ry, w_key, 24, ID_KEY + i);
    pad_btn[i] = pc_win_add(&win, "BUTTON", "", WS_TABSTOP | BS_PUSHBUTTON, x_pad, ry, w_pad, 24, ID_PAD + i);
    EnableWindow(pad_btn[i], rows[i].pad != FIXED);
    pc_win_add(&win, "STATIC", rows[i].use, SS_CENTERIMAGE, x_use, ry, w_use, 24, 0);
    show_row(i);
  }
  status = pc_win_add(&win, "STATIC", "Click an entry, then press the key or button for it.", 0, pad, y,
                      width - 2 * pad, 20, 0);
  y += 20 + 10;
  pc_win_add(&win, "BUTTON", "Restore defaults", WS_TABSTOP | BS_PUSHBUTTON, pad, y, 130, 28, ID_DEFAULTS);
  pc_win_add(&win, "BUTTON", "Close", WS_TABSTOP | BS_DEFPUSHBUTTON, width - pad - 90, y, 90, 28, IDCANCEL);
  capture = -1;
  pc_win_run(&win, take_key);
}
