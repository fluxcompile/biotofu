/* Sound output. The MusyX library mixes when it is asked to, always from pc_poll, so its callbacks into the game
   never run on another thread. It needs no locks for the same reason. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RATE 32000
#define FRAME_BYTES 4
#define STEP 160                 /* frames mixed at a time, 5 ms */
#define QUEUE_FRAMES (RATE / 20) /* kept waiting in the sound device's queue */
#define DMA_FRAMES 240           /* the audio interface's buffer, which a movie fills */

bool sndIsInstalled(void);
bool sndPCRender(short *output, size_t frames);

static SDL_AudioStream *stream;
static int no_device;
static FILE *wav;
static unsigned wav_bytes;

/* The audio interface plays what MusyX mixes, until the game takes over its DMA for a movie. */
static void musyx_dma(void);
static void (*dma_cb)(void) = musyx_dma;
static const short *dma_buf;
static short dma_play[DMA_FRAMES * 2];
static unsigned dma_pos = DMA_FRAMES;

void hwInitIrq(void) {}
void hwExitIrq(void) {}
void hwEnableIrq(void) {}
void hwDisableIrq(void) {}
void hwIRQEnterCritical(void) {}
void hwIRQLeaveCritical(void) {}

/* Stands for "MusyX has the DMA"; never called while it does. */
static void musyx_dma(void) {}

void AIInit(unsigned char *stack) {}
void AIReset(void) {}
void AIStartDMA(void) {}
void AISetDSPSampleRate(unsigned long rate) {}

void AIInitDMA(const void *addr, unsigned long length) {
  dma_buf = addr;
}

void *AIRegisterDMACallback(void *cb) {
  void *old = dma_cb;

  dma_cb = cb;
  dma_pos = DMA_FRAMES;
  return old;
}

/* The callback runs when a buffer starts to play, and gives the next one. The right sample comes first. */
static void dma_mix(short *buf, unsigned frames) {
  for (; frames; frames--, buf += 2, dma_pos++) {
    if (dma_pos == DMA_FRAMES) {
      memcpy(dma_play, dma_buf, sizeof(dma_play));
      dma_pos = 0;
      dma_cb();
    }
    buf[0] = dma_play[dma_pos * 2 + 1];
    buf[1] = dma_play[dma_pos * 2];
  }
}

/* The header of a 16-bit stereo .wav file; the four-letter tags are little-endian. */
static void wav_close(void) {
  unsigned head[11] = {0x46464952, 36 + wav_bytes, 0x45564157, 0x20746D66, 16, 2 << 16 | 1, RATE, RATE * FRAME_BYTES,
                       16 << 16 | FRAME_BYTES, 0x61746164, wav_bytes};

  fseek(wav, 0, SEEK_SET);
  fwrite(head, 1, sizeof(head), wav);
  fclose(wav);
}

void pc_sound_wav(const char *path) {
  char head[44] = {0};

  wav = fopen(path, "wb");
  if (!wav) {
    pc_fatal("%s: can't write", path);
  }
  fwrite(head, 1, sizeof(head), wav);
  atexit(wav_close);
}

static void mix(unsigned frames) {
  short buf[STEP * 2];

  while (frames) {
    unsigned n = frames < STEP ? frames : STEP;

    if (dma_cb != musyx_dma) {
      dma_mix(buf, n);
    } else if (!sndPCRender(buf, n)) {
      return;
    }
    if (wav) {
      wav_bytes += fwrite(buf, 1, n * FRAME_BYTES, wav);
    }
    if (stream) {
      SDL_PutAudioStreamData(stream, buf, n * FRAME_BYTES);
    }
    frames -= n;
  }
}

/* Without a device the sound advances by one retrace's worth, so that effects end and music moves on. */
void pc_sound_retrace(void) {
  static unsigned rest;

  if (sndIsInstalled() && !stream) {
    rest += RATE * 1001;
    mix(rest / 60000);
    rest %= 60000;
  }
}

/* With a device its queue decides how much is mixed. */
void pc_sound_run(void) {
  static const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, RATE};
  int queued;

  if (pc_fast || no_device || !sndIsInstalled()) {
    return;
  }
  if (!stream) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    }
    if (!stream) {
      pc_log("no sound: %s", SDL_GetError());
      no_device = 1;
      return;
    }
    SDL_ResumeAudioStreamDevice(stream);
  }
  queued = SDL_GetAudioStreamQueued(stream) / FRAME_BYTES;
  while (queued >= 0 && queued < QUEUE_FRAMES) {
    mix(STEP);
    queued += STEP;
  }
}

/* Called by sndQuit. */
void sndPCStopAudio(void) {
  if (stream) {
    SDL_DestroyAudioStream(stream);
    stream = NULL;
  }
}
