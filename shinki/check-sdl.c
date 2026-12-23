// Windows transport test only. No VM, game files, speakers or visible window.
#define SDL_MAIN_HANDLED
#include "link.h"
#include <SDL_mixer.h>
#include <assert.h>
#include <stdio.h>
#include <windows.h>
void sys_exit(int code) { exit(code); }
int main(void) {
  char name[64];
  snprintf(name, sizeof(name), "xs35-check-%lu", GetCurrentProcessId());
  HANDLE file = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                                   0, sizeof(Link), name);
  assert(file && GetLastError() != ERROR_ALREADY_EXISTS);
  Link *l = MapViewOfFile(file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Link));
  assert(l);
  SDL_SetMainReady();
  bridge_init(name);
  assert(SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO) == 0);
  assert(!strcmp(SDL_GetCurrentVideoDriver(), "dummy"));
  assert(!strcmp(SDL_GetCurrentAudioDriver(), "dummy"));
  SDL_Window *window =
      SDL_CreateWindow("check", 0, 0, 640, 480, SDL_WINDOW_HIDDEN);
  SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, 0);
  assert(renderer);
  SDL_SetRenderDrawColor(renderer, 17, 34, 51, 255);
  SDL_RenderClear(renderer);
  bridge_frame(renderer);
  assert(l->generation == 1 && l->width == 640 && l->height == 480);
  assert(l->pixels[0] == 17 && l->pixels[1] == 34 && l->pixels[2] == 51);
  l->commands[0] = (Command){1, 0, 0, 1, 0, "Return"};
  WRITE(l->head, 1);
  bridge_poll();
  bridge_caption("abc");
  assert(l->caption_serial == 1 && l->caption_size == 3);
  bridge_caption(NULL);
  assert(l->caption_serial == 2 && !l->caption_size);
  int found = 0;
  SDL_Event e;
  while (SDL_PollEvent(&e))
    if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_RETURN)
      found++;
  assert(found == 1);
  assert(!Mix_OpenAudioDevice(48000, AUDIO_S16SYS, 2, 512, NULL, 0));
  Mix_SetPostMix(bridge_pcm, NULL);
  for (int i = 0; i < 100 && READ(l->produced) < 2048; i++)
    SDL_Delay(10);
  Mix_CloseAudio();
  printf("dummy SDL RGBA and Return OK, %u stereo frames at 48000 Hz\n",
         READ(l->produced) / 2);
  assert(READ(l->produced) >= 2048);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  UnmapViewOfFile(l);
  CloseHandle(file);
}
