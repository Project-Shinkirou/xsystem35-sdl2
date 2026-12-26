// SPDX-License-Identifier: GPL-2.0-or-later
#include "link.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <shinki_emu.h>
#include <shinki_cpu_bytes.hpp>
#include <string_view>
#include <thread>
#ifdef SHINKI_EMBEDDED
#include <atomic>
extern "C" int xs35_run(Link *, const char *, const char *, const char *, const char *);
// The upstream VM has process-global allocations. A fresh image is required
// for a new game, just as on the desktop where each open spawns a worker.
static std::atomic_flag entered = ATOMIC_FLAG_INIT;
#endif
#ifdef SHINKI_WORKER
#include <emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#elif defined(_WIN32)
#include <windows.h>
#define EXPORT __declspec(dllexport)
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define EXPORT __attribute__((visibility("default")))
#ifdef __APPLE__
#include <crt_externs.h>
#define environ (*_NSGetEnviron())
#else
extern char **environ;
#endif
#endif
namespace fs = std::filesystem;
using namespace std::chrono_literals;
using B = ShinkiEmuBytes;
using E = ShinkiEmuError;
using S = ShinkiEmuStatus;
using V = std::string_view;
using H = ShinkiEmuHeader;
static_assert(ShinkiEmuCORE_LAYOUT == 0x53484b4900040002ULL);
static B bytes(V s) { return {(const uint8_t *)s.data(), s.size()}; }
static V view(B s) { return s.data ? V((const char *)s.data, s.len) : V(); }
static S error(E *e, const char *code, S rc = 6) {
  if (e) {
    *e = {};
    e->code_len = strlen(code);
    memcpy(e->code, code, e->code_len);
  }
  return rc;
}
static bool key(V k, uint32_t v) {
  if (k.empty() || k.size() > 128 || !v)
    return false;
  for (unsigned char c : k)
    if (c < 33 || c > 126)
      return false;
  return true;
}
static S behavior(B b, uint32_t v) {
  if (!key(view(b), v))
    return 2;
  if (view(b) == "shinki.emu.caption_output")
    return v == 1 ? ShinkiEmuOK : ShinkiEmuINCOMPATIBLE;
  return shinki_cpu_behavior(b, v);
}
static S describe(ShinkiEmuDescriptor *d, E *) {
  if (!d)
    return 2;
  static const B fmt = bytes("ald");
  *d = {};
  d->header = {sizeof(*d), 4};
  d->plugin_id = bytes("shinki-emu-xsystem35");
  d->family_id = bytes("system35");
  d->family_name = bytes("AliceSoft System 3.5-3.9");
  d->display_name = bytes("xsystem35-sdl2");
  d->version = bytes("2.20.0-shinki-1");
  d->behavior = behavior;
  d->formats = &fmt;
  d->format_count = 1;
  return 0;
}
// Mirror dri.c's sector directory, link zero and SCO entry header.
static bool scenario(const fs::path &p) {
  auto name = p.filename().u8string();
  if (name.size() < 6)
    return false;
  auto suffix = name.substr(name.size() - 6);
  for (auto &c : suffix)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  for (auto &c : name)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  if ((suffix != "sa.ald" && name != "adisk.ald") || !fs::is_regular_file(p) ||
      fs::is_symlink(p))
    return false;
  std::ifstream f(p, std::ios::binary);
  auto n = fs::file_size(p);
  auto read = [&](uint64_t at, int len) -> uint64_t {
    uint8_t a[4] = {};
    if (at + len > n || !f.seekg(at).read((char *)a, len))
      throw 1;
    return a[0] | a[1] << 8 | a[2] << 16 | uint32_t(a[3]) << 24;
  };
  try {
    auto table = read(0, 3) * 256, start = read(3, 3) * 256;
    if (!table || table >= start || start > n || read(table, 1) != 1)
      return false;
    auto ix = read(table + 1, 2) * 3;
    if (!ix || ix + 3 > table)
      return false;
    auto pos = read(ix, 3) * 256;
    if (pos < start)
      return false;
    auto off = read(pos, 4), len = read(pos + 4, 4);
    if (off < 8 || len < 4 || pos + off + len > n)
      return false;
    char magic[4];
    return f.seekg(pos + off).read(magic, 4) && magic[0] == 'S' &&
           magic[1] == '3' && magic[2] >= '5' && magic[2] <= '9' &&
           magic[3] >= '0' && magic[3] <= '9';
  } catch (...) {
    return false;
  }
}
static thread_local std::string identity;
static S probe(B path, ShinkiEmuProbeResult *out, E *e) try {
  if (!out || view(path).empty() || view(path).find('\0') != V::npos)
    return 2;
  *out = {};
  auto dir = fs::u8path(view(path));
  if (!fs::is_directory(dir))
    return 8;
  for (auto &f : fs::directory_iterator(dir))
    if (scenario(f.path())) {
      uint64_t hash = 14695981039346656037ull;
      for (unsigned char c : fs::canonical(f.path()).u8string())
        hash = (hash ^ c) * 1099511628211ull;
      identity = "system35-" + std::to_string(hash);
      *out = {bytes(identity), bytes("ald"), 9800, 0};
      return 0;
    }
  return 8;
} catch (...) {
  return error(e, "SYSTEM35_DIRECTORY");
}
#ifndef SHINKI_WORKER
static fs::path module_dir() {
#ifdef _WIN32
  HMODULE m;
  wchar_t buf[32768];
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          (LPCWSTR)&module_dir, &m) ||
      !GetModuleFileNameW(m, buf, 32768))
    throw 1;
  return fs::path(buf).parent_path();
#else
  Dl_info i{};
  if (!dladdr((void *)&module_dir, &i))
    throw 1;
  return fs::canonical(i.dli_fname).parent_path();
#endif
}
#endif
struct Session {
  Link *l = nullptr;
  std::string name;
  uint64_t epoch = 0;
  ShinkiEmuAudioOutputV1 audio{};
  ShinkiEmuCaptionV1 captions{};
  uint32_t serial = 0;
  void publish() {
    if (!captions.publish || BUSY(l->caption_lock))
      return;
    if (serial == l->caption_serial || l->caption_size > sizeof(l->text)) {
      WRITE(l->caption_lock, 0);
      return;
    }
    char line[sizeof(l->text)];
    auto size = l->caption_size;
    memcpy(line, l->text, size);
    serial = l->caption_serial;
    WRITE(l->caption_lock, 0);
    captions.publish(captions.context, epoch, 1, serial, bytes(V(line, size)),
                     {});
  }
#ifdef SHINKI_WORKER
  int exitcode = -1;
  bool running() const { return exitcode < 0; }
  void cancel() {
    if (l)
      WRITE(l->stop, 1);
  }
  ~Session();
#else
  std::thread pump;
#ifdef SHINKI_EMBEDDED
  std::thread engine;
  std::unique_ptr<Link> bus;
#elif defined(_WIN32)
  HANDLE map = nullptr, child = nullptr;
#else
  pid_t child = 0;
#endif
#ifdef SHINKI_EMBEDDED
  std::atomic<int> exitcode{-1};
#else
  int exitcode = -1;
#endif
  bool running() {
#ifdef SHINKI_EMBEDDED
    return engine.joinable() && exitcode.load() < 0;
#elif defined(_WIN32)
    if (!child)
      return false;
    DWORD code = 1;
    if (WaitForSingleObject(child, 0) == WAIT_TIMEOUT)
      return true;
    GetExitCodeProcess(child, &code);
    exitcode = code;
    CloseHandle(child);
    child = nullptr;
#else
    if (!child)
      return false;
    int code = 0;
    auto r = waitpid(child, &code, WNOHANG);
    if (!r || (r < 0 && errno == EINTR))
      return true;
    exitcode = r > 0 && WIFEXITED(code) ? WEXITSTATUS(code) : 1;
    child = 0;
#endif
    return false;
  }
  void cancel() {
    if (!l || BUSY(l->stop))
      return;
    if (audio.cancel)
      audio.cancel(audio.context);
  }
  ~Session() {
    cancel();
    if (pump.joinable())
      pump.join();
#ifdef SHINKI_EMBEDDED
    if (engine.joinable())
      engine.join();
#else
    for (int i = 0; i < 100 && running(); i++)
      std::this_thread::sleep_for(10ms);
#ifdef _WIN32
    if (child) {
      TerminateProcess(child, 1);
      WaitForSingleObject(child, INFINITE);
      CloseHandle(child);
    }
    if (l)
      UnmapViewOfFile(l);
    if (map)
      CloseHandle(map);
#else
    if (child) {
      kill(child, SIGKILL);
      while (waitpid(child, nullptr, 0) < 0 && errno == EINTR) {
      }
    }
    if (l)
      munmap(l, sizeof(Link));
    if (!name.empty())
      shm_unlink(name.c_str());
#endif
#endif
  }
  void start(fs::path game, fs::path save) {
#ifdef SHINKI_EMBEDDED
    auto fonts = module_dir() / "Resources/fonts";
    auto gothic = fonts / "MTLc3m.ttf", mincho = fonts / "mincho.ttf";
    if (!fs::is_regular_file(gothic) || !fs::is_regular_file(mincho))
      throw 1;
    bus = std::make_unique<Link>();
    l = bus.get();
    if (entered.test_and_set())
      throw 1;
    engine = std::thread([this, game, save, gothic, mincho] {
      exitcode.store(xs35_run(l, game.c_str(), save.c_str(), gothic.c_str(), mincho.c_str()));
    });
#else
    auto id = "xs35-" + std::to_string(std::random_device{}()) + "-" +
              std::to_string(std::random_device{}());
#ifdef _WIN32
    name = id;
    map = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                             sizeof(Link), name.c_str());
    if (!map || GetLastError() == ERROR_ALREADY_EXISTS)
      throw 1;
    l = (Link *)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Link));
    if (!l)
      throw 1;
    auto exe = module_dir() / L"xsystem35.exe";
    if (fs::is_regular_file(module_dir() / L"Resources/xsystem35.exe"))
      exe = module_dir() / L"Resources/xsystem35.exe";
    auto args = L"\"" + exe.wstring() + L"\" " +
                std::wstring(id.begin(), id.end()) + L" \"" + game.wstring() +
                L"\" -savedir \"" + save.wstring() + L"\" -Me";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, exe.parent_path().c_str(),
                        &si, &pi))
      throw 1;
    CloseHandle(pi.hThread);
    child = pi.hProcess;
#else
    id = "/" + id;
    int fd = shm_open(id.c_str(), O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0)
      throw 1;
    name = id;
    if (ftruncate(fd, sizeof(Link))) {
      close(fd);
      throw 1;
    }
    auto ptr =
        mmap(nullptr, sizeof(Link), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (ptr == MAP_FAILED)
      throw 1;
    l = (Link *)ptr;
    auto dir = module_dir();
    // CoreKit stores the verified worker and fonts in Resources.
    // Historical 0.1.0 bundles placed both beside the shared library.
    if (fs::is_regular_file(dir / "Resources/xsystem35"))
      dir /= "Resources";
    auto exe = (dir / "xsystem35").string();
    // The ZIP and artifact transport can normalize resource modes to 0644.
    // Restore only the owner execute bit on the installed worker itself.
    if (!fs::is_regular_file(fs::symlink_status(exe)))
      throw 1;
    if (access(exe.c_str(), X_OK) != 0)
      fs::permissions(exe, fs::perms::owner_exec, fs::perm_options::add);
    auto gothic = (dir / "fonts/MTLc3m.ttf").string();
    auto mincho = (dir / "fonts/mincho.ttf").string();
    const char *args[] = {exe.c_str(), id.c_str(), game.c_str(), "-savedir",
                          save.c_str(), "-Me", "-ttfont_gothic", gothic.c_str(),
                          "-ttfont_mincho", mincho.c_str(), nullptr};
    pid_t pid;
    if (posix_spawn(&pid, exe.c_str(), nullptr, nullptr, (char **)args,
                    environ))
      throw 1;
    child = pid;
#endif
#endif
    if (audio.write)
      pump = std::thread([this] {
        float pcm[2048];
        while (!READ(l->stop)) {
          auto c = READ(l->consumed),
               n = std::min(2048u, READ(l->produced) - c);
          if (!n) {
            std::this_thread::sleep_for(2ms);
            continue;
          }
          for (unsigned i = 0; i < n; i++)
            pcm[i] = l->samples[(c + i) % SAMPLES] / 32768.f;
          auto rc = audio.write(audio.context, pcm, n / 2);
          if (rc == 4 || rc == 10) {
            std::this_thread::sleep_for(2ms);
            continue;
          }
          if (rc)
            break;
          WRITE(l->consumed, c + n);
        }
      });
  }
#endif
};
static ShinkiEmuSurfaceInfo surface(uint32_t w, uint32_t h) {
  return {ShinkiEmuSURFACE_CPU,
          ShinkiEmuPIXEL_RGBA8,
          ShinkiEmuCOLOR_SRGB,
          ShinkiEmuALPHA_IGNORED,
          ShinkiEmuROWS_TOP_DOWN,
          {w, h},
          {w, h},
          4ull * w};
}
#ifdef SHINKI_WORKER
#include "worker.inc"
#else
static S start(const ShinkiEmuOpenRequest *r, ShinkiEmuOpenResult *out,
               E *e) try {
  if (!out)
    return 2;
  *out = {};
  if (!r || r->header.size < sizeof(*r) || r->host.header.version != 4 ||
      r->host.header.size < sizeof(r->host) || !r->session_epoch ||
      r->service_count > SIZE_MAX / sizeof(*r->services) ||
      uintptr_t(r->services) % alignof(ShinkiEmuServiceEntry) ||
      r->header.version != 4 || !r->host.cancellation.is_cancelled ||
      r->render_extent.width || r->render_extent.height ||
      (r->service_count && !r->services))
    return error(e, "SYSTEM35_REQUEST", 2);
  ShinkiEmuProbeResult match{};
  if (auto rc = probe(r->game_path, &match, e))
    return rc;
  auto s = std::make_unique<Session>();
  s->epoch = r->session_epoch;
  fs::path data;
  for (size_t i = 0; i < r->service_count; i++) {
    auto &x = r->services[i];
    auto k = view(x.name);
    if (!key(k, x.version) || !x.table)
      return error(e, "SYSTEM35_SERVICE", 2);
    for (size_t j = 0; j < i; j++)
      if (view(r->services[j].name) == k && r->services[j].version == x.version)
        return error(e, "SYSTEM35_DUPLICATE", 2);
    if (x.version != 1)
      continue;
    if (k == "shinki.emu.caption") {
      if (x.size < sizeof(s->captions) ||
          uintptr_t(x.table) % alignof(ShinkiEmuCaptionV1))
        return 2;
      s->captions = *(const ShinkiEmuCaptionV1 *)x.table;
      if (!s->captions.publish)
        return 2;
    }
    if (k == "shinki.emu.directories") {
      if (x.size < sizeof(ShinkiEmuHostDirectoriesV1) ||
          uintptr_t(x.table) % alignof(ShinkiEmuHostDirectoriesV1))
        return 2;
      auto d =
          view(((const ShinkiEmuHostDirectoriesV1 *)x.table)->data_directory);
      if (d.find('\0') != V::npos)
        return 2;
      data = fs::u8path(d);
    }
    if (k == "shinki.emu.audio_output") {
      if (x.size < sizeof(s->audio) ||
          uintptr_t(x.table) % alignof(ShinkiEmuAudioOutputV1))
        return 2;
      auto a = *(const ShinkiEmuAudioOutputV1 *)x.table;
      if (a.header.version != 1 || a.header.size < sizeof(a) || !a.context ||
          !a.write || !a.cancel || !a.flush || !a.progress)
        return 2;
      s->audio = a;
    }
  }
  if (!data.is_absolute())
    return error(e, "SYSTEM35_DATA_DIRECTORY", 2);
  auto game = fs::canonical(fs::u8path(view(r->game_path)));
  auto save = fs::weakly_canonical(data / "xsystem35" / identity);
  auto rel = save.lexically_relative(game);
  if (!rel.empty() && *rel.begin() != "..")
    return error(e, "SYSTEM35_SAVE_OVERLAP", 2);
  auto cancelled = [&] {
    auto &c = r->host.cancellation;
    return c.is_cancelled(c.context, s->epoch);
  };
  if (cancelled())
    return 5;
  fs::create_directories(save);
  s->start(game, save);
  for (int i = 0; i < 3000; i++) {
    if (cancelled())
      return error(e, "SYSTEM35_CANCELLED", 5);
    if (!s->running())
      return error(e, "SYSTEM35_CHILD_EXIT");
    auto *l = s->l;
    if (!BUSY(l->lock)) {
      auto w = l->width, h = l->height;
      WRITE(l->lock, 0);
      if (w && h && uint64_t(w) * h <= MAX_PIXELS) {
        *out = {s.release(), 1, 1, surface(w, h)};
        return 0;
      }
    }
    std::this_thread::sleep_for(5ms);
  }
  return error(e, "SYSTEM35_FIRST_FRAME_TIMEOUT");
} catch (...) {
  return error(e, "SYSTEM35_START");
}
#endif
static S input(void *p, const ShinkiEmuInputEvent *ev, size_t count, E *) {
  if (!p || (!ev && count))
    return 2;
  auto *l = ((Session *)p)->l;
  auto n = READ(l->head);
  if (count > EVENTS - (n - READ(l->tail)))
    return 4;
  for (size_t i = 0; i < count; i++) {
    auto &v = ev[i];
    if (v.kind < 1 || v.kind > 4)
      continue;
    if (!std::isfinite(v.x) || !std::isfinite(v.y) || fabs(v.x) > 1e7 ||
        fabs(v.y) > 1e7)
      return 2;
    auto &c = l->commands[n++ % EVENTS];
    c = {(int)v.kind, (int)v.x, (int)v.y, (int)v.pressed, (int)v.button, {}};
    auto k = view(v.physical_key);
    if (k.substr(0, 3) == "Key")
      k.remove_prefix(3);
    else if (k.substr(0, 5) == "Digit" || k.substr(0, 5) == "Arrow")
      k.remove_prefix(5);
    else if (k == "Enter")
      k = "Return";
    else if (k == "ControlLeft")
      k = "Left Ctrl";
    else if (k == "ControlRight")
      k = "Right Ctrl";
    else if (k == "ShiftLeft")
      k = "Left Shift";
    else if (k == "ShiftRight")
      k = "Right Shift";
    if (!k.empty() && k.size() < sizeof(c.key))
      memcpy(c.key, k.data(), k.size());
  }
  WRITE(l->head, n);
  return 0;
}
static S state(void *p, ShinkiEmuSessionState *out, E *) {
  if (!p || !out)
    return 2;
  auto *s = (Session *)p;
  s->publish();
  *out = {s->running() ? 1u : s->exitcode ? 4u : 5u, 0, 1, 1, {}};
  if (out->state == 4)
    error(&out->error, "SYSTEM35_EXIT");
  return 0;
}
static S frame(void *p, ShinkiEmuFrameIdentity last, ShinkiEmuFrameSurface *out,
               E *e) {
  if (!p || !out)
    return 2;
  *out = {};
  auto *s = (Session *)p;
  auto *l = s->l;
  if (BUSY(l->lock))
    return 0;
  auto w = l->width, h = l->height, g = l->generation;
  out->identity = {s->epoch, 1, g};
  out->info = surface(w, h);
  if (!g) {
    WRITE(l->lock, 0);
    return 0;
  }
  if (!w || !h || uint64_t(w) * h > MAX_PIXELS) {
    WRITE(l->lock, 0);
    return error(e, "SYSTEM35_FRAME");
  }
  if (last.session_epoch == s->epoch && last.output_epoch == 1 &&
      last.generation == g) {
    out->state = 2;
    WRITE(l->lock, 0);
    return 0;
  }
  out->cpu = shinki::copy_rows(l->pixels, sizeof l->pixels, 4 * w, h);
  WRITE(l->lock, 0);
  if (!out->cpu.owner)
    return error(e, "SYSTEM35_MEMORY");
  out->state = 1;
  out->timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now().time_since_epoch())
                          .count();
  return 0;
}
static S extension(B b, uint32_t v, const void **out) {
  static const ShinkiEmuProbeV1 test = {{sizeof(test), 1}, probe};
  static const ShinkiEmuCpuFrameV1 video = {{sizeof(video), 1}, frame};
  static const H audio = {sizeof(H), 1};
  if (!out)
    return 2;
  *out = nullptr;
  auto k = view(b);
  if (!key(k, v))
    return 2;
  const void *t = nullptr;
#ifdef SHINKI_WORKER
  static const ShinkiEmuCooperativePumpV1 pump = {{sizeof(pump), 1}, advance};
  if (k == "shinki.emu.cooperative_pump")
    t = &pump;
  else
#endif
      if (k == "shinki.emu.cpu_frame")
    t = &video;
  else if (k == "shinki.emu.probe")
    t = &test;
  else if (k == "shinki.emu.audio_output")
    t = &audio;
  else
    return 1;
  if (v != 1)
    return 11;
  *out = t;
  return 0;
}
extern "C" EXPORT S shinki_emu_query(uint32_t v, const ShinkiEmuCoreApi **out) {
  static const ShinkiEmuCoreApi api = {{sizeof(api), 4},
                                       ShinkiEmuCORE_LAYOUT,
                                       describe,
                                       start,
                                       input,
                                       state,
                                       [](void *p) {
                                         if (p)
                                           ((Session *)p)->cancel();
                                       },
                                       [](void *p, E *) -> S {
                                         delete (Session *)p;
                                         return 0;
                                       },
                                       extension};
  if (!out)
    return 2;
  *out = v == 4 ? &api : nullptr;
  return v == 4 ? 0 : 1;
}
