#include "frames.h"

#include "host.h"

#include <mutex>
#include <optional>

namespace rnhost::frames {

using namespace facebook::react;

namespace {

class Choreographer;

std::mutex mutex;
std::weak_ptr<Choreographer> current;
bool animating = false;
std::optional<AsyncCallback<>> waiting;

// Call with the lock held.
void want() { backend.frames(animating || waiting.has_value()); }

void animate(bool on) {
  std::lock_guard lock(mutex);
  animating = on;
  want();
}

class Choreographer : public AnimationChoreographer {
 public:
  void resume() override { animate(true); }
  void pause() override { animate(false); }
};

}  // namespace

std::shared_ptr<AnimationChoreographer> choreographer() {
  auto made = std::make_shared<Choreographer>();
  std::lock_guard lock(mutex);
  current = made;
  animating = false;
  waiting.reset();
  return made;
}

void next(AsyncCallback<> callback) {
  std::lock_guard lock(mutex);
  waiting = std::move(callback);
  want();
}

void frame() {
  std::shared_ptr<Choreographer> animations;
  std::optional<AsyncCallback<>> callback;
  {
    std::lock_guard lock(mutex);
    if (animating) animations = current.lock();
    callback.swap(waiting);
    want();
  }
  // Without the lock: both can ask for the next frame.
  if (animations) animations->onAnimationFrame(animations->now());
  if (callback) callback->call();
}

void stop() {
  std::lock_guard lock(mutex);
  current.reset();
  animating = false;
  waiting.reset();
  want();
}

}  // namespace rnhost::frames
