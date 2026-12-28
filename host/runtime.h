// Runs React Native with one surface. Created, reloaded and destroyed on the drawing thread.
#pragma once

#include "modules.h"
#include "mounting.h"

#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/core/LayoutContext.h>

#include <memory>
#include <string>

namespace facebook::react {
class ReactHost;
class RunLoopObserverManager;
}  // namespace facebook::react

namespace rnhost {

class Runtime {
 public:
  Runtime(std::string bundle, Screen screen, Mounting &mounting);
  ~Runtime();
  void start();
  void reload();
  // The window changed size: lays the app out again and tells React Native.
  void resize(Screen screen);
  // Runs the drawing thread's queue and sends events to JavaScript. Call after input and wakes.
  void flushEvents();

 private:
  void stop();
  facebook::react::LayoutConstraints constraints() const;
  facebook::react::LayoutContext layoutContext() const;
  class Mounter;
  std::shared_ptr<Mounter> mounter_;
  std::shared_ptr<facebook::react::RunLoopObserverManager> events_;
  std::unique_ptr<facebook::react::ReactHost> host_;
  const std::string bundle_;
  Screen screen_;
  Mounting &mounting_;
};

}  // namespace rnhost
