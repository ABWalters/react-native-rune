// Add-on components: the drawing library names them, and React's props reach it as JSON, with no
// C++ written for each one.
#pragma once

#include <react/renderer/componentregistry/ComponentDescriptorProvider.h>

#include <set>
#include <string>

namespace rnhost {

// Set once, before JavaScript starts.
inline std::set<std::string> addonNames;

// React Native's own components that the library draws the same way.
inline constexpr char kSwitchName[] = "Switch";
inline constexpr char kSpinnerName[] = "ActivityIndicatorView";

facebook::react::ComponentDescriptorProvider addonProvider(const std::string &name);
// Every prop React has set on a view of an add-on, as JSON.
std::string addonProps(const facebook::react::Props &props);

}  // namespace rnhost
