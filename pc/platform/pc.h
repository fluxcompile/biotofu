#ifndef PC_PLATFORM_H
#define PC_PLATFORM_H

/* What the platform layer, the SDK replacements and the GX backend share. */

#define EFB_W 640 /* the game's picture, before --scale */
#define EFB_H 480

#define PC_GAME_ID "GHAE08" /* the US disc, and the only one that runs */

/* main.c: options and messages */
void pc_fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void pc_stub(const char *name) __attribute__((noreturn));
void pc_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void pc_show_log(void);        /* the logs folder in Explorer, this run's log selected */
extern const char *pc_iso_path; /* set by pc_disc_find unless given */
extern int pc_no_movies;
extern int pc_fast; /* don't wait for real time */

/* disc.c: the user's disc image, and file dialogs */
void pc_disc_find(void);
char *pc_disc_choose(void); /* file dialog; saves the choice and returns it, NULL if canceled */
char *pc_ask_folder(void);  /* folder dialog; SDL_free the answer, NULL if canceled */

/* iso.c: a GameCube disc image, its header and file table */
typedef struct PC_ISO {
  struct SDL_IOStream *io;
  unsigned char head[0x440];
  unsigned char *fst; /* the file table, then the names */
  unsigned fst_size, num_entries;
} PC_ISO;
const char *pc_iso_open(PC_ISO *d, const char *path); /* NULL, or why it can't be used */
void pc_iso_close(PC_ISO *d);
int pc_iso_read(PC_ISO *d, unsigned long long ofs, void *buf, unsigned len);
unsigned pc_iso_be32(const unsigned char *p);
unsigned pc_iso_dol(PC_ISO *d);              /* where main.dol is */
long pc_iso_find(PC_ISO *d, const char *path); /* entry of a file or directory, any case; -1 if none */
int pc_iso_is_dir(PC_ISO *d, long n);
unsigned pc_iso_file(PC_ISO *d, long n, unsigned *size); /* offset of a file */

/* settings.c: settings.ini in the user's application data */
const char *pc_setting(const char *key);
int pc_setting_int(const char *key, int def);
void pc_setting_set(const char *key, const char *value);
void pc_setting_set_int(const char *key, int value);
void pc_settings_save(void); /* writes the changes; done every retrace and at exit */
char *pc_pref_path(void);    /* the user's application data folder for BioTofu; SDL_free it */

/* video.c: the window, presentation, input */
void pc_video_init(void);
void pc_video_events(void);
void pc_video_present(unsigned fbo, int scale, int black); /* shows a framebuffer of EFB_W x EFB_H times scale */
void *pc_video_window(void);
int pc_video_fullscreen(void);
void pc_video_set_fullscreen(int on);

/* GameCube pad buttons, as PADRead reports them */
#define PAD_LEFT 0x0001
#define PAD_RIGHT 0x0002
#define PAD_DOWN 0x0004
#define PAD_UP 0x0008
#define PAD_Z 0x0010
#define PAD_R 0x0020
#define PAD_L 0x0040
#define PAD_A 0x0100
#define PAD_B 0x0200
#define PAD_X 0x0400
#define PAD_Y 0x0800
#define PAD_START 0x1000

typedef struct PC_PAD {
  unsigned buttons;
  int x, y, cx, cy, l, r;
  int connected;
} PC_PAD;
void pc_input_read(PC_PAD *pad);
struct SDL_Gamepad *pc_video_gamepad(void); /* NULL if none is connected */

/* controls.c: keys and gamepad buttons, settings.ini key_NAME and pad_NAME */
void pc_controls_read(PC_PAD *pad, struct SDL_Gamepad *gamepad);
void pc_controls_window(void *owner); /* HWND; returns when it is closed */

/* inventory.c: the Inventory window */
void pc_inventory_window(void *owner); /* call only when pc_inv_open() says yes */

/* menu.c: the window's menu bar */
void pc_menu_init(void *window);
void pc_menu_show(int on);
void pc_menu_run(void); /* does what was chosen */
void pc_menu_ask_reset(void); /* asks, at the next pc_menu_run, whether to reset */
int pc_start_again(void);     /* starts the program again with the same command line; 0 if it failed */

/* script.c: what the command line schedules by retrace */
void pc_script_press(unsigned retrace, unsigned len, unsigned buttons);
void pc_script_room(unsigned retrace, unsigned room);
void pc_script_key(unsigned retrace, const char *name);
void pc_script_shot(unsigned retrace, const char *path);
void pc_script_stop(unsigned retrace);
void pc_script_run(void);            /* every retrace */
unsigned pc_script_buttons(void);     /* held down by presses now */
const char *pc_script_shot_due(void); /* a picture to save now, NULL if none */

/* game.c: questions about the running game */
int pc_in_game(void);    /* the player is in a room */
int pc_game_ready(void); /* the game would let the player open the status screen now */
unsigned pc_room_now(void);
int pc_room_exists(unsigned room);
void pc_game_watch(void); /* every retrace: logs room changes, scenes and the player's death */
void pc_room_file(char *name, unsigned room); /* the room's file on the disc, for the player's character */
#define PC_ITEMS 0x63 /* ids from 1 to this are items, the rest files */
void pc_item_name(int id, char *buf, int size);

/* cheat.c: what --room and the Cheats menu change in the game */
int pc_cheat_going(void); /* a room was asked for and the game is not there yet */
void pc_cheat_run(void);
void pc_cheat_goto(unsigned room);
void pc_cheat_heal(void);
void pc_cheat_unlock(void);
int pc_cheat_ammo(void);
void pc_cheat_ammo_set(int on);
int pc_cheat_countdown_stopped(void);
void pc_cheat_countdown_stop(int on);
extern int pc_cheat_no_damage, pc_cheat_clock_stopped, pc_cheat_skip_doors, pc_cheat_no_enemies, pc_cheat_fast_scenes, pc_cheat_ribbons;
void pc_cheat_no_enemies_set(int on); /* from the next room; off gives back the enemy flags as they were */
int pc_cheat_door_rush(void); /* a door is being skipped: run without waiting, show nothing */
int pc_cheat_speed(void);     /* 1 normally */
int pc_cheat_save_count_reset(void); /* 0 = not now */

/* laser.c: the laser sight */
extern int pc_cheat_laser;
int pc_laser_line(float *x0, float *y0, float *x1, float *y1); /* on the game's picture; 0 = none now */
int pc_cheat_itembox(void);   /* 0 = not now */
int pc_cheat_save(void);      /* 0 = not now */

/* inventory_game.c: the inventory, for the Inventory window */
enum { PC_INV_OK, PC_INV_BAD, PC_INV_EQUIPPED, PC_INV_FULL, PC_INV_NO_WEAPON };
int pc_inv_open(void); /* 0 = not now */
int pc_inv_slots(void);
void pc_inv_get(int no, int *id, int *num, int *size); /* size: 1 left half of a large weapon, 2 right half */
int pc_inv_equipped(void);
int pc_inv_set(int no, int id, int num, int *at); /* packs the inventory as the game does; *at: where the item went */
int pc_inv_allowed(int id);                       /* 0 = a weapon this character has no data for */
int pc_inv_side_pack(int on);                     /* 0 = the last row is not empty */

/* live_game.c: what the Live status window shows */
#define PC_LIVE_ENEMIES 33
enum { PC_LIVE_FINE, PC_LIVE_CAUTION, PC_LIVE_CAUTION2, PC_LIVE_DANGER, PC_LIVE_POISON };
typedef struct PC_LIVE_ENEMY { /* one row: enemies of one kind in one state */
  int count, life, top, dead; /* top: the most life they had since they came */
  char name[32], state[40];
} PC_LIVE_ENEMY;
typedef struct PC_LIVE {
  int in_game;
  char player[16], scenario[32];
  int life, max_life, condition;
  int x, y, z, facing; /* facing in degrees */
  unsigned room;
  int cut, saves;
  unsigned play_time; /* 60 a second */
  char weapon[48];
  int ammo, percent, infinite; /* ammo -1: nothing equipped */
  int num_enemies, num_rows;
  PC_LIVE_ENEMY enemy[PC_LIVE_ENEMIES];
} PC_LIVE;
void pc_live_read(PC_LIVE *s);

/* names.c, written by tools/pc_names.py */
typedef struct PC_MOVE_NAME {
  unsigned char id, move;
  const char *name;
} PC_MOVE_NAME;
extern const PC_MOVE_NAME pc_move_names[];

/* live.c: the Live status window, beside the game's window */
void pc_live_init(void *owner); /* HWND; opens it if it was open at the last exit */
void pc_live_toggle(void);
int pc_live_open(void);

/* flags_game.c: what the Flags window shows. g: a group of the window, 0 to pc_flags_groups() - 1 */
void pc_flags_run(void); /* every retrace; logs the changes */
void pc_flags_log(void); /* every group's flags, in hex */
int pc_flags_groups(void);
const char *pc_flags_group(int g, int *number, int *bits); /* number: as room scripts number it */
int pc_flags_get(int g, int bit);
unsigned pc_flags_changed(int g, int bit); /* pc_retrace of the last change, 0 none */
void pc_flags_flip(int g, int bit);
void pc_flags_what(int g, int bit, char *buf, int size); /* what the room says the flag is for, "" if nothing */

/* flags.c: the Flags window */
void pc_flags_init(void *owner); /* HWND; opens it if it was open at the last exit */
void pc_flags_toggle(void);
int pc_flags_open(void);

/* vi.c: the "interrupts". Callbacks run from here, never on another thread. */
void pc_poll(void);
void pc_sleep(unsigned ms);
void pc_idle(void); /* called where the game waits: sleeps a little, then polls */
extern unsigned pc_retrace;
extern int pc_black;

/* snd.c */
void pc_sound_retrace(void);
void pc_sound_run(void);
void pc_sound_wav(const char *path); /* also writes the sound to a file */

/* thread.c */
int pc_thread_is_main(void);
void pc_thread_wait(void);
void pc_thread_poll(void);
void pc_threads_retrace(void);
int pc_threads_idle(void);

/* os.c */
int pc_int_off(void); /* interrupts are disabled */

/* dvd.c, card.c, module.c */
void pc_dvd_callbacks(void);
extern const char *pc_saves_path;
void *pc_module_sym(const char *name); /* a variable or function of the loaded leon.dll or claire.dll */

/* gx */
extern int pc_scale; /* gx_draw.c: multiple of EFB_W x EFB_H that is drawn, 0 = not set yet */
extern unsigned pc_trace_at; /* gx_draw.c: retrace whose draw calls are listed (--trace) */
extern const char *pc_textures_path, *pc_dump_path; /* gx_pack.c */
extern int pc_no_textures;                          /* the textures folder is not used */
int pc_textures_count(const char *dir);             /* replacement textures in a folder */
const char *pc_textures_in_use(int *count);         /* the folder loaded at start, NULL if none */
void gx_present(int clear);
void gx_tex_changed(void); /* texture memory was written */

#endif
