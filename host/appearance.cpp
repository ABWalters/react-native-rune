#include "appearance.h"

#include <mutex>

namespace rnhost::appearance {

namespace {

std::mutex mutex;  // the drawing thread sets the desktop's, the JavaScript thread asks
bool systemDark = false;
std::string chosen;

std::string current() {
  if (!chosen.empty()) return chosen;
  return systemDark ? "dark" : "light";
}

}  // namespace

std::string scheme() {
  std::lock_guard lock(mutex);
  return current();
}

bool setSystem(bool dark) {
  std::lock_guard lock(mutex);
  auto before = current();
  systemDark = dark;
  return current() != before;
}

void choose(const std::string &scheme) {
  std::lock_guard lock(mutex);
  chosen = scheme == "light" || scheme == "dark" ? scheme : "";
}

}  // namespace rnhost::appearance
