#include "linking.h"

#include <cctype>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <spawn.h>
#include <sys/wait.h>

#include <thread>

extern char **environ;
#endif

namespace rnhost::linking {

using namespace facebook;

namespace {

// The URL's scheme in small letters, or nothing if it has none.
std::string scheme(const std::string &url) {
  auto colon = url.find(':');
  if (colon == std::string::npos || !std::isalpha(static_cast<unsigned char>(url[0]))) return "";
  std::string name = url.substr(0, colon);
  for (char &c : name) {
    auto u = static_cast<unsigned char>(c);
    if (!std::isalnum(u) && c != '+' && c != '-' && c != '.') return "";
    c = static_cast<char>(std::tolower(u));
  }
  return name;
}

// Without a shell, so that nothing in the URL is ever run.
bool launch(const std::string &url) {
#ifdef _WIN32
  int length = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
  std::wstring wide(length, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, wide.data(), length);
  auto result = ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  return reinterpret_cast<intptr_t>(result) > 32;
#else
#ifdef __APPLE__
  const char *opener = "open";
#else
  const char *opener = "xdg-open";
#endif
  char *arguments[] = {const_cast<char *>(opener), const_cast<char *>(url.c_str()), nullptr};
  pid_t child;
  if (posix_spawnp(&child, opener, nullptr, nullptr, arguments, environ) != 0) return false;
  // It can stay for as long as what it opened.
  std::thread([child] { waitpid(child, nullptr, 0); }).detach();
  return true;
#endif
}

// A promise that is already settled: resolved with `value`, or rejected with `error`.
jsi::Value settled(jsi::Runtime &rt, const jsi::Value &value, const std::string &error = "") {
  auto promise = rt.global().getPropertyAsObject(rt, "Promise");
  if (error.empty()) {
    return promise.getPropertyAsFunction(rt, "resolve").callWithThis(rt, promise, value);
  }
  auto reason = rt.global().getPropertyAsFunction(rt, "Error").callAsConstructor(
      rt, jsi::String::createFromUtf8(rt, error));
  return promise.getPropertyAsFunction(rt, "reject").callWithThis(rt, promise, reason);
}

}  // namespace

jsi::Value initialUrl(jsi::Runtime &rt, const jsi::Value *, size_t) {
  return settled(rt, jsi::Value::null());
}

jsi::Value canOpen(jsi::Runtime &rt, const jsi::Value *args, size_t) {
  auto name = scheme(args[0].asString(rt).utf8(rt));
  return settled(rt, jsi::Value(name == "http" || name == "https" || name == "mailto"));
}

jsi::Value open(jsi::Runtime &rt, const jsi::Value *args, size_t) {
  auto url = args[0].asString(rt).utf8(rt);
  // One letter is a drive on Windows, not a scheme: that would run a file.
  if (scheme(url).size() < 2 || url.find('\0') != std::string::npos || !launch(url)) {
    return settled(rt, jsi::Value::undefined(), "cannot open " + url);
  }
  return settled(rt, jsi::Value(true));
}

jsi::Value openSettings(jsi::Runtime &rt, const jsi::Value *, size_t) {
  return settled(rt, jsi::Value::undefined(), "there are no settings to open");
}

}  // namespace rnhost::linking
