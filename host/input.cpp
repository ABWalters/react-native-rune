// The library's input, turned into React Native's events, and scrolling.
#include "mounting.h"
#include "text_units.h"

#include <react/renderer/components/scrollview/ScrollViewEventEmitter.h>
#include <react/renderer/components/scrollview/ScrollViewState.h>
#include <react/renderer/components/iostextinput/TextInputProps.h>
#include <react/renderer/components/textinput/TextInputEventEmitter.h>
#include <react/renderer/components/view/TouchEventEmitter.h>
#include <react/renderer/core/ConcreteState.h>

#include <algorithm>

namespace rnhost {

namespace {

// `after` with as much of what was inserted into `before` as `max` allows.
std::string limited(const std::string &before, const std::string &after, int max) {
  long length = units16(after);
  if (length <= max || length <= units16(before)) return after;
  size_t head = 0, tail = 0, shortest = std::min(before.size(), after.size());
  while (head < shortest && before[head] == after[head]) head++;
  while (head > 0 && head < after.size() && (after[head] & 0xc0) == 0x80) head--;
  while (tail < shortest - head && before[before.size() - 1 - tail] == after[after.size() - 1 - tail])
    tail++;
  while (tail > 0 && (after[after.size() - tail] & 0xc0) == 0x80) tail--;
  std::string start = after.substr(0, head), end = after.substr(after.size() - tail);
  long room = max - units16(start) - units16(end);
  size_t at = head;
  while (at < after.size() - tail) {
    size_t n = charBytes(after, at);
    room -= n == 4 ? 2 : 1;
    if (room < 0) break;
    at += n;
  }
  return start + after.substr(head, at - head) + end;
}

}  // namespace

using namespace facebook::react;

// How far a view's transform moves its centre.
static std::pair<float, float> translation(const ShadowView &view) {
  if (!view.props) return {0, 0};  // the root
  auto matrix =
      static_cast<const ViewProps &>(*view.props).resolveTransform(view.layoutMetrics).matrix;
  return {matrix[12], matrix[13]};
}

std::pair<float, float> Mounting::origin(Tag tag) {
  float x = 0, y = 0;
  for (auto *node = find(tag); node && node->view.tag != root_;) {
    auto [dx, dy] = translation(node->view);
    x += node->view.layoutMetrics.frame.origin.x + dx;
    y += node->view.layoutMetrics.frame.origin.y + dy;
    if (node->kind == RN_KIND_MODAL) break;  // it is placed in the window
    node = find(node->parent);
    if (node) x -= node->scrollX, y -= node->scrollY;
  }
  return {x, y};
}

// The deepest node at (x, y), in the coordinates of `tag`'s parent.
Tag Mounting::hit(Tag tag, float x, float y) {
  auto *node = find(tag);
  if (!node) return 0;
  const auto &frame = node->view.layoutMetrics.frame;
  float localX = x - frame.origin.x, localY = y - frame.origin.y;
  if (node->view.props) {
    // Back through the transform, which applies about the box's centre.
    auto m = static_cast<const ViewProps &>(*node->view.props)
                 .resolveTransform(node->view.layoutMetrics)
                 .matrix;
    float det = m[0] * m[5] - m[1] * m[4];
    if (det == 0) return 0;  // flattened to nothing
    float halfWidth = frame.size.width / 2, halfHeight = frame.size.height / 2;
    float qx = localX - halfWidth - m[12], qy = localY - halfHeight - m[13];
    localX = (m[5] * qx - m[4] * qy) / det + halfWidth;
    localY = (m[0] * qy - m[1] * qx) / det + halfHeight;
  }
  bool inside = localX >= 0 && localY >= 0 && localX < frame.size.width &&
                localY < frame.size.height;
  if (!inside && node->kind == RN_KIND_SCROLL) return 0;
  for (auto child = node->children.rbegin(); child != node->children.rend(); ++child) {
    auto *below = find(*child);
    if (below && below->kind == RN_KIND_MODAL) continue;  // see topmost()
    if (auto found = hit(*child, localX + node->scrollX, localY + node->scrollY)) return found;
  }
  return inside ? tag : 0;
}

void Mounting::scrollTo(Batch &batch, Node &node, float x, float y, bool force) {
  if (!node.view.state) return;
  auto state = std::static_pointer_cast<const ConcreteState<ScrollViewState>>(node.view.state);
  auto content = state->getData().getContentSize();
  auto size = node.view.layoutMetrics.frame.size;
  x = std::clamp(x, 0.f, std::max(content.width - size.width, 0.f));
  y = std::clamp(y, 0.f, std::max(content.height - size.height, 0.f));
  if (x == node.scrollX && y == node.scrollY) return;
  (void)force;
  node.scrollX = x;
  node.scrollY = y;
  batch.op(RN_SCROLL, {static_cast<uint32_t>(node.view.tag), units(x), units(y)});

  auto data = state->getData();
  data.contentOffset = {x, y};
  state->updateState(std::move(data));

  if (auto emitter =
          std::dynamic_pointer_cast<const ScrollViewEventEmitter>(node.view.eventEmitter)) {
    ScrollEvent event;
    event.contentSize = content;
    event.contentOffset = {x, y};
    event.containerSize = size;
    event.zoomScale = 1;
    emitter->onScroll(event);
  }
}

void Mounting::wheel(float x, float y, float dx, float dy) {
  for (auto *node = find(topmost(x, y)); node; node = find(node->parent)) {
    // Nothing under a modal scrolls.
    if (node->kind == RN_KIND_MODAL) return;
    if (node->kind != RN_KIND_SCROLL) continue;
    float beforeX = node->scrollX, beforeY = node->scrollY;
    Batch batch;
    scrollTo(batch, *node, beforeX + dx, beforeY + dy, false);
    send(batch);
    if (node->scrollX != beforeX || node->scrollY != beforeY) return;
  }
}

void Mounting::pointer(int phase, Tag tag, float x, float y) {
  if (phase == 0) {
    touched_ = tag;
    auto [ox, oy] = origin(tag);
    touchX_ = ox, touchY_ = oy;
  }
  auto *node = find(touched_);
  if (!node || !node->view.eventEmitter) return;
  auto emitter = std::dynamic_pointer_cast<const TouchEventEmitter>(node->view.eventEmitter);
  if (!emitter) return;
  Touch touch;
  touch.identifier = 0;
  touch.target = touched_;
  touch.pagePoint = {x, y};
  touch.offsetPoint = {x - touchX_, y - touchY_};
  touch.screenPoint = {x, y};
  touch.timeStamp = HighResTimeStamp::now();
  touch.timestamp = static_cast<Float>(touch.timeStamp.toDOMHighResTimeStamp() / 1000);
  TouchEvent event;
  event.changedTouches.insert(touch);
  event.targetTouches.insert(touch);
  if (phase == 0) {
    event.touches.insert(touch);
    emitter->onTouchStart(std::move(event));
    return;
  }
  if (phase == 3) {
    event.touches.insert(touch);
    emitter->onTouchMove(std::move(event));
    return;
  }
  if (phase == 1) {
    // A tap on a switch, which a finger that slid off it is not.
    const auto &size = node->view.layoutMetrics.frame.size;
    float dx = x - touchX_, dy = y - touchY_;
    if (isSwitch(node->view) && dx >= 0 && dy >= 0 && dx < size.width && dy < size.height) {
      toggle(*node);
    }
    emitter->onTouchEnd(std::move(event));
  } else {
    emitter->onTouchCancel(std::move(event));
  }
  touched_ = 0;
}

void Mounting::text(Tag tag, std::string value) {
  auto *node = find(tag);
  if (!node || node->kind != RN_KIND_INPUT || node->value == value) return;
  const auto &props = static_cast<const TextInputProps &>(*node->view.props);
  std::string kept = limited(node->value, value, props.maxLength);
  bool cut = kept != value;
  if (kept == node->value && cut) {  // nothing fitted: put the field back, and report no change
    node->serial++;
    Batch batch;
    encodeInput(batch, *node);
    send(batch);
    return;
  }
  node->value = std::move(kept);
  node->eventCount++;
  if (cut) {
    node->serial++;
    Batch batch;
    encodeInput(batch, *node);
    send(batch);
  }
  if (auto emitter =
          std::dynamic_pointer_cast<const TextInputEventEmitter>(node->view.eventEmitter)) {
    TextInputEventEmitter::Metrics metrics{};
    metrics.text = node->value;
    metrics.eventCount = node->eventCount;
    metrics.target = tag;
    emitter->onChange(metrics);
  }
}

void Mounting::submit(Tag tag) {
  auto *node = find(tag);
  if (!node) return;
  auto emitter = std::dynamic_pointer_cast<const TextInputEventEmitter>(node->view.eventEmitter);
  if (!emitter) return;
  TextInputEventEmitter::Metrics metrics{};
  metrics.text = node->value;
  metrics.eventCount = node->eventCount;
  metrics.target = tag;
  emitter->onSubmitEditing(metrics);
}

void Mounting::key(Tag tag, std::string name) {
  auto *node = find(tag);
  if (!node) return;
  if (auto emitter =
          std::dynamic_pointer_cast<const TextInputEventEmitter>(node->view.eventEmitter)) {
    emitter->onKeyPress({std::move(name), node->eventCount});
  }
}

void Mounting::selection(Tag tag, size_t start, size_t end) {
  auto *node = find(tag);
  if (!node) return;
  auto emitter = std::dynamic_pointer_cast<const TextInputEventEmitter>(node->view.eventEmitter);
  if (!emitter) return;
  TextInputEventEmitter::Metrics metrics{};
  metrics.text = node->value;
  metrics.eventCount = node->eventCount;
  metrics.target = tag;
  long from = units16(node->value, start);
  metrics.selectionRange.location = from;
  metrics.selectionRange.length = units16(node->value, end) - from;
  emitter->onSelectionChange(metrics);
}

void Mounting::focus(Tag tag, bool focused) {
  auto *node = find(tag);
  if (!node) return;
  auto emitter = std::dynamic_pointer_cast<const TextInputEventEmitter>(node->view.eventEmitter);
  if (!emitter) return;
  TextInputEventEmitter::Metrics metrics{};
  metrics.text = node->value;
  metrics.eventCount = node->eventCount;
  metrics.target = tag;
  if (focused) {
    emitter->onFocus(metrics);
  } else {
    emitter->onBlur(metrics);
    emitter->onEndEditing(metrics);
  }
}

}  // namespace rnhost
