// The screen's frames, for the native animation driver and requestAnimationFrame.
#pragma once

#include <react/bridging/Function.h>
#include <react/renderer/animationbackend/AnimationChoreographer.h>

#include <memory>

namespace rnhost::frames {

// For a new instance of React Native. It asks for frames while it has animations.
std::shared_ptr<facebook::react::AnimationChoreographer> choreographer();
// Calls back at the next frame. Replaces what waited.
void next(facebook::react::AsyncCallback<> callback);
// A frame: called on the drawing thread.
void frame();
// Forgets the instance that is going away.
void stop();

}  // namespace rnhost::frames
