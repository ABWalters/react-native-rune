// Runs React Native: the Hermes instance on its JavaScript thread, Fabric's scheduler and one
// surface. Created, reloaded and destroyed on the drawing thread.
#pragma once

#include "modules.h"
#include "mounting.h"

#include <react/renderer/core/EventBeat.h>
#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/core/LayoutContext.h>

#include <memory>
#include <string>

namespace rnhost {

class Runtime {
 public:
  Runtime(std::string bundle, Screen screen, Mounting &mounting);
  ~Runtime();
  void start();
  void reload();
  // The window changed size: lays the app out again and tells React Native.
  void resize(Screen screen);
  // Sends queued events to JavaScript. Call after input.
  void flushEvents();

 private:
  void stop();
  facebook::react::LayoutConstraints constraints() const;
  facebook::react::LayoutContext layoutContext() const;
  struct Instance;
  std::unique_ptr<Instance> instance_;
  const std::string bundle_;
  Screen screen_;
  Mounting &mounting_;
};

}  // namespace rnhost
