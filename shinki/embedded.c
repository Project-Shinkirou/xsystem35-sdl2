// SPDX-License-Identifier: GPL-2.0-or-later
// Android has no separate executable in a downloaded core. Scope the engine's
// relative reads to the game without chdir() or changing Manager's environment.
#include "link.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>

extern void xs35_bind(Link *);
extern int xs35_main(int, char **);
static const char *root, *saves;
static _Thread_local jmp_buf done;
static _Thread_local int result;

static const char *resolve(char *buf, const char *path, int write) {
  if (!root || !path)
    return path;
  if (*path != '/') {
    int n = snprintf(buf, PATH_MAX, "%s/%s", write ? saves : root, path);
    if (n < 0 || n >= PATH_MAX) {
      errno = ENAMETOOLONG;
      return NULL;
    }
    path = buf;
  }
  if (write && (strncmp(path, saves, strlen(saves)) || path[strlen(saves)] != '/' ||
                strstr(path, "/../"))) {
    errno = EACCES;
    return NULL;
  }
  return path;
}

extern FILE *__real_fopen(const char *, const char *);
FILE *__wrap_fopen(const char *path, const char *mode) {
  char buf[PATH_MAX];
  path = resolve(buf, path, mode[0] != 'r' || strchr(mode, '+'));
  return path ? __real_fopen(path, mode) : NULL;
}
extern int __real_open(const char *, int, ...);
// Bionic's fortified two-argument open is used by mmap.c in release builds.
extern int __real___open_2(const char *, int);
int __wrap___open_2(const char *path, int flags) {
  char buf[PATH_MAX];
  path = resolve(buf, path, flags & (O_WRONLY | O_RDWR | O_TRUNC));
  return path ? __real___open_2(path, flags) : -1;
}
int __wrap_open(const char *path, int flags, ...) {
  char buf[PATH_MAX];
  path = resolve(buf, path, flags & (O_CREAT | O_WRONLY | O_RDWR | O_TRUNC));
  if (!path)
    return -1;
  if (!(flags & O_CREAT))
    return __real_open(path, flags);
  va_list ap;
  va_start(ap, flags);
  int mode = va_arg(ap, int);
  va_end(ap);
  return __real_open(path, flags, mode);
}
extern DIR *__real_opendir(const char *);
DIR *__wrap_opendir(const char *path) {
  char buf[PATH_MAX];
  path = resolve(buf, path, 0);
  return path ? __real_opendir(path) : NULL;
}
extern int __real_access(const char *, int);
int __wrap_access(const char *path, int mode) {
  char buf[PATH_MAX];
  path = resolve(buf, path, 0);
  return path ? __real_access(path, mode) : -1;
}

// Upstream sys_exit and sys_error finish their cleanup before exit().
// Return to the C worker entry without unwinding any Manager or C++ frames.
_Noreturn void __wrap_exit(int code) {
  result = code;
  longjmp(done, 1);
}

int xs35_run(Link *bus, const char *game, const char *save,
             const char *gothic, const char *mincho) {
  root = game;
  saves = save;
  xs35_bind(bus);
  char *argv[] = {"xsystem35", "embedded", (char *)game, "-savedir",
                  (char *)save, "-Me", "-ttfont_gothic", (char *)gothic,
                  "-ttfont_mincho", (char *)mincho, NULL};
  if (!setjmp(done))
    result = xs35_main(10, argv);
  SDL_Quit();
  xs35_bind(NULL);
  root = saves = NULL;
  return result;
}
