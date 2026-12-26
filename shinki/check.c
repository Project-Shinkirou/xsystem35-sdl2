// ABI loader test only. Does not initialize SDL or use game fixtures.
#include <assert.h>
#include <shinki_emu.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#define B(x)                                                                   \
  (ShinkiEmuBytes) { (const uint8_t *)x, strlen(x) }
int main(int argc, char **argv) {
  assert(argc == 2);
#ifdef _WIN32
  HMODULE h = LoadLibraryA(argv[1]);
  ShinkiEmuQuery q = (ShinkiEmuQuery)GetProcAddress(h, "shinki_emu_query");
#else
  void *h = dlopen(argv[1], RTLD_NOW);
  ShinkiEmuQuery q = (ShinkiEmuQuery)dlsym(h, "shinki_emu_query");
#endif
  assert(h && q);
  const ShinkiEmuCoreApi *a = NULL;
  assert(q(3, &a) == 1 && !a);
  assert(!q(4, &a) && a && a->layout == 0x53484b4900040002ULL &&
         a->header.version == 4 && a->header.size >= sizeof(*a));
  ShinkiEmuDescriptor d = {0};
  assert(!a->describe(&d, NULL) && !d.behavior(B("shinki.emu.cpu_surface"), 1));
  assert(!d.behavior(B("shinki.emu.caption_output"), 1));
  assert(d.behavior(B("shinki.emu.caption_output"), 2) == ShinkiEmuINCOMPATIBLE);
  assert(d.behavior(B("shinki.emu.text_hook"), 1) == ShinkiEmuUNSUPPORTED);
  const void *t = NULL;
  assert(!a->extension(B("shinki.emu.cpu_frame"), 1, &t) && t);
  assert(a->extension(B("shinki.emu.cpu_frame"), 2, &t) == 11 && !t);
  assert(!a->extension(B("shinki.emu.audio_output"), 1, &t) && t);
  assert(!a->extension(B("shinki.emu.probe"), 1, &t) && t);
  ShinkiEmuProbeResult r = {0};
  assert(((const ShinkiEmuProbeV1 *)t)->probe(B("."), &r, NULL) == 8);
  ShinkiEmuOpenResult o = {0};
  assert(a->open(NULL, &o, NULL) == 2 && !o.session);
  printf("%.*s / %.*s / %llx OK\n", (int)d.plugin_id.len, d.plugin_id.data,
         (int)d.family_id.len, d.family_id.data, (unsigned long long)a->layout);
#ifdef _WIN32
  FreeLibrary(h);
#else
  dlclose(h);
#endif
}
