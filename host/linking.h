// `Linking`: URLs are opened by the desktop's own program for them.
#pragma once

#include <jsi/jsi.h>

// Each takes what a method of React Native's LinkingManager takes, and returns its promise.
namespace rnhost::linking {

using Method = facebook::jsi::Value(facebook::jsi::Runtime &, const facebook::jsi::Value *, size_t);

Method initialUrl, canOpen, open, openSettings;

}  // namespace rnhost::linking
