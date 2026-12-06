/* The window's menu bar: Game, Settings, Cheats, Help. While a menu is open Windows runs its own loop, so the game waits.
   A chosen command is only noted here and done by pc_menu_run, between two frames. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

enum {
  ID_DISC = 1,
  ID_EXIT,
  ID_RESET,
  ID_FULLSCREEN,
  ID_TEXTURES, /* choose a folder */
  ID_NO_TEXTURES,
  ID_HEAL,
  ID_DAMAGE,
  ID_AMMO,
  ID_COUNTDOWN,
  ID_CLOCK,
  ID_DOORS,
  ID_FAST_SCENES,
  ID_LASER,
  ID_RIBBONS,
  ID_SAVE_COUNT,
  ID_NO_ENEMIES,
  ID_UNLOCK,
  ID_BOX,
  ID_SAVE,
  ID_CONTROLS,
  ID_INVENTORY,
  ID_KEYS_HELP,
  ID_LOG,
  ID_LIVE,
  ID_FLAGS,
  ID_ABOUT,
  ID_SCALE = 0x100,  /* + 0 (automatic) to 4 */
  ID_ROOM = 0x1000,  /* + room number */
};

static const struct {
  int key; /* with Ctrl */
  UINT id;
} shortcuts[] = {{'H', ID_HEAL}, {'N', ID_DAMAGE}, {'A', ID_AMMO},   {'K', ID_DOORS}, {'E', ID_NO_ENEMIES},
                 {'R', ID_FAST_SCENES}, {'I', ID_INVENTORY}, {'L', ID_LIVE}, {'F', ID_FLAGS}};

static HWND hwnd;
static HMENU bar, settings, view, tex_menu, cheats, rooms, scale_menu;
static WNDPROC sdl_proc;
static int pending;

static void check(HMENU m, UINT id, int on) {
  CheckMenuItem(m, id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
}

static void clear(HMENU m) {
  while (GetMenuItemCount(m) > 0) {
    DeleteMenu(m, 0, MF_BYPOSITION);
  }
}

/* Whether a command can be done now: some need a game, some a moment at which the game would open its status
   screen. The others can be done at any time. */
static int can_do(UINT id) {
  switch (id) {
  case ID_HEAL:
  case ID_AMMO:
  case ID_COUNTDOWN:
  case ID_UNLOCK:
  case ID_SAVE_COUNT:
    return pc_in_game();
  case ID_INVENTORY:
    return pc_inv_open();
  case ID_BOX:
  case ID_SAVE:
    return pc_game_ready();
  }
  return id < ID_ROOM || pc_in_game();
}

static void fill_cheats(void) {
  int i;

  for (i = 0; i < GetMenuItemCount(cheats); i++) {
    UINT id = GetSubMenu(cheats, i) == rooms ? ID_ROOM : GetMenuItemID(cheats, i);

    EnableMenuItem(cheats, i, MF_BYPOSITION | (can_do(id) ? MF_ENABLED : MF_GRAYED));
  }
  check(cheats, ID_DAMAGE, pc_cheat_no_damage);
  check(cheats, ID_AMMO, pc_cheat_ammo());
  check(cheats, ID_COUNTDOWN, pc_cheat_countdown_stopped());
  check(cheats, ID_CLOCK, pc_cheat_clock_stopped);
  check(cheats, ID_DOORS, pc_cheat_skip_doors);
  check(cheats, ID_FAST_SCENES, pc_cheat_fast_scenes);
  check(cheats, ID_LASER, pc_cheat_laser);
  check(cheats, ID_RIBBONS, pc_cheat_ribbons);
  check(cheats, ID_NO_ENEMIES, pc_cheat_no_enemies);
}

static void fill_textures(HMENU m) {
  char label[320];
  int n;
  const char *now = pc_textures_in_use(&n), *next = pc_setting("textures");

  clear(m);
  if (now) {
    snprintf(label, sizeof(label), "In use: %.200s (%d textures)", now, n);
  } else {
    snprintf(label, sizeof(label), "In use: none");
  }
  AppendMenuA(m, MF_STRING | MF_GRAYED, 0, label);
  if (next && strcmp(next, "1") != 0 && !(now ? strcmp(next, now) == 0 : strcmp(next, "0") == 0)) {
    snprintf(label, sizeof(label), "From the next start: %.200s", strcmp(next, "0") == 0 ? "none" : next);
    AppendMenuA(m, MF_STRING | MF_GRAYED, 0, label);
  }
  AppendMenuA(m, MF_SEPARATOR, 0, NULL);
  AppendMenuA(m, MF_STRING, ID_TEXTURES, "&Choose folder...");
  AppendMenuA(m, MF_STRING, ID_NO_TEXTURES, "&None");
}

static void fill_scale(HMENU m) {
  int i, scale = pc_setting_int("scale", 0);

  for (i = 0; i <= 4; i++) {
    check(m, ID_SCALE + i, i == scale);
  }
}

static void fill_rooms(HMENU m) {
  char label[48];
  HMENU stage = NULL;
  unsigned room, now = pc_room_now(), last = 0;

  /* Deleting a submenu entry destroys the submenu too. */
  clear(m);
  for (room = 0x100; room <= 0x8ff; room++) {
    if (!pc_room_exists(room)) {
      continue;
    }
    if (room >> 8 != last) {
      last = room >> 8;
      snprintf(label, sizeof(label), "Stage &%u", last);
      stage = CreatePopupMenu();
      AppendMenuA(m, MF_POPUP, (UINT_PTR)stage, label);
    }
    snprintf(label, sizeof(label), "Room %03X%s", room, room == now ? "  (here)" : "");
    AppendMenuA(stage, MF_STRING | (room == now ? MF_CHECKED : 0), ID_ROOM + room, label);
  }
}

/* Menus whose contents depend on the game are filled when they open. */
static void fill(HMENU m) {
  if (m == bar || m == cheats) {
    fill_cheats();
  } else if (m == settings) {
    check(m, ID_FULLSCREEN, pc_video_fullscreen());
  } else if (m == view) {
    check(m, ID_LIVE, pc_live_open());
    check(m, ID_FLAGS, pc_flags_open());
  } else if (m == tex_menu) {
    fill_textures(m);
  } else if (m == scale_menu) {
    fill_scale(m);
  } else if (m == rooms) {
    fill_rooms(m);
  }
}

static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_INITMENUPOPUP:
    fill((HMENU)wp);
    break;
  case WM_COMMAND:
    if (HIWORD(wp) == 0 && lp == 0) {
      pending = LOWORD(wp);
      return 0;
    }
    break;
  case WM_KEYDOWN:
    if ((GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) {
      size_t i;

      for (i = 0; i < SDL_arraysize(shortcuts); i++) {
        if ((int)wp == shortcuts[i].key) {
          if (!(lp & (1 << 30))) { /* not a repeat */
            pending = shortcuts[i].id;
          }
          return 0; /* not for the game */
        }
      }
    }
    break;
  }
  return CallWindowProcA(sdl_proc, w, msg, wp, lp);
}

static void say(const char *text) {
  MessageBoxA(hwnd, text, "BioTofu", MB_OK | MB_ICONINFORMATION);
}

static void quit(void) {
  SDL_Event e = {0};

  e.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&e);
}

/* Starts the program again with the same command line. 0 if it could not be started. */
int pc_start_again(void) {
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi;
  wchar_t exe[MAX_PATH];

  pc_settings_save(); /* the new run reads them */
  GetModuleFileNameW(NULL, exe, MAX_PATH);
  if (!CreateProcessW(exe, GetCommandLineW(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
    return 0;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 1;
}

/* Starts the program again, and quits this one. */
static void restart(void) {
  if (!pc_start_again()) {
    say("BioTofu could not be started again. Close it and start it yourself.");
    return;
  }
  quit();
}

void pc_menu_ask_reset(void) {
  pending = ID_RESET;
}

/* No is the default, so that Enter, which may be Start, doesn't confirm it. */
static void ask_reset(void) {
  if (MessageBoxA(hwnd,
                  "Reset the game? It goes back to the first title screen, as the console's Reset button does.\n\n"
                  "Progress since your last save is lost.",
                  "BioTofu", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
    restart();
  }
}

/* For settings used from the next start. */
static void ask_restart(const char *text) {
  char msg[1024];

  snprintf(msg, sizeof(msg), "%s\n\nRestart now? Progress since your last save is lost.", text);
  if (MessageBoxA(hwnd, msg, "BioTofu", MB_YESNO | MB_ICONQUESTION) == IDYES) {
    restart();
  }
}

static void choose_textures(void) {
  char msg[1024], *picked = pc_ask_folder();
  int n;

  if (!picked) {
    return;
  }
  n = pc_textures_count(picked);
  if (!n) {
    snprintf(msg, sizeof(msg),
             "%s has no replacement textures in it (files named tex1_..., PNG or DDS).\n\n"
             "Choose the folder of a Dolphin texture pack for this game, the one named GHA or a folder in it.",
             picked);
    say(msg);
  } else {
    pc_setting_set("textures", picked);
    snprintf(msg, sizeof(msg), "Found %d replacement textures in %s. Texture packs are loaded at start.", n, picked);
    ask_restart(msg);
  }
  SDL_free(picked);
}

/* Makes the windows and message boxes made from here on use Windows' current look (res/biotofu.manifest). */
static void use_current_look(void) {
  ACTCTXA ctx = {sizeof(ctx)};
  HANDLE h;
  ULONG_PTR cookie;

  ctx.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
  ctx.hModule = GetModuleHandleA(NULL);
  ctx.lpResourceName = MAKEINTRESOURCEA(2);
  h = CreateActCtxA(&ctx);
  if (h != INVALID_HANDLE_VALUE) {
    ActivateActCtx(h, &cookie); /* for the rest of the run */
  }
}

void pc_menu_init(void *window) {
  HMENU game = CreatePopupMenu(), help = CreatePopupMenu();
  static const char *scales[] = {"&Automatic  (1x, or 2x with a texture pack)", "&1x  (640x480)", "&2x  (1280x960)", "&3x  (1920x1440)",
                                 "&4x  (2560x1920)"};
  size_t i;

  hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
  if (!hwnd) {
    return;
  }
  use_current_look();
  bar = CreateMenu();
  settings = CreatePopupMenu();
  tex_menu = CreatePopupMenu();
  cheats = CreatePopupMenu();
  rooms = CreatePopupMenu();
  scale_menu = CreatePopupMenu();
  view = CreatePopupMenu();

  AppendMenuA(game, MF_STRING, ID_DISC, "Choose &disc image...");
  AppendMenuA(game, MF_SEPARATOR, 0, NULL);
  AppendMenuA(game, MF_STRING, ID_RESET, "&Reset...");
  AppendMenuA(game, MF_STRING, ID_EXIT, "E&xit\tAlt+F4");

  AppendMenuA(settings, MF_STRING, ID_FULLSCREEN, "&Fullscreen\tF11");
  for (i = 0; i < SDL_arraysize(scales); i++) {
    AppendMenuA(scale_menu, MF_STRING, ID_SCALE + i, scales[i]);
  }
  AppendMenuA(settings, MF_POPUP, (UINT_PTR)scale_menu, "Rendering &scale (from the next start)");
  AppendMenuA(settings, MF_POPUP, (UINT_PTR)tex_menu, "&Texture pack");
  AppendMenuA(settings, MF_STRING, ID_CONTROLS, "&Controls...");

  AppendMenuA(view, MF_STRING, ID_LIVE, "&Live status\tCtrl+L");
  AppendMenuA(view, MF_STRING, ID_FLAGS, "&Flags\tCtrl+F");

  AppendMenuA(cheats, MF_STRING, ID_HEAL, "Refill &health and cure poison\tCtrl+H");
  AppendMenuA(cheats, MF_STRING, ID_DAMAGE, "&No damage\tCtrl+N");
  AppendMenuA(cheats, MF_STRING, ID_AMMO, "Infinite &ammo\tCtrl+A");
  AppendMenuA(cheats, MF_STRING, ID_RIBBONS, "Infinite ink &ribbons");
  AppendMenuA(cheats, MF_STRING, ID_NO_ENEMIES, "No &enemies (from the next room)\tCtrl+E");
  AppendMenuA(cheats, MF_STRING, ID_COUNTDOWN, "Stop the &countdown");
  AppendMenuA(cheats, MF_STRING, ID_CLOCK, "Stop the &play time");
  AppendMenuA(cheats, MF_STRING, ID_DOORS, "S&kip door animations\tCtrl+K");
  AppendMenuA(cheats, MF_STRING, ID_FAST_SCENES, "&Fast-forward scenes\tCtrl+R");
  AppendMenuA(cheats, MF_STRING, ID_LASER, "&Laser sight");
  AppendMenuA(cheats, MF_SEPARATOR, 0, NULL);
  AppendMenuA(cheats, MF_POPUP, (UINT_PTR)rooms, "&Go to room");
  AppendMenuA(cheats, MF_STRING, ID_UNLOCK, "&Unlock all doors");
  AppendMenuA(cheats, MF_SEPARATOR, 0, NULL);
  AppendMenuA(cheats, MF_STRING, ID_INVENTORY, "&Inventory...\tCtrl+I");
  AppendMenuA(cheats, MF_SEPARATOR, 0, NULL);
  AppendMenuA(cheats, MF_STRING, ID_BOX, "Open the item &box");
  AppendMenuA(cheats, MF_STRING, ID_SAVE, "&Save the game");
  AppendMenuA(cheats, MF_STRING, ID_SAVE_COUNT, "Reset the save coun&t");

  AppendMenuA(help, MF_STRING, ID_KEYS_HELP, "&Window keys");
  AppendMenuA(help, MF_STRING, ID_LOG, "Show the &log");
  AppendMenuA(help, MF_STRING, ID_ABOUT, "&About BioTofu");

  AppendMenuA(bar, MF_POPUP, (UINT_PTR)game, "&Game");
  AppendMenuA(bar, MF_POPUP, (UINT_PTR)settings, "&Settings");
  AppendMenuA(bar, MF_POPUP, (UINT_PTR)view, "&View");
  AppendMenuA(bar, MF_POPUP, (UINT_PTR)cheats, "&Cheats");
  AppendMenuA(bar, MF_POPUP, (UINT_PTR)help, "&Help");

  sdl_proc = (WNDPROC)SetWindowLongPtrA(hwnd, GWLP_WNDPROC, (LONG_PTR)proc);
  pc_menu_show(1);
  pc_live_init(hwnd);
  pc_flags_init(hwnd);
}

/* Shown in a window, hidden in fullscreen. The game keeps its size. */
void pc_menu_show(int on) {
  int w, h;

  if (!hwnd || (GetMenu(hwnd) != NULL) == on) {
    return;
  }
  SDL_GetWindowSize(pc_video_window(), &w, &h);
  SetMenu(hwnd, on ? bar : NULL);
  if (on) {
    SDL_SetWindowSize(pc_video_window(), w, h);
  }
}

void pc_menu_run(void) {
  int id = pending, n;

  if (!id) {
    return;
  }
  pending = 0;
  if (!can_do(id) && id != ID_INVENTORY && id != ID_BOX && id != ID_SAVE) { /* a shortcut, outside a game */
    return;
  }
  if (id >= ID_ROOM) {
    pc_cheat_goto(id - ID_ROOM);
  } else if (id >= ID_SCALE) {
    if (pc_setting_int("scale", 0) != id - ID_SCALE) {
      pc_setting_set_int("scale", id - ID_SCALE);
      ask_restart("The new rendering scale is used from the next start.");
    }
  } else {
    switch (id) {
    case ID_DISC: {
      char *path = pc_disc_choose();

      if (path) {
        ask_restart("The new disc image is used from the next start.");
        SDL_free(path);
      }
      break;
    }
    case ID_EXIT:
      quit();
      break;
    case ID_RESET:
      ask_reset();
      break;
    case ID_FULLSCREEN:
      pc_video_set_fullscreen(!pc_video_fullscreen());
      break;
    case ID_TEXTURES:
      choose_textures();
      break;
    case ID_NO_TEXTURES:
      pc_setting_set("textures", "0");
      if (pc_textures_in_use(&n)) {
        ask_restart("No texture pack from the next start.");
      }
      break;
    case ID_HEAL:
      pc_cheat_heal();
      break;
    case ID_DAMAGE:
      pc_cheat_no_damage = !pc_cheat_no_damage;
      break;
    case ID_AMMO:
      pc_cheat_ammo_set(!pc_cheat_ammo());
      break;
    case ID_COUNTDOWN:
      pc_cheat_countdown_stop(!pc_cheat_countdown_stopped());
      break;
    case ID_CLOCK:
      pc_cheat_clock_stopped = !pc_cheat_clock_stopped;
      break;
    case ID_DOORS:
      pc_cheat_skip_doors = !pc_cheat_skip_doors;
      break;
    case ID_FAST_SCENES:
      pc_cheat_fast_scenes = !pc_cheat_fast_scenes;
      break;
    case ID_RIBBONS:
      pc_cheat_ribbons = !pc_cheat_ribbons;
      break;
    case ID_LASER:
      pc_cheat_laser = !pc_cheat_laser;
      break;
    case ID_SAVE_COUNT:
      pc_cheat_save_count_reset();
      break;
    case ID_NO_ENEMIES:
      pc_cheat_no_enemies_set(!pc_cheat_no_enemies);
      break;
    case ID_UNLOCK:
      pc_cheat_unlock();
      break;
    case ID_INVENTORY:
      if (pc_inv_open()) {
        pc_inventory_window(hwnd);
      } else {
        say("The inventory can't be changed right now: during a scene or a door, or with a command, the item box or the files open on the status screen.");
      }
      break;
    case ID_BOX:
      if (!pc_cheat_itembox()) {
        say("The item box can't be opened right now.");
      }
      break;
    case ID_SAVE:
      if (!pc_cheat_save()) {
        say("The game can't be saved right now.");
      }
      break;
    case ID_CONTROLS:
      pc_controls_window(hwnd);
      break;
    case ID_LIVE:
      pc_live_toggle();
      break;
    case ID_FLAGS:
      pc_flags_toggle();
      break;
    case ID_KEYS_HELP:
      say("F11: fullscreen. Esc: leave fullscreen.\n"
          "Alt, or Alt and a menu's underlined letter: the menu bar.\n"
          "Ctrl+H heal, Ctrl+N no damage, Ctrl+A infinite ammo, Ctrl+E no enemies, Ctrl+K skip doors, "
          "Ctrl+R fast-forward scenes, Ctrl+I inventory, "
          "Ctrl+L Live status, Ctrl+F Flags; also in fullscreen.\n\n"
          "The game's buttons are in Settings > Controls.\n\n"
          "B, X and Start held together reset the game, as on the console. From the keyboard BioTofu asks first; "
          "Game > Reset asks too.");
      break;
    case ID_LOG:
      pc_show_log();
      break;
    case ID_ABOUT:
      say("BioTofu: a native PC port of Resident Evil 2, built from a decompilation of the GameCube version.\n\n"
          "Not affiliated with Capcom. You need your own disc of the game.");
      break;
    }
  }
  /* Keys let go while a dialog had the keyboard would stay down for the game */
  SDL_ResetKeyboard();
}
