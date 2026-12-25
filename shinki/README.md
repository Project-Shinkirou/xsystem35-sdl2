# xsystem35 producer candidate

See [platforms.md](platforms.md) for the later Linux, Android and Web component checks and build commands.

Upstream [kichikuou/xsystem35-sdl2](https://github.com/kichikuou/xsystem35-sdl2/tree/4cabebfdfe97a0aaeffc16acb2c3db112465f5a6) 2.20.0, GPL-2.0-or-later per src/xsystem35.c. See COPYING and licenses for bundled fonts, microui and nanojpeg. The adapter uses the same terms. Local candidate only. Check all linked library licenses and source availability before redistribution.

The historical Manager 0.7.0 tag 7adbee3900d7bdc53e78d1cd34730be0cc73b5e2 pins ShinkiEMU-CoreKit e1de471b7ae6c54a6c1e7fe1b9f1f27cec92d922. The previous local build used Source/FamilyApi/shinki-emu-abi/include from CoreKit 35f7db403eb294afccc65f199e60c99a5656f984 for both shinki_emu.h and shinki_cpu_bytes.hpp. CMake builds the upstream executable as usual by default. Set SHINKI_CORE to build the desktop worker and a separate C ABI v4 module. The engine uses singleton state, changes its working directory and calls exit. A session owns a worker process so the Manager never inherits those operations. This boundary does not sandbox untrusted games.

## CoreKit candidate check

Pull requests to shinki and manual checks use the pinned CoreKit
core-ci.yml in candidate-only mode. The Linux x86-64 job checks the
native ABI v4 descriptor and the dependency and license closure. It
does not stage a release, upload binaries, create tags or update a catalog.
Cargo version 0.0.0 identifies the unpublished build helper. The adapter
still reports its own 0.1.0 version.

On Ubuntu 24.04 install CMake, Ninja, GCC, Rust, Python 3, pax-utils,
python3-pyelftools, libsdl2-dev, libsdl2-mixer-dev, libportmidi-dev,
libwebp-dev, libfreetype-dev, zlib1g-dev and gettext.
Point SHINKI_COREKIT at the CoreKit checkout pinned in
.github/workflows/core-ci.yml. From the repository root run

```sh
python3 .shinki/core-ci.py --target x86_64-unknown-linux-gnu --mode standalone --out .local/core-input
```

This generates cargo.jsonl plus the build and native-input reports.
The reusable workflow runs CoreKit closure verification after this step.
The previous packaging commands below document historical local checks.
Do not use them for publishing.

## Historical local build

Windows uses UCRT64 GCC, CMake, Ninja, pkgconf, SDL2 >= 2.18, SDL2_mixer, FreeType, zlib, WebP and PortMidi. Use matching UCRT64 libraries and pkg-config metadata, including the sdl2 alias from sdl2-compat. The Windows DLL targets the C ABI of the x64 Manager process. Its C++ runtime is statically linked. Run from the checkout in an environment where pkg-config can find those dependencies.

~~~sh
cmake -S . -B out -G Ninja -DSHINKI_CORE=ON -DCOREKIT_INCLUDE="$COREKIT_INCLUDE" -DXSYSTEM35_SDL_VERSION=2 -DENABLE_DEBUGGER=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build out --target shinki_emu_xsystem35 xsystem35 -j2
gcc -I"$COREKIT_INCLUDE" shinki/check.c -o out/check.exe
out/check.exe out/shinki/shinki_emu_xsystem35.dll
python shinki/package.py out "$UCRT64_PREFIX" dist
~~~

Packaging uses Python pefile to follow PE imports and delay imports, then hashes each staged file. Keep the worker beside the DLL and the dynamic runtime libraries beside the worker. Do not distribute a DLL alone. The SDL check uses a dummy video driver and a clocked dummy audio driver. Build check-sdl.c with bridge.c, the generated config.h, src, SDL2 and SDL2_mixer. Always request --audio-device nullaudiodevice in headless runs. No physical output verification is implied.

## Coverage and branch baseline

| Area | Upstream path and producer behavior | Evidence or gap |
| --- | --- | --- |
| Recognition | gameresource.c, dri.c, scenario.c. Require *SA.ALD or ADISK.ALD and a bounded volume-one link to a System 3.x scenario header | Same probe in open. Excludes arbitrary ALD data, System4, loose GR-only layouts and unusual first-volume layouts. Save namespace hashes canonical scenario path, so moving the game changes the namespace. |
| VM | xsystem35.c → nact_main, cmds.c, cmd*.c, modules and restart loop | No opcode, dispatch, scenario or compatibility branch replaced. Upstream game_compatibility.md remains upstream evidence only. No game branch coverage asserted. |
| Display | gfx_draw.c after modal overlay and before SDL_RenderPresent | CPU RGBA8 frame lease, bounded to 2048 × 1536 pixels. Software SDL. No GPU or dynamic extent claim. |
| Sound | mixer.sdl2mixer.c, pcm, CD audio files, MIDI, SDL_mixer postmix | Dummy device clocks S16 stereo at 48 kHz. AudioOutputV1 receives float stereo. MIDI selected through -Me. PortMidi compiled but not used for headless. Soundfonts, external CD playback, video and codecs unverified. |
| Controls | event.c → SDL event queue | Pointer, buttons, wheel, common winit physical keys. No complete IME, gamepad, native modal window or clipboard integration. |
| Text | texthook.c → caption v1 on state calls | UTF-8 page text up to 8192 bytes. No translation replacement. Windows retains upstream system and embedded FreeType choices. |
| Storage | HostDirectoriesV1 data directory plus per-game subfolder | Slot and skip paths redirected after resource discovery including GR overrides. Local filesystem only. No virtual file provider or sandbox guarantee. |
| Lifecycle | Worker stop flag, bounded graceful quit, forced fallback, audio thread join | First frame required within 15 seconds. Session open, repeated close cycles and saves require real sample validation. |
| Linux/macOS | Same C++ adapter with posix_spawn and private shared memory | Linux engine link, ABI, POSIX transport and ZIP modes passed. System dependencies required. Manager extraction and macOS unverified. |
| Android | Upstream Android uses SDL3 | Full upstream NDK arm64 library linked. No Manager entry point. Needs an in-process SDL3 lifecycle and host surface binding. |
| Web | [kichikuou/web](https://github.com/kichikuou/web/tree/a8dce53d771e637d793336d6f8babb8fd0e06e98) shell/moduleloader.ts, loader.ts and datafile.ts | web-files.mjs implements gameFiles preRun, readAt, Gothic loading, save and patton sync for Worker storage. Complete WASM link and Chrome module Worker installation, readback, ABI and empty open passed with candidate Manager distribution logic. See [platform checks](platforms.md). |

## Manager coordination

Manager 0.8.1 includes system35 recognition. The existing 0.1.0 release
predates this CI. The Linux build reports the independent worker and
both fonts as Resources. The adapter also accepts the historical layout.
A new release still requires reviewed attribution, permission to redistribute
the worker and its dependencies, verification that extraction preserves
executable mode, and actual title testing. No Android or Web build is
implied by the Linux candidate check.
