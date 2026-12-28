/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Built in place of ReactCxxPlatform's RunLoopObserverManager.cpp. Its event beat only notes that
// events are waiting, for a UI loop that renders every frame. Ours sleeps when idle, so a request
// for a beat also wakes it.
#include <react/utils/RunLoopObserverManager.h>

#include "host.h"

#include <mutex>

namespace facebook::react {

namespace {

// A reload from the development server makes the new beat on a thread of its own.
std::mutex observerMutex;

class Beat : public EventBeat, public RunLoopObserver::Delegate {
 public:
  Beat(std::shared_ptr<OwnerBox> ownerBox, std::shared_ptr<const RunLoopObserver> observer,
       RuntimeScheduler &runtimeScheduler)
      : EventBeat(std::move(ownerBox), runtimeScheduler), observer_(std::move(observer)) {
    observer_->setDelegate(this);
    observer_->enable();
  }

  void request() const override {
    EventBeat::request();
    // The wake is what matters: flushEvents() induces the beat after draining the queue.
    rnhost::mainQueue.post([] {});
  }

  void activityDidChange(const RunLoopObserver::Delegate *,
                         RunLoopObserver::Activity) const noexcept override {
    induce();
  }

 private:
  std::shared_ptr<const RunLoopObserver> observer_;
};

}  // namespace

std::unique_ptr<EventBeat> RunLoopObserverManager::createEventBeat(
    std::shared_ptr<EventBeat::OwnerBox> ownerBox, RuntimeScheduler &runtimeScheduler) {
  auto observer = std::make_shared<const PlatformRunLoopObserver>(
      RunLoopObserver::Activity::BeforeWaiting, ownerBox->owner);
  {
    std::lock_guard lock(observerMutex);
    observer_ = observer;
  }
  return std::make_unique<Beat>(std::move(ownerBox), std::move(observer), runtimeScheduler);
}

void RunLoopObserverManager::onRender() const noexcept {
  std::shared_ptr<const PlatformRunLoopObserver> observer;
  {
    std::lock_guard lock(observerMutex);
    observer = observer_.lock();
  }
  if (observer) observer->onRender();
}

}  // namespace facebook::react
