#include "addon.h"

#include <folly/json.h>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ViewEventEmitter.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/core/DynamicPropsUtilities.h>

namespace facebook::react {
namespace {

class AddonProps : public ViewProps {
 public:
  AddonProps() = default;
  AddonProps(const PropsParserContext &context, const AddonProps &source, const RawProps &raw)
      : ViewProps(context, source, raw),
        all(mergeDynamicProps(source.all, static_cast<folly::dynamic>(raw),
                              NullValueStrategy::Override)) {}

  folly::dynamic all = folly::dynamic::object();
};

extern const char kAddonName[] = "RnrAddon";
using AddonShadowNode = ConcreteViewShadowNode<kAddonName, AddonProps, ViewEventEmitter>;

// One descriptor per name, which it is given as its flavor.
class AddonDescriptor : public ConcreteComponentDescriptor<AddonShadowNode> {
 public:
  using ConcreteComponentDescriptor::ConcreteComponentDescriptor;
  ComponentName getComponentName() const override {
    return static_cast<const std::string *>(flavor_.get())->c_str();
  }
  ComponentHandle getComponentHandle() const override {
    return reinterpret_cast<ComponentHandle>(getComponentName());
  }
  // A switch has one size, as the platforms' own have.
  void adopt(ShadowNode &node) const override {
    if (std::string_view(getComponentName()) == rnhost::kSwitchName) {
      static_cast<AddonShadowNode &>(node).setSize({51, 31});
    }
    ConcreteComponentDescriptor::adopt(node);
  }
};

}  // namespace
}  // namespace facebook::react

namespace rnhost {

using namespace facebook::react;

ComponentDescriptorProvider addonProvider(const std::string &name) {
  auto flavor = std::make_shared<const std::string>(name);
  return {reinterpret_cast<ComponentHandle>(flavor->c_str()), flavor->c_str(), flavor,
          &concreteComponentDescriptorConstructor<AddonDescriptor>};
}

std::string addonProps(const Props &props) {
  return folly::toJson(static_cast<const AddonProps &>(props).all);
}

}  // namespace rnhost
