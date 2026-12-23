// SPDX-License-Identifier: GPL-2.0-or-later
// Included only for a single Emscripten instance per Manager Worker.
#include <emscripten/fiber.h>
extern "C" {
void xs35_bind(Link *);
int xs35_main(int, char **);
void xs35_mix(unsigned);
}
namespace {
struct Fiber {
  emscripten_fiber_t host{}, engine{};
  alignas(16) char stack[1024 * 1024], host_async[65536], engine_async[262144];
  Link bus{};
  uint64_t now = 0, wake = 0, audioTime = 0;
  bool entered = false;
  Session *session = nullptr;
};
static std::unique_ptr<Fiber> runner;
} // namespace
extern "C" void xs35_wait(unsigned ms) {
  runner->wake = runner->now + uint64_t(ms) * 1000000;
  emscripten_fiber_swap(&runner->engine, &runner->host);
}
extern "C" [[noreturn]] void xs35_finish(int code) {
  runner->session->exitcode = code;
  emscripten_fiber_swap(&runner->engine, &runner->host);
  __builtin_unreachable();
}
static void run_engine(void *) {
  char a[] = "xsystem35", b[] = "worker", c[] = "/game", d[] = "-savedir",
       f[] = "/save", g[] = "-Me", h[] = "-fm";
  char *argv[] = {a, b, c, d, f, g, h, nullptr};
  xs35_finish(xs35_main(7, argv));
}
Session::~Session() {
  if (!runner || runner->session != this)
    return;
  cancel();
  if (audio.cancel)
    audio.cancel(audio.context);
  xs35_bind(nullptr);
  runner.reset();
}
static S start(const ShinkiEmuOpenRequest *r, ShinkiEmuOpenResult *out,
               E *e) try {
  if (!out)
    return 2;
  *out = {};
  if (runner || !r || r->header.size < sizeof(*r) || r->header.version != 4 ||
      !r->host.cancellation.is_cancelled || view(r->game_path) != "/game" ||
      !r->services || r->service_count > SIZE_MAX / sizeof(*r->services))
    return error(e, "SYSTEM35_REQUEST", 2);
  auto c = r->host.cancellation;
  if (c.is_cancelled(c.context, r->session_epoch))
    return 5;
  ShinkiEmuProbeResult hit{};
  if (auto rc = probe(r->game_path, &hit, e))
    return rc;
  auto s = std::make_unique<Session>();
  s->epoch = r->session_epoch;
  for (size_t i = 0; i < r->service_count; i++) {
    const auto &x = r->services[i];
    if (x.version != 1)
      continue;
    if (!x.table)
      return 2;
    if (view(x.name) == "shinki.emu.audio_output") {
      if (x.size < sizeof(s->audio) ||
          uintptr_t(x.table) % alignof(ShinkiEmuAudioOutputV1))
        return 2;
      s->audio = *static_cast<const ShinkiEmuAudioOutputV1 *>(x.table);
      if (s->audio.header.version != 1 ||
          s->audio.header.size < sizeof(s->audio) || !s->audio.write ||
          !s->audio.cancel)
        return 2;
    } else if (view(x.name) == "shinki.emu.caption") {
      if (x.size < sizeof(s->captions) ||
          uintptr_t(x.table) % alignof(ShinkiEmuCaptionV1))
        return 2;
      s->captions = *static_cast<const ShinkiEmuCaptionV1 *>(x.table);
    }
  }
  if (!s->audio.write)
    return error(e, "SYSTEM35_AUDIO_SERVICE", 1);
  runner = std::make_unique<Fiber>();
  runner->session = s.get();
  s->l = &runner->bus;
  xs35_bind(s->l);
  auto &rtn = *runner;
  emscripten_fiber_init_from_current_context(&rtn.host, rtn.host_async,
                                             sizeof(rtn.host_async));
  emscripten_fiber_init(&rtn.engine, run_engine, nullptr, rtn.stack,
                        sizeof(rtn.stack), rtn.engine_async,
                        sizeof(rtn.engine_async));
  *out = {s.release(), 1, 1, surface(640, 480)};
  return 0;
} catch (...) {
  return error(e, "SYSTEM35_WORKER_OPEN");
}
static S advance(void *p, uint64_t now, ShinkiEmuFrameIdentity *id, E *e) {
  if (!runner || !p || runner->session != p || !id)
    return 2;
  auto &r = *runner;
  auto &s = *r.session;
  auto &l = r.bus;
  if (READ(l.stop))
    return 5;
  if (!r.entered) {
    r.audioTime = now;
    r.entered = true;
  }
  r.now = now;
  if (s.running() && now >= r.wake)
    emscripten_fiber_swap(&r.host, &r.engine);
  if (s.exitcode > 0)
    return error(e, "SYSTEM35_ENGINE_EXIT");
  if (now > r.audioTime) {
    auto delta = std::min<uint64_t>(now - r.audioTime, 100000000);
    auto frames = delta * 48000 / 1000000000;
    if (frames) {
      xs35_mix(frames);
      r.audioTime = now - (delta - frames * 1000000000 / 48000);
    }
  }
  while (l.consumed != l.produced) {
    float buf[2048];
    auto n = std::min(2048u, l.produced - l.consumed);
    for (unsigned i = 0; i < n; i++)
      buf[i] = l.samples[(l.consumed + i) % SAMPLES] / 32768.f;
    auto rc = s.audio.write(s.audio.context, buf, n / 2);
    if (rc == 4 || rc == 10)
      break;
    if (rc)
      return error(e, "SYSTEM35_AUDIO_WRITE", rc);
    l.consumed += n;
  }
  s.publish();
  *id = {s.epoch, 1, l.generation};
  return 0;
}
