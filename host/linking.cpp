#include "linking.h"

#include <react/bridging/Bridging.h>

#include <cctype>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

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

// Whether the desktop has a program for the scheme. Takes a while: not for the JavaScript thread.
bool handled(const std::string &name) {
#if defined(_WIN32) || defined(__APPLE__)
  return name == "http" || name == "https" || name == "mailto";
#else
  int out[2];
  // Closed in other children: one that outlives this would keep the pipe from ending.
  if (pipe2(out, O_CLOEXEC) != 0) return false;
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, out[1], 1);
  std::string type = "x-scheme-handler/" + name;
  char *arguments[] = {const_cast<char *>("xdg-mime"), const_cast<char *>("query"),
                       const_cast<char *>("default"), type.data(), nullptr};
  pid_t child;
  bool started = posix_spawnp(&child, arguments[0], &actions, nullptr, arguments, environ) == 0;
  posix_spawn_file_actions_destroy(&actions);
  close(out[1]);
  // It prints the program's name, or nothing.
  char buffer[256];
  bool said = false;
  if (started) {
    while (read(out[0], buffer, sizeof buffer) > 0) said = true;
    waitpid(child, nullptr, 0);
  }
  close(out[0]);
  return said;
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

jsi::Value canOpen(jsi::Runtime &rt, const jsi::Value *args, size_t,
                   const std::shared_ptr<react::CallInvoker> &invoker) {
  auto name = scheme(args[0].asString(rt).utf8(rt));
  if (name.size() < 2) return settled(rt, jsi::Value(false));
  react::AsyncPromise<bool> promise(rt, invoker);
  auto result = jsi::Value(rt, promise.get(rt));
  std::thread([promise, name]() mutable { promise.resolve(handled(name)); }).detach();
  return result;
}

jsi::Value open(jsi::Runtime &rt, const jsi::Value *args, size_t,
                const std::shared_ptr<react::CallInvoker> &invoker) {
  auto url = args[0].asString(rt).utf8(rt);
  auto name = scheme(url);
  auto refusal = "cannot open " + url;
  // One letter is a drive on Windows, not a scheme: that would run a file.
  if (name.size() < 2 || url.find('\0') != std::string::npos) {
    return settled(rt, jsi::Value::undefined(), refusal);
  }
#if !defined(_WIN32) && !defined(__APPLE__)
  // xdg-open starts for any URL and fails later, so ask first. It opens web, mail and file URLs
  // without a handler of their own.
  if (name != "http" && name != "https" && name != "mailto" && name != "file") {
    react::AsyncPromise<bool> promise(rt, invoker);
    auto result = jsi::Value(rt, promise.get(rt));
    std::thread([promise, name, url, refusal]() mutable {
      if (handled(name) && launch(url)) {
        promise.resolve(true);
      } else {
        promise.reject(react::Error(refusal));
      }
    }).detach();
    return result;
  }
#endif
  if (!launch(url)) return settled(rt, jsi::Value::undefined(), refusal);
  return settled(rt, jsi::Value(true));
}

jsi::Value openSettings(jsi::Runtime &rt, const jsi::Value *, size_t) {
  return settled(rt, jsi::Value::undefined(), "there are no settings to open");
}

}  // namespace rnhost::linking
