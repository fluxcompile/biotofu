/* Finding the user's disc image: --iso, the saved choice, a disc image next to the program, or a file dialog.
   A disc is accepted when its code files have the SHA-1 of the US release, Rev 0. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <string.h>

typedef struct {
  Uint32 h[5];
  Uint64 len;
  Uint8 buf[64];
} SHA1;

static const struct {
  const char *name; /* NULL: main.dol, found from the disc header */
  const char *sha1;
} known[] = {
    {NULL, "6f637ac92eb90ee605abf36f2ddd574f3e2029d1"},
    {"leon.rel", "82eb11912c92e748907f763482821fcc8dd23ee6"},
    {"claire.rel", "52b9c3e59c720dd455af8962e520f25f092daf51"},
};

static char *found;      /* a disc image found in a folder */
static char *picked;     /* the file a dialog gave */
static SDL_AtomicInt dialog_done; /* set by the dialog, which may answer on another thread */

/* SHA-1 */

static Uint32 rol(Uint32 x, int n) {
  return x << n | x >> (32 - n);
}

static void sha1_block(SHA1 *s, const Uint8 *p) {
  Uint32 w[80], a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], f, k, t;
  int i;

  for (i = 0; i < 16; i++) {
    w[i] = (Uint32)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
  }
  for (; i < 80; i++) {
    w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  }
  for (i = 0; i < 80; i++) {
    if (i < 20) {
      f = (b & c) | (~b & d), k = 0x5A827999;
    } else if (i < 40) {
      f = b ^ c ^ d, k = 0x6ED9EBA1;
    } else if (i < 60) {
      f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDC;
    } else {
      f = b ^ c ^ d, k = 0xCA62C1D6;
    }
    t = rol(a, 5) + f + e + k + w[i];
    e = d, d = c, c = rol(b, 30), b = a, a = t;
  }
  s->h[0] += a, s->h[1] += b, s->h[2] += c, s->h[3] += d, s->h[4] += e;
}

static void sha1_init(SHA1 *s) {
  static const Uint32 h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};

  memcpy(s->h, h, sizeof(h));
  s->len = 0;
}

static void sha1_add(SHA1 *s, const Uint8 *p, size_t n) {
  while (n--) {
    s->buf[s->len++ & 63] = *p++;
    if ((s->len & 63) == 0) {
      sha1_block(s, s->buf);
    }
  }
}

static void sha1_hex(SHA1 *s, char out[41]) {
  Uint64 bits = s->len * 8;
  Uint8 b = 0x80;
  int i;

  sha1_add(s, &b, 1);
  b = 0;
  while ((s->len & 63) != 56) {
    sha1_add(s, &b, 1);
  }
  for (i = 7; i >= 0; i--) {
    b = (Uint8)(bits >> (i * 8));
    sha1_add(s, &b, 1);
  }
  for (i = 0; i < 20; i++) {
    SDL_snprintf(out + i * 2, 3, "%02x", (Uint8)(s->h[i / 4] >> (24 - i % 4 * 8)));
  }
}

/* Checking a disc image */

static int hash_range(PC_ISO *d, Uint64 ofs, Uint32 len, char out[41]) {
  static Uint8 buf[0x10000];
  SHA1 s;

  sha1_init(&s);
  while (len) {
    Uint32 n = len < sizeof(buf) ? len : sizeof(buf);

    if (!pc_iso_read(d, ofs, buf, n)) {
      return 0;
    }
    sha1_add(&s, buf, n);
    ofs += n, len -= n;
  }
  sha1_hex(&s, out);
  return 1;
}

/* NULL if path is the right disc, else why not. */
static const char *check_disc(const char *path) {
  static char why[160];
  PC_ISO d;
  Uint8 dol[0xE0];
  char sha[41];
  size_t i;
  const char *err = pc_iso_open(&d, path);

  if (err) {
    return err;
  }
  if (memcmp(d.head, PC_GAME_ID, 6) != 0) {
    err = "it is not the US disc of Resident Evil 2 (game ID " PC_GAME_ID ")";
  } else if (d.head[7] != 0) {
    SDL_snprintf(why, sizeof(why), "it is revision %d of the disc; only Rev 0 is supported", d.head[7]);
    err = why;
  }
  for (i = 0; !err && i < SDL_arraysize(known); i++) {
    Uint32 ofs, size = 0;
    long n;
    int j;

    if (!known[i].name) {
      /* main.dol: the end of its last section is its size. */
      ofs = pc_iso_dol(&d);
      if (!pc_iso_read(&d, ofs, dol, sizeof(dol))) {
        err = "it is cut short";
        break;
      }
      for (j = 0; j < 18; j++) {
        Uint32 end = pc_iso_be32(dol + j * 4) + pc_iso_be32(dol + 0x90 + j * 4);

        if (pc_iso_be32(dol + 0x90 + j * 4) && end > size) {
          size = end;
        }
      }
    } else if ((n = pc_iso_find(&d, known[i].name)) < 0 || pc_iso_is_dir(&d, n)) {
      SDL_snprintf(why, sizeof(why), "%s is missing from it", known[i].name);
      err = why;
      break;
    } else {
      ofs = pc_iso_file(&d, n, &size);
    }
    if (!hash_range(&d, ofs, size, sha)) {
      err = "it is cut short";
    } else if (strcmp(sha, known[i].sha1) != 0) {
      SDL_snprintf(why, sizeof(why), "its %s is different from the US release, Rev 0 (modified or a bad copy)",
                   known[i].name ? known[i].name : "main.dol");
      err = why;
    }
  }
  pc_iso_close(&d);
  return err;
}

/* Disc images in a folder that pass the check. */
static SDL_EnumerationResult SDLCALL look(void *userdata, const char *dir, const char *name) {
  const char *ext = SDL_strrchr(name, '.');
  char *path;

  if (ext && (SDL_strcasecmp(ext, ".iso") == 0 || SDL_strcasecmp(ext, ".gcm") == 0)) {
    SDL_asprintf(&path, "%s%s", dir, name);
    if (!check_disc(path)) {
      found = path;
      return SDL_ENUM_SUCCESS;
    }
    SDL_free(path);
  }
  return SDL_ENUM_CONTINUE;
}

/* File dialogs. SDL answers through a callback; these wait for it. */
static void SDLCALL on_pick(void *userdata, const char *const *files, int filter) {
  if (files && files[0]) {
    picked = SDL_strdup(files[0]);
  }
  SDL_SetAtomicInt(&dialog_done, 1);
}

static char *wait_pick(void) {
  while (!SDL_GetAtomicInt(&dialog_done)) {
    SDL_PumpEvents();
    SDL_Delay(10);
  }
  return picked;
}

static char *ask(void) {
  static const SDL_DialogFileFilter filters[] = {{"GameCube disc image", "iso;gcm"}, {"All files", "*"}};

  picked = NULL;
  SDL_SetAtomicInt(&dialog_done, 0);
  SDL_ShowOpenFileDialog(on_pick, NULL, NULL, filters, SDL_arraysize(filters), NULL, false);
  return wait_pick();
}

char *pc_ask_folder(void) {
  picked = NULL;
  SDL_SetAtomicInt(&dialog_done, 0);
  SDL_ShowOpenFolderDialog(on_pick, NULL, pc_video_window(), NULL, false);
  return wait_pick();
}

static void tell(const char *title, const char *text) {
  pc_log("%s: %s", title, text);
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, NULL);
}

/* Asks for a disc image until a good one is chosen, and saves the choice. Returns it (SDL_free it), NULL if the user
   cancels. */
char *pc_disc_choose(void) {
  char *path, msg[512];
  const char *err;

  while ((path = ask())) {
    if (!(err = check_disc(path))) {
      pc_setting_set("iso", path);
      return path;
    }
    SDL_snprintf(msg, sizeof(msg), "%s can't be used: %s.\n\nChoose another file, or cancel.", path, err);
    tell("BioTofu", msg);
    SDL_free(path);
  }
  return NULL;
}

void pc_disc_find(void) {
  const char *saved = pc_setting("iso");
  const char *err;

  if (pc_iso_path) {
    if ((err = check_disc(pc_iso_path))) {
      pc_fatal("%s: %s", pc_iso_path, err);
    }
    return;
  }
  if (saved && *saved && !check_disc(saved)) {
    pc_iso_path = saved;
    return;
  }
  found = NULL;
  SDL_EnumerateDirectory(SDL_GetBasePath(), look, NULL);
  if (found) {
    pc_iso_path = found;
    return;
  }
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    pc_fatal("no disc image found (use --iso FILE): %s", SDL_GetError());
  }
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "BioTofu",
                           "Choose your disc image of Resident Evil 2: the US GameCube disc (GHAE08), as an ISO or GCM "
                           "file.\n\nIt is remembered for next time.",
                           NULL);
  if (!(pc_iso_path = pc_disc_choose())) {
    pc_fatal("no disc image chosen");
  }
}
