// Loading the drawing library, and leaving the process, on each platform.
#pragma once

#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

namespace rnhost {

// Null, with the reason printed, if the library cannot be loaded.
inline void *openLibrary(const char *path) {
#ifdef _WIN32
  void *library = LoadLibraryA(path);
  if (!library) fprintf(stderr, "cannot load %s: error %lu\n", path, GetLastError());
#else
  void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!library) fprintf(stderr, "%s\n", dlerror());
#endif
  return library;
}

inline void *librarySymbol(void *library, const char *name) {
#ifdef _WIN32
  return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
  return dlsym(library, name);
#endif
}

}  // namespace rnhost
