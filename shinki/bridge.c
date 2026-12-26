// SPDX-License-Identifier: GPL-2.0-or-later
#include "link.h"
extern void sys_exit(int code);
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#endif
static Link *bus;
#if defined(SHINKI_WORKER) || defined(SHINKI_EMBEDDED)
void xs35_bind(Link *p) { bus = p; }
#endif
void bridge_init(const char *name) {
#ifdef SHINKI_EMBEDDED
  (void)name;
  SDL_SetMainReady();
  SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE);
  SDL_SetHintWithPriority(SDL_HINT_VIDEODRIVER, "dummy", SDL_HINT_OVERRIDE);
  SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
  SDL_SetHintWithPriority(SDL_HINT_NO_SIGNAL_HANDLERS, "1", SDL_HINT_OVERRIDE);
#elif defined(SHINKI_WORKER)
  (void)name;
  SDL_SetMainReady();
  SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
#elif defined(_WIN32)
  HANDLE h = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
  if (!h)
    exit(70);
  bus = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Link));
  CloseHandle(h);
  if (!bus)
    exit(71);
#else
  int fd = shm_open(name, O_RDWR, 0);
  if (fd < 0)
    exit(70);
  bus = mmap(NULL, sizeof(Link), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  close(fd);
  if (bus == MAP_FAILED)
    exit(71);
#endif
#ifndef SHINKI_EMBEDDED
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  SDL_setenv("SDL_RENDER_DRIVER", "software", 1);
  SDL_setenv("SDL_AUDIO_DRIVER", "dummy", 1);
  SDL_setenv("SDL_VIDEO_DRIVER", "dummy", 1);
#endif
}
void bridge_pcm(void *ctx, Uint8 *stream, int bytes) {
  (void)ctx;
  uint32_t p = READ(bus->produced), n = bytes / 2;
  if (n > SAMPLES || p - READ(bus->consumed) > SAMPLES - n)
    return;
  for (unsigned i = 0; i < n; i++)
    bus->samples[(p + i) % SAMPLES] = ((int16_t *)stream)[i];
  WRITE(bus->produced, p + n);
}
void bridge_frame(SDL_Renderer *renderer) {
  int w, h;
  if (SDL_GetRendererOutputSize(renderer, &w, &h) || w <= 0 || h <= 0 ||
      (uint64_t)w * h > MAX_PIXELS || BUSY(bus->lock))
    return;
  if (!SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGBA32, bus->pixels,
                            w * 4)) {
    bus->width = w;
    bus->height = h;
    bus->generation++;
  }
  WRITE(bus->lock, 0);
}
void bridge_caption(const char *s) {
  while (BUSY(bus->caption_lock))
    SDL_Delay(1);
  if (!s)
    bus->caption_size = 0;
  else {
    size_t n = strlen(s);
    if (n <= sizeof(bus->text) - bus->caption_size) {
      memcpy(bus->text + bus->caption_size, s, n);
      bus->caption_size += n;
    }
  }
  bus->caption_serial++;
  WRITE(bus->caption_lock, 0);
}
void bridge_poll(void) {
  if (READ(bus->stop))
    sys_exit(0);
  uint32_t i = READ(bus->tail);
  while (i != READ(bus->head)) {
    Command c = bus->commands[i % EVENTS];
    WRITE(bus->tail, ++i);
    SDL_Event e = {0};
    switch (c.kind) {
    case 1:
      e.type = c.down ? SDL_KEYDOWN : SDL_KEYUP;
      e.key.state = c.down;
      e.key.keysym.scancode = SDL_GetScancodeFromName(c.key);
      e.key.keysym.sym = SDL_GetKeyFromScancode(e.key.keysym.scancode);
      if (!e.key.keysym.scancode)
        continue;
      break;
    case 2:
      e.type = SDL_MOUSEMOTION;
      e.motion.x = c.x;
      e.motion.y = c.y;
      break;
    case 3:
      e.type = c.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
      e.button.state = c.down;
      e.button.x = c.x;
      e.button.y = c.y;
      e.button.button = c.button == 2   ? SDL_BUTTON_RIGHT
                        : c.button == 3 ? SDL_BUTTON_MIDDLE
                                        : SDL_BUTTON_LEFT;
      break;
    case 4:
      e.type = SDL_MOUSEWHEEL;
      e.wheel.x = c.x;
      e.wheel.y = c.y;
      break;
    default:
      continue;
    }
    SDL_PushEvent(&e);
  }
}
