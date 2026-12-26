// Keep Bionic's libc configuration and SDL's Android (static) calling ABI.
// Use the POSIX dummy backends in place of SDLActivity and device drivers.
#include "SDL_config_android.h"
#include "../src/dynapi/SDL_dynapi.h"
#undef __ANDROID__
#undef ANDROID
#undef SDL_AUDIO_DRIVER_ANDROID
#undef SDL_AUDIO_DRIVER_OPENSLES
#undef SDL_AUDIO_DRIVER_AAUDIO
#undef SDL_JOYSTICK_ANDROID
#undef SDL_JOYSTICK_HIDAPI
#undef SDL_JOYSTICK_VIRTUAL
#undef SDL_HAPTIC_ANDROID
#undef SDL_SENSOR_ANDROID
#undef SDL_VIDEO_DRIVER_ANDROID
#undef SDL_VIDEO_OPENGL_ES
#undef SDL_VIDEO_OPENGL_ES2
#undef SDL_VIDEO_OPENGL_EGL
#undef SDL_VIDEO_RENDER_OGL_ES
#undef SDL_VIDEO_RENDER_OGL_ES2
#undef SDL_VIDEO_VULKAN
#undef SDL_POWER_ANDROID
#undef SDL_FILESYSTEM_ANDROID
#define SDL_VIDEO_DRIVER_DUMMY 1
#define SDL_JOYSTICK_DUMMY 1
#define SDL_HAPTIC_DUMMY 1
#define SDL_SENSOR_DUMMY 1
#define SDL_FILESYSTEM_DUMMY 1
#define SDL_HIDAPI_DISABLED 1
#define SDL_POWER_DISABLED 1
#define HAVE_O_CLOEXEC 1
