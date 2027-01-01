// `Linking`: URLs are opened by the desktop's own program for them.
#pragma once

#include <ReactCommon/CallInvoker.h>
#include <jsi/jsi.h>

#include <memory>

// Each takes what a method of React Native's LinkingManager takes, and returns its promise.
namespace rnhost::linking {

using Method = facebook::jsi::Value(facebook::jsi::Runtime &, const facebook::jsi::Value *, size_t);

Method initialUrl, openSettings;
facebook::jsi::Value open(facebook::jsi::Runtime &, const facebook::jsi::Value *, size_t,
                          const std::shared_ptr<facebook::react::CallInvoker> &);
facebook::jsi::Value canOpen(facebook::jsi::Runtime &, const facebook::jsi::Value *, size_t,
                             const std::shared_ptr<facebook::react::CallInvoker> &);

}  // namespace rnhost::linking
