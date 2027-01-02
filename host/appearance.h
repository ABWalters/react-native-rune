// What React Native's `Appearance` says: the desktop's light or dark, unless the app chose one.
#pragma once

#include <string>

namespace rnhost::appearance {

// "light" or "dark".
std::string scheme();
// The desktop's setting. True if that changes what scheme() says.
bool setSystem(bool dark);
// The app's own choice: "light", "dark", or anything else to follow the desktop.
void choose(const std::string &scheme);

}  // namespace rnhost::appearance
