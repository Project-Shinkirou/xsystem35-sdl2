// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#define MAX_PIXELS (2048 * 1536)
#define EVENTS 256u
#define SAMPLES 65536u
typedef struct {
  int kind, x, y, down, button;
  char key[48];
} Command;
typedef struct {
  uint32_t stop, lock, generation, width, height;
  uint32_t head, tail, produced, consumed;
  uint32_t caption_lock, caption_serial, caption_size;
  char text[8192];
  Command commands[EVENTS];
  int16_t samples[SAMPLES];
  uint8_t pixels[MAX_PIXELS * 4];
} Link;
// The producer and engine use the same target and lock-free 32-bit atomics.
#define READ(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define WRITE(v, n) __atomic_store_n(&(v), (n), __ATOMIC_RELEASE)
#define BUSY(v) __atomic_exchange_n(&(v), 1, __ATOMIC_ACQUIRE)
#ifndef __cplusplus
#include <SDL.h>
void bridge_init(const char *);
void bridge_frame(SDL_Renderer *);
void bridge_caption(const char *);
void bridge_poll(void);
void bridge_pcm(void *, Uint8 *, int);
#endif
