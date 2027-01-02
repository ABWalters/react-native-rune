// A drawing library that draws nothing, to test the host alone. Text is measured as half its size
// per character.
#include "../host/backend.h"

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>

namespace {
std::mutex mutex;
std::condition_variable cv;
bool woken = false, quitting = false, frames = false;
}  // namespace

extern "C" {

int rn_backend_run(const rn_callbacks *cb, uint32_t width, uint32_t height, const uint8_t *,
                   uint32_t) {
  quitting = false;
  cb->resize(cb->ctx, width * RN_UNIT, height * RN_UNIT, 1.0f);
  // As a window does that learns its screen's scale after opening, for test/smoke.py.
  if (const char *late = std::getenv("RNRUNE_NULL_LATE_SCALE"))
    cb->resize(cb->ctx, width * RN_UNIT, height * RN_UNIT, std::strtof(late, nullptr));
  std::unique_lock lock(mutex);
  // With no screen, a frame is a sixtieth of a second.
  constexpr std::chrono::microseconds kFrame(16667);
  auto due = std::chrono::steady_clock::now();
  while (!quitting) {
    if (frames) {
      cv.wait_until(lock, due, [] { return woken || quitting; });
    } else {
      cv.wait(lock, [] { return woken || quitting || frames; });
      if (!woken && !quitting) continue;
    }
    // A due frame goes before a wake, which is still there on the next turn.
    auto now = std::chrono::steady_clock::now();
    bool frame = frames && !quitting && now >= due;
    if (frame) due = now - due < kFrame ? due + kFrame : now + kFrame;
    if (quitting) break;
    if (!frame) woken = false;
    lock.unlock();
    frame ? cb->frame(cb->ctx) : cb->wake(cb->ctx);
    lock.lock();
  }
  return 0;
}

void rn_backend_wake(void) {
  std::lock_guard lock(mutex);
  woken = true;
  cv.notify_one();
}

void rn_backend_frames(int32_t on) {
  std::lock_guard lock(mutex);
  frames = on;
  cv.notify_one();
}

void rn_backend_apply(const uint32_t *, uint32_t, const uint8_t *, uint32_t) {}

void rn_backend_measure(const uint32_t *block, uint32_t nwords, const uint8_t *, uint32_t,
                        int32_t max_width, int32_t *width, int32_t *height) {
  int64_t w = 0, h = 0;
  for (uint32_t i = RN_TEXT_HEADER_WORDS; i + RN_RUN_WORDS <= nwords; i += RN_RUN_WORDS) {
    int64_t size = static_cast<int32_t>(block[i + 2]);
    w += static_cast<int32_t>(block[i + 9]) * size / 2;
    int64_t line = static_cast<int32_t>(block[i + 3]);
    if (line == 0) line = size * 5 / 4;
    if (line > h) h = line;
  }
  if (max_width >= 0 && w > max_width) w = max_width;
  *width = static_cast<int32_t>(w);
  *height = static_cast<int32_t>(h);
}

void rn_backend_clipboard(const uint8_t *, uint32_t) {}
void rn_backend_alert(int32_t, const uint8_t *, uint32_t) {}

void rn_backend_quit(void) {
  std::lock_guard lock(mutex);
  quitting = true;
  cv.notify_one();
}
}
