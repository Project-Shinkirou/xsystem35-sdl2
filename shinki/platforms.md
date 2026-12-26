# Additional platform checkpoint

## CoreKit release inventory

The reviewed producer base is 9454f8b21a22aaf867f5698e6ab1ade01b2c7652.
The latest included upstream release is v2.20.0. Its ancestor check against
4cabebfdfe97a0aaeffc16acb2c3db112465f5a6 passed. v2.21.0 is not an ancestor.
The nearest tag v2.20.0 resolves to fbeb9a780e63d27a77f607522ee68f29423946d1.
The proposed first fork release 2.20.0-shinki-1 retains the public
shinki-emu-xsystem35 ID and system35 implementation. The master branch
identity in .shinki/release-attribution.json names the exact imported commit.
CoreKit derives a branch-master digest for core.json from this identity,
the shinki commit and revision 1. The native descriptor and source Web
descriptor use the release tag. The Cargo version belongs to the build helper.
The existing 0.1.0 assets remain unchanged.

The workflow reads .shinki/targets.json once for six native and one Web target.
Pull requests run only the Linux job. Manual runs stage and verify without
publishing. Only a newly created reviewed release tag enables the common
publisher, which requires all seven receipts for the same source revision.
Windows uses an x64 MinGW-w64 native worker and C ABI DLL with static SDL2,
FreeType, SDL2_mixer, zlib and WebP. Cargo supplies the Windows MSVC host
package. The worker lives in Resources and is inspected separately from
the DLL. The Web entry uses the Manager package_core builder and then the
CoreKit stage_web verifier. The tracked adapter includes the file bootstrap.
Its fixed notice paths under .local/corekit-web are populated from the ports
and library sources used for the build.

The macOS dylib and native worker target one explicit architecture per job.
The worker uses the same shared-memory and input, save, caption, CPU frame
and 48 kHz PCM paths as Linux. The producer checks both Mach-O slices and
rejects Homebrew dependencies in the worker. Cross builds skip dlopen.

The Android core uses one engine thread per loaded image, with static SDL2
dummy audio and video drivers, SDL2_mixer and the native VM. No Activity,
Java MIDI or system audio output is required. Fonts are read from Resources,
the Manager data directory owns save slots, and relative reads use the
game directory without changing process cwd. The wrapped engine exit returns
to its C worker. Concurrent opens and reopening the same loaded image are
unsupported because the VM retains process-global state. Reopening after
library unload and cancellation during startup require device validation.
MIDI needs an external TiMidity configuration. The ports expose the existing
composited frame only. No scene, asset, internal scaling or text replacement
service was added. iOS and OpenHarmony need separate lifecycle validation.

The following older checkpoints describe the original implementation.

Use the Windows archive from implementation 50197f8 unchanged. The work here extends the sources for other targets. No real game sample was available. No sample or synthetic game was opened.

## Web Worker

Use Emscripten 6.0.6 and the CoreKit browser SDK at c727bf162d479431254d859184dfad5d27778a6a. Its C table has the Manager 0.7.0 layout 53484b4900040002. Keep a fresh, private EM_CACHE inside .local. Stage the SDK SDL2 port first. The target builds its video dispatcher and dummy backend directly because port builds clear EMCC_CFLAGS. The official SDL 2.32.10, zlib 3.2, FreeType 2.13.3, Ogg, Vorbis, mpg123 and SDL2_mixer port archives were checked against the installed SDK's SHA-512 constants. Extract the upstream-pinned libwebp 1.5.0 into .local/libwebp-1.5.0. Provide the SDK root with both Source/FamilyApi and Source/SDK/shinki-emu-browser, plus an unchanged Manager 0.7.0 checkout containing Platforms/Web/web.py.

Run under the batch lock with the isolated SDK environment. The local checkout has .local/env.ps1, .local/lock.ps1 and the extracted SDK under .local/kit.

~~~powershell
. .local/env.ps1
$managerCheckout = (Resolve-Path ../shinki-manager-new-recognition).Path
$job = { python shinki/worker.py .local/kit .local/worker --manager $managerCheckout }
.local/lock.ps1
~~~

The staging script selects existing SDL_mixer audio, CD-file and MIDI implementations in a private copy of the Emscripten build tree. It selects native modal handling and keeps the upstream scheduler and VM. Emscripten fibers return to CoreKit at sys_sleep and sys_wait_vsync. SDL's audio callback is driven by the cooperative pump at 48 kHz, with stereo PCM handed to AudioOutputV1. The Worker asks for Ogg, MP3 and MIDI support. TiMidity still requires a suitable instrument configuration. No sound bank, game, optical media or browser DOM shim is included.

The adapter reuses the game-file handoff and font layout from kichikuou/web. It loads the supplied file set through host.readAt into private MEMFS, keeps save/ and patton/ writable, and hands changes to the host on periodic flush and close. It currently copies game files into memory. The original DOM shell, disc-image loader, Web Audio synth, worklet-specific MIDI effects and browser-only menus are not ported. The shared SDK provides input, CPU frame leases, audio queue, caption and session bindings. The JS adapter requires the Manager's 48 kHz audio worklet feedback.

The final packaging step calls the Manager's own package_core function and checks the embedded file digests. Expected root payload includes shinki_emu_core.wasm, bindings.js, adapter.js, web.json, source-commit.txt, licenses and core.json. The local candidate metadata uses a localhost URL. Do not publish that URL. Review all linked port licenses before binary redistribution. The private build embeds assertion file names from the SDK cache.

The Windows toolchain initially hit WinError 206 while compiling libc. Static-library configuration tests and EMCC_USE_NINJA=1 allowed the complete engine and SDK to link with two jobs. Chrome ran a module Worker on loopback with the Manager 0.7.0 catalog, storage and loader JS compared byte for byte to 263ebc0b. A test binding used the candidate Manager web_package compiled to WASM. The release alone lacks the new family. Installation, IndexedDB readback, checkedQuery, empty file set NO_MATCH and zero leaked sessions passed. The test supplied a null 48 kHz host with audioClock 1. No game or playback ran. The pinned Manager choices, installed_choices and resolve_installed functions were compiled separately for WASM and received the recovered release entry and explicit system35 family. Automatic and saved selection passed, and an empty detection list yielded no choice. This covers package selection without exercising the full UI or game detector.

## Linux

Arch WSL x86-64 provides GCC 16.2, Ninja, SDL2 compatibility, FreeType and WebP. Extracted SDL2_mixer 2.8.2, libxmp and opusfile into .local/arch after matching SHA-256 against the local pacman repository metadata. No installation. CMake built both shinki_emu_xsystem35.so and the complete xsystem35 worker with GCC 16.2. The adapter pins C++17 for UTF-8 paths. The worker receives both bundled font paths and has no build-tree RPATH. The private dependency directory was supplied through LD_LIBRARY_PATH. The ABI loader check.c passed dlopen, layout, extensions and negative probe. check-sdl.c verified POSIX shared memory, RGBA, Return, caption and 1024 stereo frames at 48 kHz with SDL dummy audio.

Run python3 shinki/linux_package.py .local/arch-build .local/linux-dist from Linux. The local nine-file archive passed manifest, SHA-256 and ZIP executable-mode checks. It requires system SDL2, SDL2_mixer, FreeType, WebP and zlib with compatible transitive dependencies. Check xsystem35 execute permission after installation. Neither Manager extraction on Linux nor game playback has been tested.

## Android and macOS

NDK 30.0.16248370 Clang 21 targeted arm64-v8a API 26. The private Android CMake project mirrors android/app/jni with SDL 3.4.16 Prefab imports from the official AAR. It omits the Gradle asset copy. FreeType 2.14.3, SDL3_mixer 3.2.4 and libwebp 1.5.0 matched the upstream SHA-1 pins. The private CMake wrapper links SDL3_mixer-static to the imported SDL3::SDL3 to propagate Prefab includes. The complete upstream library linked. NDK llvm-readelf verified AArch64, SDL_main and libSDL3.so. It has no shinki_emu_query. The engine assumes SDLActivity, MIDI methods midiStart, midiStop and midiCurrentPosition, asset paths and process exit. An in-process Manager port needs lifecycle, cancellation, surface and MIDI ownership before loading it safely. No Android Manager package or device test. No Apple SDK or macOS host was available.
