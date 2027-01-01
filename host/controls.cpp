// `Switch` and `ActivityIndicator`: the library draws them from their props, as it does add-ons.
// Only a switch has behaviour, which is here.
#include "addon.h"
#include "mounting.h"

#include <folly/json.h>
#include <react/renderer/components/view/ViewEventEmitter.h>

namespace rnhost {

using namespace facebook::react;

namespace {

folly::dynamic propsOf(const ShadowView &view) {
  return folly::parseJson(addonProps(*view.props));
}

bool isTrue(const folly::dynamic &props, const char *name) {
  auto *value = props.get_ptr(name);
  return value && value->isBool() && value->getBool();
}

}  // namespace

bool isSwitch(const ShadowView &view) {
  return std::string_view(view.componentName) == kSwitchName;
}

bool switchIsOn(const ShadowView &view) { return isTrue(propsOf(view), "value"); }

// React holds the value: the switch moves when React sends the new one.
void Mounting::toggle(const Node &node) {
  auto props = propsOf(node.view);
  if (isTrue(props, "disabled")) return;
  auto emitter = std::static_pointer_cast<const ViewEventEmitter>(node.view.eventEmitter);
  emitter->dispatchEvent("change", folly::dynamic::object("value", !isTrue(props, "value"))(
                                       "target", node.view.tag));
}

}  // namespace rnhost
