# Emscripten executable in a single Manager Worker, with the SDK session bridge.
set(browser "${COREKIT}/Source/SDK/shinki-emu-browser")
target_sources(xsystem35 PRIVATE
  "${browser}/session.cpp" ../shinki/core.cpp ../shinki/bridge.c ../shinki/worker-audio.c)
target_include_directories(xsystem35 PRIVATE "${COREKIT}/Source/FamilyApi/shinki-emu-abi/include")
target_compile_features(xsystem35 PRIVATE cxx_std_17)
target_compile_definitions(xsystem35 PRIVATE SHINKI_CORE SHINKI_WORKER SDL_MAIN_HANDLED)
target_compile_options(xsystem35 PRIVATE -fexceptions "--use-port=sdl2_mixer:formats=ogg,mp3,mid")
target_link_options(xsystem35 PRIVATE
  "--use-port=sdl2_mixer:formats=ogg,mp3,mid"
  -fexceptions --no-entry -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=262144
  -sASSERTIONS=1 -sENVIRONMENT=worker -sMODULARIZE=1 -sEXPORT_NAME=createCore
  -sALLOW_MEMORY_GROWTH=1 -sNO_EXIT_RUNTIME=1 -sFORCE_FILESYSTEM=1
  -sEXPORTED_FUNCTIONS=_malloc,_free,_shinki_emu_query
  -sEXPORTED_RUNTIME_METHODS=FS,HEAPU8,UTF8ToString
  -Wl,--wrap=SDL_OpenAudioDevice -Wl,--wrap=SDL_PauseAudioDevice -Wl,--wrap=SDL_CloseAudioDevice
  "SHELL:--embed-file ${PROJECT_SOURCE_DIR}/fonts/MTLc3m.ttf@/bundled/MTLc3m.ttf"
  "SHELL:--embed-file ${PROJECT_SOURCE_DIR}/fonts/mincho.ttf@/bundled/mincho.ttf")
