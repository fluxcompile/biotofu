/* The window: OpenGL context, presentation, window events and the gamepad. */

#include "platform/pc.h"
#include "platform/gl.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window *window;
static SDL_GLContext context;
static SDL_Gamepad *gamepad;
static Uint64 last_swap;

#define X(type, name) type name;
GL_FUNCS
#undef X

static void quit(int code) {
  SDL_Quit();
  exit(code);
}

void pc_video_init(void) {
  if (window) {
    return;
  }
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    pc_fatal("SDL: %s", SDL_GetError());
  }
  SDL_SetHint(SDL_HINT_WINDOWS_ENABLE_MENU_MNEMONICS, "1"); /* Alt and a letter open the menus */
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  window = SDL_CreateWindow("Resident Evil 2", 960, 720, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
  if (!window || !(context = SDL_GL_CreateContext(window))) {
    pc_fatal("OpenGL 3.3 window: %s", SDL_GetError());
  }
  SDL_GL_SetSwapInterval(0); /* vi.c paces the frames */
  pc_menu_init(window);
  if (pc_setting_int("fullscreen", 0)) {
    pc_menu_show(0);
    SDL_SetWindowFullscreen(window, true);
  }
#define X(type, name)                                                  \
  if (!(name = (type)SDL_GL_GetProcAddress(#name))) {                  \
    pc_fatal("OpenGL function %s is missing", #name);                  \
  }
  GL_FUNCS
#undef X
}

/* Saves the framebuffer bound for reading. */
static void save_shot(const char *path, int scale) {
  int w = EFB_W * scale;
  int h = EFB_H * scale;
  SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XBGR8888);
  Uint8 *row = malloc(w * 4 * h);
  int y;

  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, row);
  for (y = 0; y < h; y++) {
    memcpy((Uint8 *)s->pixels + y * s->pitch, row + (h - 1 - y) * w * 4, w * 4);
  }
  if (!SDL_SaveBMP(s, path)) {
    pc_log("%s: %s", path, SDL_GetError());
  }
  free(row);
  SDL_DestroySurface(s);
}

void *pc_video_window(void) {
  return window;
}

int pc_video_fullscreen(void) {
  return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void pc_video_set_fullscreen(int on) {
  pc_menu_show(!on);
  SDL_SetWindowFullscreen(window, on);
  pc_setting_set_int("fullscreen", on);
}

/* The game's frame, letterboxed to 4:3 in the window. */
static void blit(unsigned fbo, int scale, int black) {
  int w, h, vw, vh;

  glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
  SDL_GetWindowSizeInPixels(window, &w, &h);
  vw = w * 3 > h * 4 ? h * 4 / 3 : w;
  vh = w * 3 > h * 4 ? h : w * 3 / 4;
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glDisable(GL_SCISSOR_TEST);
  glColorMask(1, 1, 1, 1);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  if (!black) {
    glBlitFramebuffer(0, 0, EFB_W * scale, EFB_H * scale, (w - vw) / 2, (h - vh) / 2, (w - vw) / 2 + vw, (h - vh) / 2 + vh,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);
  }
}

/* The laser sight over the picture, as small squares along its line. */
static void laser(void) {
  float x0, y0, x1, y1, n, i;
  int w, h, vw, vh, size;

  if (!pc_laser_line(&x0, &y0, &x1, &y1)) {
    return;
  }
  SDL_GetWindowSizeInPixels(window, &w, &h);
  vw = w * 3 > h * 4 ? h * 4 / 3 : w;
  vh = w * 3 > h * 4 ? h : w * 3 / 4;
  /* to the window, whose rows count from the bottom */
  x0 = (w - vw) / 2 + x0 * vw / EFB_W, x1 = (w - vw) / 2 + x1 * vw / EFB_W;
  y0 = (h - vh) / 2 + (EFB_H - y0) * vh / EFB_H, y1 = (h - vh) / 2 + (EFB_H - y1) * vh / EFB_H;
  size = vh / 240 > 1 ? vh / 240 : 1;
  n = fabsf(x1 - x0) > fabsf(y1 - y0) ? fabsf(x1 - x0) : fabsf(y1 - y0);
  if (n > 4 * (w + h)) {
    n = 4 * (w + h);
  }
  glEnable(GL_SCISSOR_TEST);
  glClearColor(1, 0.1f, 0.1f, 1);
  for (i = 0; i <= n; i += size) {
    float t = n ? i / n : 0;

    glScissor((int)(x0 + (x1 - x0) * t) - size / 2, (int)(y0 + (y1 - y0) * t) - size / 2, size, size);
    glClear(GL_COLOR_BUFFER_BIT);
  }
  glScissor((int)x1 - size * 2, (int)y1 - size * 2, size * 4, size * 4);
  glClear(GL_COLOR_BUFFER_BIT);
  glDisable(GL_SCISSOR_TEST);
}

void pc_video_present(unsigned fbo, int scale, int black) {
  const char *shot;

  glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
  while ((shot = pc_script_shot_due())) {
    save_shot(shot, scale);
  }
  if (pc_cheat_door_rush()) {
    return;
  }
  /* Faster than the screen: only as many pictures as it shows */
  if (pc_cheat_speed() > 1 && SDL_GetTicksNS() - last_swap < 16000000) {
    return;
  }
  blit(fbo, scale, black);
  if (!black) {
    laser();
  }
  SDL_GL_SwapWindow(window);
  last_swap = SDL_GetTicksNS();
}

void pc_video_events(void) {
  SDL_Event e;

  if (!window) {
    return;
  }
  while (SDL_PollEvent(&e)) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
      quit(0);
      break;
    case SDL_EVENT_KEY_DOWN:
      if (e.key.scancode == SDL_SCANCODE_ESCAPE && !e.key.repeat && pc_video_fullscreen()) {
        pc_video_set_fullscreen(0);
      }
      if (e.key.scancode == SDL_SCANCODE_F11 && !e.key.repeat) {
        pc_video_set_fullscreen(!pc_video_fullscreen());
      }
      break;
    case SDL_EVENT_GAMEPAD_ADDED:
      if (!gamepad) {
        gamepad = SDL_OpenGamepad(e.gdevice.which);
      }
      break;
    case SDL_EVENT_GAMEPAD_REMOVED:
      if (gamepad && SDL_GetGamepadID(gamepad) == e.gdevice.which) {
        SDL_CloseGamepad(gamepad);
        gamepad = NULL;
      }
      break;
    }
  }
}

static int axis(SDL_GamepadAxis a, int max) {
  return SDL_GetGamepadAxis(gamepad, a) * max / 32767;
}

SDL_Gamepad *pc_video_gamepad(void) {
  return gamepad;
}

void pc_input_read(PC_PAD *p) {
  unsigned pressed;

  memset(p, 0, sizeof(*p));
  p->connected = 1;
  if (gamepad) {
    p->x = axis(SDL_GAMEPAD_AXIS_LEFTX, 100);
    p->y = -axis(SDL_GAMEPAD_AXIS_LEFTY, 100);
    p->cx = axis(SDL_GAMEPAD_AXIS_RIGHTX, 100);
    p->cy = -axis(SDL_GAMEPAD_AXIS_RIGHTY, 100);
    p->l = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 200);
    p->r = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 200);
  }
  pc_controls_read(p, gamepad);
  pressed = pc_script_buttons();
  p->buttons |= pressed;
  p->l += pressed & PAD_L ? 200 : 0;
  p->r += pressed & PAD_R ? 200 : 0;
  p->x = SDL_clamp(p->x, -100, 100);
  p->y = SDL_clamp(p->y, -100, 100);
  p->l = SDL_min(p->l, 200);
  p->r = SDL_min(p->r, 200);
  /* A trigger pressed nearly all the way also clicks. */
  if (p->l > 180) {
    p->buttons |= PAD_L;
  }
  if (p->r > 180) {
    p->buttons |= PAD_R;
  }
}
