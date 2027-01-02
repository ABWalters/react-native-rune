// `Modal`: a view over the window. The host and the library keep it in React's tree, and both
// place it in the window and put it above everything that is not a modal.
#include "backend.h"
#include "mounting.h"

#include <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#include <react/renderer/components/FBReactNativeSpec/Props.h>
#include <react/renderer/components/modal/ModalHostViewShadowNode.h>
#include <react/renderer/core/ConcreteState.h>

#include <functional>

namespace rnhost {

using namespace facebook::react;

void Mounting::store(Node &node, const ShadowView &view) {
  node.view = view;
  if (node.kind == RN_KIND_MODAL) node.view.layoutMetrics.frame.origin = {0, 0};
}

// In the order the library draws them: those met in the tree, then those inside them.
std::vector<Tag> Mounting::modals() {
  std::vector<Tag> found;
  std::function<void(Tag)> walk = [&](Tag tag) {
    auto *node = find(tag);
    if (!node) return;
    for (Tag child : node->children) {
      auto *below = find(child);
      if (!below || below->view.layoutMetrics.displayType == DisplayType::None) continue;
      if (below->kind == RN_KIND_MODAL) {
        found.push_back(child);
      } else {
        walk(child);
      }
    }
  };
  walk(root_);
  for (size_t at = 0; at < found.size(); at++) walk(found[at]);
  return found;
}

// Gives each modal the window's size, which React Native lays its children out in, and tells React
// when one appears or is to go.
void Mounting::syncModals() {
  auto *root = find(root_);
  if (!root) return;
  auto window = root->view.layoutMetrics.frame.size;
  for (auto &[tag, node] : nodes_) {
    if (node.kind != RN_KIND_MODAL || !node.view.state) continue;
    auto state = std::static_pointer_cast<const ModalHostViewShadowNode::ConcreteState>(
        node.view.state);
    if (state->getData().screenSize != window) state->updateState(ModalHostViewState(window));
    bool visible = static_cast<const ModalHostViewProps &>(*node.view.props).visible;
    if (visible == node.shown) continue;
    node.shown = visible;
    auto emitter =
        std::static_pointer_cast<const ModalHostViewEventEmitter>(node.view.eventEmitter);
    if (!emitter) continue;
    // React keeps a hidden modal mounted until the platform says it has gone.
    if (visible) {
      emitter->onShow({});
    } else {
      emitter->onDismiss({});
    }
  }
}

// Escape, which is the only thing the library asks of a modal.
void Mounting::requestClose(const Node &node) {
  std::static_pointer_cast<const ModalHostViewEventEmitter>(node.view.eventEmitter)
      ->onRequestClose({});
}

Tag Mounting::topmost(float x, float y) {
  auto over = modals();
  for (auto tag = over.rbegin(); tag != over.rend(); ++tag) {
    if (auto found = hit(*tag, x, y)) return found;
  }
  return hit(root_, x, y);
}

}  // namespace rnhost
