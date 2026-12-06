/* settings.ini in the user's application data: lines of key=value, kept in the order they were first set. A change is
   written at the next retrace, so that the many changes of one moment make one write, and at exit. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SETTINGS 64

static struct {
  char *key, *value;
} list[MAX_SETTINGS];
static int num, loaded, changed;

char *pc_pref_path(void) {
  return SDL_GetPrefPath(NULL, "biotofu");
}

static char *file_path(void) {
  char *dir = pc_pref_path(), *path = NULL;

  if (dir) {
    SDL_asprintf(&path, "%ssettings.ini", dir);
    SDL_free(dir);
  }
  return path;
}

static void load(void) {
  char *path, *text, *line, *end, *eq;

  if (loaded) {
    return;
  }
  loaded = 1;
  atexit(pc_settings_save);
  if (!(path = file_path())) {
    return;
  }
  text = SDL_LoadFile(path, NULL);
  SDL_free(path);
  for (line = text; line && *line && num < MAX_SETTINGS; line = end + strspn(end, "\r\n")) {
    end = line + strcspn(line, "\r\n");
    eq = memchr(line, '=', end - line);
    if (eq && eq > line) {
      list[num].key = SDL_strndup(line, eq - line);
      list[num++].value = SDL_strndup(eq + 1, end - eq - 1);
    }
  }
  SDL_free(text);
}

const char *pc_setting(const char *key) {
  int i;

  load();
  for (i = 0; i < num; i++) {
    if (strcmp(list[i].key, key) == 0) {
      return list[i].value;
    }
  }
  return NULL;
}

int pc_setting_int(const char *key, int def) {
  const char *v = pc_setting(key);

  return v && *v ? SDL_atoi(v) : def;
}

void pc_setting_set(const char *key, const char *value) {
  int i;

  load();
  for (i = 0; i < num && strcmp(list[i].key, key) != 0; i++) {
  }
  if (i == num) {
    if (num == MAX_SETTINGS) {
      pc_log("settings: no room for %s=%s", key, value);
      return;
    }
    list[num++].key = SDL_strdup(key);
  } else if (strcmp(list[i].value, value) == 0) {
    return;
  } else {
    SDL_free(list[i].value);
  }
  list[i].value = SDL_strdup(value);
  changed = 1;
}

void pc_settings_save(void) {
  char *path;
  SDL_IOStream *io;
  int i, ok;

  if (!changed) {
    return;
  }
  changed = 0;
  if (!(path = file_path())) {
    return;
  }
  ok = (io = SDL_IOFromFile(path, "wb")) != NULL;
  for (i = 0; ok && i < num; i++) {
    ok = SDL_IOprintf(io, "%s=%s\n", list[i].key, list[i].value) > 0;
  }
  if (io && !SDL_CloseIO(io)) {
    ok = 0;
  }
  if (!ok) {
    pc_log("settings: can't write %s: %s", path, SDL_GetError());
  }
  SDL_free(path);
}

void pc_setting_set_int(const char *key, int value) {
  char buf[16];

  SDL_snprintf(buf, sizeof(buf), "%d", value);
  pc_setting_set(key, buf);
}
