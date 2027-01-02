// Runs React Native with one surface. Created, reloaded and destroyed on the drawing thread.
#pragma once

#include "modules.h"
#include "mounting.h"

#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/core/LayoutContext.h>

#include <memory>
#include <mutex>
#include <string>

namespace facebook::react {
class ReactHost;
class RunLoopObserverManager;
}  // namespace facebook::react

namespace rnhost {

class Runtime {
 public:
  // With a development server ("host:port"), `bundle` names the entry point it serves.
  Runtime(std::string bundle, std::string metro, Screen screen, Mounting &mounting);
  ~Runtime();
  void start();
  void reload();
  // The window changed size: lays the app out again and tells React Native.
  void resize(Screen screen);
  // The desktop turned light or dark.
  void schemeChanged();
  // Runs the drawing thread's queue and sends events to JavaScript. Call after input and wakes.
  void flushEvents();

 private:
  void stop();
  Screen screen() const;
  facebook::react::LayoutConstraints constraints() const;
  facebook::react::LayoutContext layoutContext() const;
  class Mounter;
  std::shared_ptr<Mounter> mounter_;
  std::shared_ptr<facebook::react::RunLoopObserverManager> events_;
  std::unique_ptr<facebook::react::ReactHost> host_;
  const std::string bundle_, metro_;
  // Written on the drawing thread, which alone may read it without the lock.
  mutable std::mutex screenMutex_;
  Screen screen_;
  Mounting &mounting_;
};

}  // namespace rnhost
