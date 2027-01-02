// `Alert`: React Native's AlertManager. The library draws the dialog.
#pragma once

#include <ReactCommon/CallInvoker.h>
#include <jsi/jsi.h>

#include <memory>

namespace rnhost::alert {

// NativeAlertManager.alertWithArgs(args, callback).
facebook::jsi::Value show(facebook::jsi::Runtime &runtime, const facebook::jsi::Value *args,
                          size_t count,
                          const std::shared_ptr<facebook::react::CallInvoker> &invoker);
// The user chose the button at `index` of the alert `id`.
void answer(int32_t id, int32_t index);
// Takes every alert down, as its JavaScript stops.
void stop();

}  // namespace rnhost::alert
