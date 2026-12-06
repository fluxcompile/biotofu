/* The Live status window (View > Live status): the player, where the game is, the weapon in hand and the enemies of
   the room, read again ten times a second while the game runs. It stays beside the game's window, never takes the
   keyboard from it, and is hidden in fullscreen. settings.ini: live (open at the last exit), live_x, live_y. */

#include "platform/pc.h"
#include "platform/win.h"

#include <stdio.h>
#include <string.h>

#define WIDTH 300
#define PAD 10
#define LINE 18
#define HEADING 24
#define BAR_H 8
#define BAR_GAP 6
#define MAX_ROWS 10
#define S(v) MulDiv(v, panel.dpi, 96)

static void draw(HDC dc);
static void tick(void);

static PC_PANEL panel = {"live", "Live status", draw, tick};
static PC_LIVE live;

static const COLORREF conditions[] = {RGB(48, 160, 64), RGB(214, 180, 0), RGB(230, 120, 0), RGB(210, 44, 44),
                                      RGB(150, 64, 190)};
static const char *const condition_names[] = {"Fine", "Caution", "Caution", "Danger", "Poison"};

int pc_live_open(void) {
  return panel.open;
}

static int rows(void) {
  return live.num_rows < MAX_ROWS ? live.num_rows : MAX_ROWS;
}

/* Height of the contents at 96 dpi. */
static int contents_height(void) {
  if (!live.in_game) {
    return PAD * 2 + LINE;
  }
  return PAD + HEADING + LINE + BAR_H + BAR_GAP + LINE + HEADING + 2 * LINE + HEADING + LINE + HEADING +
         (live.num_rows ? rows() * (LINE + BAR_H + BAR_GAP) + (live.num_rows > MAX_ROWS) * LINE : LINE) + PAD;
}

static void text(HDC dc, int x, int y, const char *s) {
  pc_panel_text(&panel, dc, x, y, s);
}

static void text_right(HDC dc, int y, const char *s) {
  SIZE size;

  GetTextExtentPoint32A(dc, s, (int)strlen(s), &size);
  TextOutA(dc, S(WIDTH - PAD) - size.cx, S(y), s, (int)strlen(s));
}

static void bar(HDC dc, int y, int value, int max, COLORREF c) {
  int w = WIDTH - 2 * PAD;

  pc_panel_fill(&panel, dc, PAD, y, w, BAR_H, GetSysColor(COLOR_3DLIGHT));
  if (max > 0 && value > 0) {
    pc_panel_fill(&panel, dc, PAD, y, (value > max ? max : value) * w / max, BAR_H, c);
  }
}

static int heading(HDC dc, int y, const char *s) {
  SelectObject(dc, panel.bold);
  text(dc, PAD, y + 4, s);
  SelectObject(dc, panel.font);
  return y + HEADING;
}

static void draw(HDC dc) {
  char s[96];
  int i, y = PAD;
  unsigned t = live.play_time / 60;

  if (!live.in_game) {
    text(dc, PAD, y, "Not in a game right now.");
    return;
  }
  y = heading(dc, y - 4, live.player);
  snprintf(s, sizeof(s), "%s   %d / %d", condition_names[live.condition], live.life, live.max_life);
  text(dc, PAD, y, s);
  y += LINE;
  bar(dc, y, live.life, live.max_life, conditions[live.condition]);
  y += BAR_H + BAR_GAP;
  snprintf(s, sizeof(s), "At %d, %d, %d   facing %d\xB0", live.x, live.y, live.z, live.facing);
  text(dc, PAD, y, s);
  y += LINE;

  y = heading(dc, y, "Where");
  snprintf(s, sizeof(s), "Room %X, camera %d", live.room, live.cut);
  text(dc, PAD, y, s);
  text_right(dc, y, live.scenario);
  y += LINE;
  snprintf(s, sizeof(s), "Play time %u:%02u:%02u", t / 3600, t / 60 % 60, t % 60);
  text(dc, PAD, y, s);
  snprintf(s, sizeof(s), "Saves %d", live.saves);
  text_right(dc, y, s);
  y += LINE;

  y = heading(dc, y, "In hand");
  if (live.ammo < 0) {
    text(dc, PAD, y, "Nothing");
  } else {
    text(dc, PAD, y, live.weapon);
    if (live.infinite) {
      snprintf(s, sizeof(s), "infinite");
    } else {
      snprintf(s, sizeof(s), live.percent ? "%d%%" : "%d", live.ammo);
    }
    text_right(dc, y, s);
  }
  y += LINE;

  snprintf(s, sizeof(s), "In the room: %d", live.num_enemies);
  y = heading(dc, y, s);
  if (!live.num_enemies) {
    text(dc, PAD, y, "None");
  }
  for (i = 0; i < rows(); i++) {
    const PC_LIVE_ENEMY *e = &live.enemy[i];

    if (e->dead) {
      SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    }
    if (e->count > 1) {
      snprintf(s, sizeof(s), "%s \xD7%d", e->name, e->count);
    } else if (e->top > 0) {
      snprintf(s, sizeof(s), "%s   life %d", e->name, e->life);
    } else {
      snprintf(s, sizeof(s), "%s", e->name);
    }
    text(dc, PAD, y, s);
    text_right(dc, y, e->state);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    y += LINE;
    bar(dc, y, e->life, e->top, e->dead ? GetSysColor(COLOR_GRAYTEXT) : RGB(190, 60, 60));
    y += BAR_H + BAR_GAP;
  }
  if (live.num_rows > MAX_ROWS) {
    snprintf(s, sizeof(s), "and %d more", live.num_rows - MAX_ROWS);
    text(dc, PAD, y, s);
  }
}

static void tick(void) {
  pc_live_read(&live);
  pc_panel_resize(&panel, contents_height()); /* as tall as the contents */
}

void pc_live_init(void *window) {
  pc_panel_init(&panel, window, WIDTH, contents_height(), PC_PANEL_RIGHT);
}

void pc_live_toggle(void) {
  pc_panel_toggle(&panel);
}
