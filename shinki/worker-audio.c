// SPDX-License-Identifier: GPL-2.0-or-later
// Drive the upstream SDL_mixer callback on the Worker, with no audio thread.
#include <SDL.h>
static SDL_AudioSpec mix;
static int paused = 1;
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *device, int capture,
                                             const SDL_AudioSpec *wanted,
                                             SDL_AudioSpec *got, int allow) {
  if (capture || !got || !wanted || wanted->freq != 48000 ||
      wanted->format != AUDIO_S16SYS || wanted->channels != 2 ||
      !wanted->callback)
    return 0;
  mix = *wanted;
  mix.size = mix.samples * 4;
  mix.silence = 0;
  *got = mix;
  return 1;
}
void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID d, int p) { paused = p; }
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
  mix.callback = NULL;
  paused = 1;
}
void xs35_mix(unsigned frames) {
  while (frames && !paused && mix.callback) {
    Uint8 pcm[4096] = {0};
    unsigned n = frames > 1024 ? 1024 : frames;
    mix.callback(mix.userdata, pcm, n * 4);
    frames -= n;
  }
}
