// usage: rnhost <librn_*.so> <bundle> [--size WxH] [--title T] [--metro host:port]
// Environment: RNRUNE_RELOADS=n reloads the app n times once it shows the text in
// RNRUNE_READY, then quits, with status 1 if it did not get that far.
#include "frames.h"
#include "alert.h"
#include "appearance.h"
#include "runtime.h"

#include "addon.h"
#include "library.h"

#include <glog/logging.h>

#include <cstring>
#include <sstream>

namespace rnhost {
namespace {

struct App {
  std::string bundle, metro;
  Screen screen;
  Mounting mounting;
  std::unique_ptr<Runtime> runtime;
  int reloads = 0, done = 0;
  std::string ready = "#00000";
};

void checkReload(App &app) {
  if (app.reloads == 0 || !app.mounting.hasText(app.ready)) return;
  fprintf(stderr, "mounted %d: %zu views\n", app.done, app.mounting.size());
  if (app.done == app.reloads) return backend.quit();
  app.done++;
  app.runtime->reload();
}

// Every callback ends here: the queued work runs, then events go to JavaScript.
void settle(App &app) {
  if (app.runtime) app.runtime->flushEvents();
}

void onResize(void *ctx, int32_t width, int32_t height, float scale) {
  auto &app = *static_cast<App *>(ctx);
  Screen screen{static_cast<float>(width) / RN_UNIT, static_cast<float>(height) / RN_UNIT, scale};
  if (!app.runtime) {
    app.screen = screen;
    app.runtime = std::make_unique<Runtime>(app.bundle, app.metro, app.screen, app.mounting);
    app.runtime->start();
  } else if (screen.width != app.screen.width || screen.height != app.screen.height ||
             screen.scale != app.screen.scale) {
    app.screen = screen;
    app.runtime->resize(screen);
  }
  settle(app);
}

void onScheme(void *ctx, int32_t dark) {
  auto &app = *static_cast<App *>(ctx);
  if (appearance::setSystem(dark != 0) && app.runtime) app.runtime->schemeChanged();
}

void onAlert(void *ctx, int32_t id, int32_t index) {
  alert::answer(id, index);
  settle(*static_cast<App *>(ctx));
}

void onWake(void *ctx) {
  auto &app = *static_cast<App *>(ctx);
  settle(app);
  checkReload(app);
}

float points(int32_t v) { return static_cast<float>(v) / RN_UNIT; }

void onPointer(void *ctx, int32_t phase, int32_t tag, int32_t x, int32_t y) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.pointer(phase, tag, points(x), points(y));
  settle(app);
}
void onWheel(void *ctx, int32_t x, int32_t y, int32_t dx, int32_t dy) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.wheel(points(x), points(y), points(dx), points(dy));
  settle(app);
}
void onText(void *ctx, int32_t tag, const uint8_t *utf8, uint32_t len) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.text(tag, std::string(reinterpret_cast<const char *>(utf8), len));
  settle(app);
}
void onFocus(void *ctx, int32_t tag, int32_t focused) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.focus(tag, focused != 0);
  settle(app);
}

void onSubmit(void *ctx, int32_t tag) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.submit(tag);
  settle(app);
}
void onKey(void *ctx, int32_t tag, const uint8_t *utf8, uint32_t len) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.key(tag, std::string(reinterpret_cast<const char *>(utf8), len));
  settle(app);
}
void onSelection(void *ctx, int32_t tag, uint32_t start, uint32_t end) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.selection(tag, start, end);
  settle(app);
}
int32_t onActivate(void *ctx, int32_t tag) {
  auto &app = *static_cast<App *>(ctx);
  bool handled = app.mounting.activate(tag);
  settle(app);
  return handled;
}
void onClosed(void *) { backend.quit(); }
void onFrame(void *ctx) {
  auto &app = *static_cast<App *>(ctx);
  frames::frame();
  settle(app);
}
void onEvent(void *ctx, int32_t tag, const uint8_t *name, uint32_t nameLength, const uint8_t *json,
             uint32_t jsonLength) {
  auto &app = *static_cast<App *>(ctx);
  app.mounting.event(tag, std::string(reinterpret_cast<const char *>(name), nameLength),
                     std::string(reinterpret_cast<const char *>(json), jsonLength));
  settle(app);
}

void loadAddons(void *library) {
  addonNames.insert({kSwitchName, kSpinnerName});
  if (auto add = librarySymbol(library, "rn_backend_register_addons")) {
    reinterpret_cast<void (*)()>(add)();
  }
  auto components = librarySymbol(library, "rn_backend_components");
  if (!components) return;
  const uint8_t *utf8 = nullptr;
  uint32_t length = 0;
  reinterpret_cast<void (*)(const uint8_t **, uint32_t *)>(components)(&utf8, &length);
  std::istringstream names(std::string(reinterpret_cast<const char *>(utf8), length));
  for (std::string name; std::getline(names, name);) addonNames.insert(name);
}

template <typename T>
void load(void *library, T &target, const char *name) {
  target = reinterpret_cast<T>(librarySymbol(library, name));
  if (!target) {
    fprintf(stderr, "missing %s\n", name);
    exit(2);
  }
}

}  // namespace
}  // namespace rnhost

int main(int argc, char **argv) {
  using namespace rnhost;
  if (argc < 3) {
    fprintf(stderr, "usage: %s <librn_*.so> <bundle> [--size WxH] [--title T] [--metro host:port]\n",
            argv[0]);
    return 2;
  }
  FLAGS_minloglevel = google::GLOG_ERROR;  // React Native logs its every step
  uint32_t width = 390, height = 844;
  std::string title = "rnhost", metro;
  for (int i = 3; i + 1 < argc; i += 2) {
    if (!strcmp(argv[i], "--size")) sscanf(argv[i + 1], "%ux%u", &width, &height);
    if (!strcmp(argv[i], "--title")) title = argv[i + 1];
    if (!strcmp(argv[i], "--metro")) metro = argv[i + 1];
  }
  void *library = openLibrary(argv[1]);
  if (!library) return 2;
  load(library, backend.run, "rn_backend_run");
  load(library, backend.wake, "rn_backend_wake");
  load(library, backend.frames, "rn_backend_frames");
  load(library, backend.apply, "rn_backend_apply");
  load(library, backend.measure, "rn_backend_measure");
  load(library, backend.clipboard, "rn_backend_clipboard");
  load(library, backend.alert, "rn_backend_alert");
  load(library, backend.quit, "rn_backend_quit");
  mainQueue.setWake(backend.wake);
  loadAddons(library);

  // Never destroyed: at exit the process takes JavaScript with it, as on iOS and Android.
  auto *app = new App();
  app->bundle = argv[2];
  app->metro = metro;
  if (const char *n = getenv("RNRUNE_RELOADS")) app->reloads = atoi(n);
  if (const char *r = getenv("RNRUNE_READY")) app->ready = r;
  rn_callbacks callbacks{app,     onResize, onWake,  onPointer, onWheel,
                         onText,  onFocus,  onClosed, onSubmit, onActivate,
                         onKey,   onSelection, onEvent, onFrame,
                         onScheme, onAlert};
  // A toolkit may call exit() inside run(), as Rune does when its compositor goes away. Leave
  // before C++ globals are destroyed under the JavaScript thread. A failure status is lost here.
  std::atexit([] {
    fflush(nullptr);
    _exit(1);
  });
  int status = backend.run(&callbacks, width, height,
                           reinterpret_cast<const uint8_t *>(title.data()), title.size());
  if (app->reloads && app->done < app->reloads) status = 1;
  fflush(nullptr);
  _exit(status);
}
