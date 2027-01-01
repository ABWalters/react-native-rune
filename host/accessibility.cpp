// What a node tells a screen reader, and what a screen reader asks of it.
#include <react/renderer/components/view/ViewEventEmitter.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/accessibilityPropsConversions.h>

#include "backend.h"
#include "mounting.h"

using namespace facebook::react;

namespace rnhost {

void Mounting::encodeAccessibility(Batch &batch, Node &node) {
  const auto &props = static_cast<const ViewProps &>(*node.view.props);
  std::string role = props.accessibilityRole;
  if (role.empty() && props.role) role = toString(*props.role);

  uint32_t flags = 0;
  if (props.accessibilityElementsHidden ||
      props.importantForAccessibility == ImportantForAccessibility::NoHideDescendants) {
    flags |= RN_A11Y_HIDDEN;
  }
  if (props.accessible && node.kind != RN_KIND_INPUT) flags |= RN_A11Y_ACCESSIBLE;
  if (const auto &state = props.accessibilityState) {
    if (state->disabled) flags |= RN_A11Y_DISABLED;
    if (state->busy) flags |= RN_A11Y_BUSY;
    if (state->selected) flags |= *state->selected ? RN_A11Y_SELECTED : RN_A11Y_UNSELECTED;
    if (state->expanded) flags |= *state->expanded ? RN_A11Y_EXPANDED : RN_A11Y_COLLAPSED;
    if (state->checked == AccessibilityState::Checked) flags |= RN_A11Y_CHECKED;
    if (state->checked == AccessibilityState::Unchecked) flags |= RN_A11Y_UNCHECKED;
    if (state->checked == AccessibilityState::Mixed) flags |= RN_A11Y_MIXED;
  }
  if (isSwitch(node.view)) {
    if (role.empty()) role = "switch";
    flags |= RN_A11Y_ACCESSIBLE | (switchIsOn(node.view) ? RN_A11Y_CHECKED : RN_A11Y_UNCHECKED);
  }
  if (props.accessibilityLiveRegion == AccessibilityLiveRegion::Polite) flags |= RN_A11Y_POLITE;
  if (props.accessibilityLiveRegion == AccessibilityLiveRegion::Assertive) {
    flags |= RN_A11Y_ASSERTIVE;
  }
  std::string value = props.accessibilityValue.text.value_or("");
  if (value.empty() && props.accessibilityValue.now) {
    value = std::to_string(*props.accessibilityValue.now);
  }

  bool says = flags || !role.empty() || !props.accessibilityLabel.empty() ||
              !props.accessibilityHint.empty() || !value.empty();
  if (!says && !node.described) return;  // most nodes, which have nothing to add or take back
  node.described = says;
  auto at = batch.begin(RN_A11Y);
  batch.words.push_back(node.view.tag);
  batch.words.push_back(flags);
  batch.string(role);
  batch.string(props.accessibilityLabel);
  batch.string(props.accessibilityHint);
  batch.string(value);
  batch.end(at);
}

bool Mounting::activate(Tag tag) {
  auto *node = find(tag);
  if (!node || !static_cast<const ViewProps &>(*node->view.props).onAccessibilityTap) return false;
  auto emitter = std::dynamic_pointer_cast<const ViewEventEmitter>(node->view.eventEmitter);
  if (!emitter) return false;
  emitter->onAccessibilityTap();
  return true;
}

}  // namespace rnhost
