# Additional platform checkpoint

Use the Windows archive from implementation 50197f8 unchanged. The work here extends the sources for other targets. No real game sample was available. No sample or synthetic game was opened.

## Web Worker

Use Emscripten 6.0.6 and the CoreKit browser SDK at c727bf162d479431254d859184dfad5d27778a6a. Its C table has the Manager 0.7.0 layout 53484b4900040002. Keep a fresh, private EM_CACHE inside .local. The SDL2 port needs the dummy video driver enabled at compile time. The official upstream SDL 2.32.10, zlib 3.2 and FreeType 2.13.3 port archives were checked against the installed SDK's SHA-512 constants. Extract the upstream-pinned libwebp 1.5.0 into .local/libwebp-1.5.0. Provide the SDK root with both Source/FamilyApi and Source/SDK/shinki-emu-browser, plus an unchanged Manager 0.7.0 checkout containing Platforms/Web/web.py.

Run under the batch lock with the isolated SDK environment. The local checkout has .local/env.ps1, .local/lock.ps1 and the extracted SDK under .local/kit.

~~~powershell
. .local/env.ps1
$managerCheckout = (Resolve-Path .local/manager-web).Path
$job = { python shinki/worker.py .local/kit .local/worker --manager $managerCheckout }
.local/lock.ps1
~~~

The staging script selects existing SDL_mixer audio, CD-file and MIDI implementations in a private copy of the Emscripten build tree. It selects native modal handling and keeps the upstream scheduler and VM. Emscripten fibers return to CoreKit at sys_sleep and sys_wait_vsync. SDL's audio callback is driven by the cooperative pump at 48 kHz, with stereo PCM handed to AudioOutputV1. The Worker asks for Ogg, MP3 and MIDI support. TiMidity still requires a suitable instrument configuration. No sound bank, game, optical media or browser DOM shim is included.

The adapter reuses the game-file handoff and font layout from kichikuou/web. It loads the supplied file set through host.readAt into private MEMFS, keeps save/ and patton/ writable, and hands changes to the host on periodic flush and close. It currently copies game files into memory. The original DOM shell, disc-image loader, Web Audio synth, worklet-specific MIDI effects and browser-only menus are not ported. The shared SDK provides input, CPU frame leases, audio queue, caption and session bindings. The JS adapter requires the Manager's 48 kHz audio worklet feedback.

The final packaging step calls the Manager's own package_core function and checks the embedded file digests. Expected root payload includes shinki_emu_core.wasm, bindings.js, adapter.js, web.json, source-commit.txt, licenses and core.json. The local candidate metadata uses a localhost URL. Do not publish that URL. Before claiming installation, verify actual Worker instantiation, query and audio queue ownership against the unchanged browser loader. Review all linked port licenses before redistribution.

The initial Windows CMake link checks failed with WinError 206 while Emscripten batched its libc sources. The new configuration uses static-library feature tests and EMCC_USE_NINJA=1 for system libraries. Emscripten configuration and generation passed. Compiled the adapter, browser session, SDL bridge, audio wrapper, engine entry, system waits, nact and mixer separately. wasm-ld -r with three SDL audio wrappers produced .local/worker-wrapped.o. llvm-nm identified shinki_emu_query, step, xs35_main, xs35_wait, xs35_mix and nact_main in the combined objects. Node syntax checks passed for the combined adapter and combined SDK bindings. These checks do not exercise a fully linked WASM instance.

## Linux

Arch WSL x86-64 provides GCC 16.2, Ninja, SDL2 compatibility, FreeType and WebP. Extracted SDL2_mixer 2.8.2, libxmp and opusfile into .local/arch after matching SHA-256 against the local pacman repository metadata. No installation. CMake generated .local/arch-build and compiled xsystem35.c.o and mixer.sdl2mixer.c.o. The standalone .local/shinki_emu_xsystem35.so passed check.c through dlopen, including layout, extension negotiation and negative probe. The POSIX check-sdl.c verified shared memory, RGBA, Return, caption append/reset and 1024 stereo frames at 48 kHz using the clocked SDL dummy backend. For the complete worker, use the same private pkg-config directory and LD_LIBRARY_PATH as .local/arch.sh, then run cmake --build .local/arch-build --target shinki_emu_xsystem35 xsystem35 -j2 under the lock. Place the executable beside the library and verify file mode after extraction.

## Android and macOS

NDK 30.0.16248370 Clang 21 targeted arm64-v8a API 26. The private Android CMake project mirrors android/app/jni with SDL 3.4.16 Prefab imports from the official AAR. It omits the Gradle asset copy. FreeType 2.14.3, SDL3_mixer 3.2.4 and libwebp 1.5.0 matched the upstream SHA-1 pins. CMake generation passed. Built xsystem35.c.o, gfx_draw.c.o, savedata.c.o and midi.android.c.o. The next build command is cmake --build .local/android-build --target xsystem35 -j2. This yields the upstream Android library only. Android needs an in-process SDL3 lifecycle, host surface and Java MIDI/asset bridge before a Manager core can be claimed. No Apple SDK or macOS host was found.

## Stopping point

Two bounded attempts to acquire the batch lock D:\Workspace\shinki-new-build.lock each timed out after 180 waits of three seconds. No heavy build ran. The full Emscripten port and engine link, Android library and Linux engine link remain pending. Resume with the PowerShell block above when the coordinator frees the build slot. Do not treat the relocatable object as a Web package. Manager family and producer registration are owned centrally.
