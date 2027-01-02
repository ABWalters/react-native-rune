// The mounted tree and the ops made from it. Input handling is in input.cpp.
#include "mounting.h"
#include "addon.h"
#include "text_units.h"

#include <react/renderer/components/image/ImageEventEmitter.h>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/ImageState.h>
#include <react/renderer/components/iostextinput/TextInputProps.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/text/ParagraphState.h>
#include <react/renderer/components/textinput/TextInputState.h>
#include <react/renderer/components/view/ViewEventEmitter.h>
#include <react/renderer/components/view/ViewProps.h>
#include <folly/json.h>

#include <algorithm>

namespace rnhost {

using namespace facebook::react;

namespace {

int kindOf(const ShadowView &view) {
  std::string_view name = view.componentName;
  if (name == "Paragraph") return RN_KIND_TEXT;
  if (name == "ScrollView") return RN_KIND_SCROLL;
  if (name == "TextInput") return RN_KIND_INPUT;
  if (name == "Image") return RN_KIND_IMAGE;
  if (name == "ModalHostView") return RN_KIND_MODAL;
  if (addonNames.count(std::string(name))) return RN_KIND_ADDON;
  return RN_KIND_VIEW;
}

}  // namespace

Mounting::Node *Mounting::find(Tag tag) {
  auto found = nodes_.find(tag);
  return found == nodes_.end() ? nullptr : &found->second;
}

bool Mounting::hasText(const std::string &needle) const {
  for (const auto &[tag, node] : nodes_) {
    if (node.kind != RN_KIND_TEXT || !node.view.state) continue;
    auto state = std::static_pointer_cast<const ConcreteState<ParagraphState>>(node.view.state);
    if (state->getData().attributedString.getString().find(needle) != std::string::npos) {
      return true;
    }
  }
  return false;
}

void Mounting::send(Batch &batch) {
  if (batch.words.empty()) return;
  backend.apply(batch.words.data(), batch.words.size(), batch.blob.data(), batch.blob.size());
}

void Mounting::start(SurfaceId root, float width, float height) {
  root_ = root;
  nodes_[root].view.tag = root;
  Batch batch;
  batch.op(RN_CREATE, {static_cast<uint32_t>(root), RN_KIND_VIEW});
  encodeRoot(batch, width, height);
  batch.op(RN_ROOT, {static_cast<uint32_t>(root)});
  send(batch);
}

void Mounting::resize(float width, float height) {
  Batch batch;
  encodeRoot(batch, width, height);
  send(batch);
  syncModals();
}

// The root's box is the window's: it clips, on white.
void Mounting::encodeRoot(Batch &batch, float width, float height) {
  nodes_[root_].view.layoutMetrics.frame.size = {width, height};
  auto at = batch.begin(RN_NODE);
  batch.words.push_back(root_);
  batch.words.insert(batch.words.end(), {0, 0, units(width), units(height), RN_CLIP, 0xffffffffu,
                                         1000});
  batch.words.resize(at + 3 + RN_NODE_WORDS, 0);
  batch.end(at);
}

void Mounting::clear() {
  nodes_.clear();
  touched_ = 0;
  Batch batch;
  batch.op(RN_CLEAR, {});
  send(batch);
}

void Mounting::encode(Batch &batch, Node &node) {
  const auto &view = node.view;
  const auto &props = static_cast<const ViewProps &>(*view.props);
  const auto &metrics = view.layoutMetrics;
  const auto &frame = metrics.frame;
  auto borders = props.resolveBorderMetrics(metrics);

  uint32_t flags = 0;
  if (props.getClipsContentToBounds() || node.kind == RN_KIND_SCROLL) flags |= RN_CLIP;
  if (props.pointerEvents == PointerEventsMode::None) flags |= RN_POINTER_NONE;
  if (props.pointerEvents == PointerEventsMode::BoxNone) flags |= RN_POINTER_BOX_NONE;
  if (props.pointerEvents == PointerEventsMode::BoxOnly) flags |= RN_POINTER_BOX_ONLY;
  if (metrics.displayType == DisplayType::None) flags |= RN_HIDDEN;
  if (props.events[ViewEvents::Offset::PointerEnter] ||
      props.events[ViewEvents::Offset::PointerLeave]) {
    flags |= RN_HOVER;
  }

  uint32_t shadow = 0;
  float dx = 0, dy = 0, blur = 0;
  if (!props.boxShadow.empty()) {
    const auto &s = props.boxShadow.front();
    shadow = argb(s.color);
    dx = s.offsetX, dy = s.offsetY, blur = s.blurRadius;
  } else if (props.shadowOpacity > 0) {
    shadow = argb(props.shadowColor);
    auto alpha = static_cast<uint32_t>((shadow >> 24) * std::min(props.shadowOpacity, 1.f));
    shadow = (shadow & 0xffffff) | alpha << 24;
    dx = props.shadowOffset.width, dy = props.shadowOffset.height;
    blur = props.shadowRadius * 2;
  }

  auto radius = [](const CornerRadii &r) { return units(r.horizontal); };
  batch.op(RN_NODE,
           {static_cast<uint32_t>(view.tag), units(frame.origin.x), units(frame.origin.y),
            units(frame.size.width), units(frame.size.height), flags, argb(props.backgroundColor),
            static_cast<uint32_t>(std::lround(props.opacity * 1000)),
            radius(borders.borderRadii.topLeft), radius(borders.borderRadii.topRight),
            radius(borders.borderRadii.bottomRight), radius(borders.borderRadii.bottomLeft),
            units(borders.borderWidths.left), units(borders.borderWidths.top),
            units(borders.borderWidths.right), units(borders.borderWidths.bottom),
            argb(borders.borderColors.left), argb(borders.borderColors.top),
            argb(borders.borderColors.right), argb(borders.borderColors.bottom), shadow, units(dx),
            units(dy), units(blur)});

  auto transform = props.resolveTransform(metrics);
  if (transform != Transform::Identity()) {
    const auto &m = transform.matrix;
    auto fixed = [](Float v) {
      return static_cast<uint32_t>(static_cast<int32_t>(std::lround(v * 65536)));
    };
    batch.op(RN_TRANSFORM, {static_cast<uint32_t>(view.tag), fixed(m[0]), fixed(m[1]), fixed(m[4]),
                            fixed(m[5]), units(m[12]), units(m[13])});
  }

  if (node.kind == RN_KIND_TEXT && view.state) {
    auto state = std::static_pointer_cast<const ConcreteState<ParagraphState>>(view.state);
    const auto &data = state->getData();
    auto at = batch.begin(RN_TEXT);
    batch.words.push_back(view.tag);
    const auto &insets = metrics.contentInsets;
    const auto &props = static_cast<const ParagraphProps &>(*view.props);
    // The state's paragraph attributes only follow a change of words or size: use the props'.
    encodeText(batch, data.attributedString, props.paragraphAttributes, insets.left, insets.top,
               insets.right, insets.bottom, props.isSelectable);
    batch.end(at);
  }
  if (node.kind == RN_KIND_INPUT) encodeInput(batch, node);
  if (node.kind == RN_KIND_ADDON) {
    auto at = batch.begin(RN_ADDON);
    batch.words.push_back(view.tag);
    batch.string(view.componentName);
    batch.string(addonProps(*view.props));
    batch.end(at);
  }
  if (node.kind == RN_KIND_IMAGE) encodeImage(batch, node);
  encodeAccessibility(batch, node);
}

// The state holds the source that fits the box best, of those the props offer.
static ImageSource sourceOf(const ShadowView &view) {
  if (view.state) {
    auto state = std::static_pointer_cast<const ConcreteState<ImageState>>(view.state);
    return state->getData().getImageSource();
  }
  const auto &sources = static_cast<const ImageProps &>(*view.props).sources;
  return sources.empty() ? ImageSource{} : sources.front();
}

void Mounting::update(Tag tag, const PropsUpdate &with) {
  auto *node = find(tag);
  if (!node || !node->view.props) return;
  node->view.props = with(node->view);
  Batch batch;
  encode(batch, *node);
  send(batch);
}

void Mounting::encodeImage(Batch &batch, Node &node) {
  const auto &props = static_cast<const ImageProps &>(*node.view.props);
  auto at = batch.begin(RN_IMAGE);
  batch.words.push_back(node.view.tag);
  auto uri = sourceOf(node.view).uri;
  // The state's source has the screen's scale: the file's own is in the props.
  float scale = 1;
  for (const auto &source : props.sources) {
    if (source.uri == uri && source.scale > 0) scale = source.scale;
  }
  const auto &insets = node.view.layoutMetrics.contentInsets;
  batch.string(uri);
  batch.words.insert(batch.words.end(),
                     {static_cast<uint32_t>(props.resizeMode), props.tintColor ? 1u : 0u,
                      props.tintColor ? argb(*props.tintColor) : 0u, units(scale),
                      units(insets.left), units(insets.top), units(insets.right),
                      units(insets.bottom)});
  batch.end(at);
}

void Mounting::encodeInput(Batch &batch, Node &node) {
  const auto &props = static_cast<const TextInputProps &>(*node.view.props);
  if (props.text != node.propValue) {
    node.propValue = props.text;
    if (props.mostRecentEventCount >= node.eventCount && props.text != node.value) {
      node.value = props.text;
      node.serial++;
    }
  }
  if (props.selection) {
    std::pair<int, int> wanted{props.selection->start, props.selection->end};
    if (wanted != node.propSelection) {
      node.propSelection = wanted;
      select(node, wanted.first, wanted.second);
    }
  }
  const auto &a = props.textAttributes;
  float size = std::isnan(a.fontSize) ? 14 : a.fontSize;
  const auto &insets = node.view.layoutMetrics.contentInsets;
  auto submit = props.getNonDefaultSubmitBehavior();
  uint32_t flags = (props.multiline ? RN_INPUT_MULTILINE : 0u) |
                   (props.traits.editable ? RN_INPUT_EDITABLE : 0u) |
                   (props.traits.secureTextEntry ? RN_INPUT_SECURE : 0u) |
                   (submit != SubmitBehavior::Newline ? RN_INPUT_SUBMITS : 0u) |
                   (submit == SubmitBehavior::BlurAndSubmit ? RN_INPUT_BLURS : 0u) |
                   (props.autoFocus ? RN_INPUT_AUTOFOCUS : 0u);
  auto at = batch.begin(RN_INPUT);
  batch.words.push_back(node.view.tag);
  batch.string(node.value);
  batch.string(props.placeholder);
  batch.words.insert(
      batch.words.end(),
      {props.placeholderTextColor ? argb(props.placeholderTextColor) : 0xff9ca3afu,
       a.foregroundColor ? argb(a.foregroundColor) : 0xff000000u, units(size),
       static_cast<uint32_t>(fontWeightOf(a)), static_cast<uint32_t>(fontFamilyOf(a)),
       flags, units(insets.left), units(insets.top),
       units(insets.right), units(insets.bottom), node.serial,
       static_cast<uint32_t>(bytesAt(node.value, node.selectStart)),
       static_cast<uint32_t>(bytesAt(node.value, node.selectEnd)), node.selectSerial});
  batch.end(at);
}

void Mounting::apply(const MountingTransaction &transaction) {
  Batch batch;
  std::vector<Tag> scrollers;
  for (const auto &mutation : transaction.getMutations()) {
    switch (mutation.type) {
      case ShadowViewMutation::Create: {
        const auto &view = mutation.newChildShadowView;
        auto &node = nodes_[view.tag];
        node = Node{};
        node.kind = kindOf(view);
        store(node, view);
        batch.op(RN_CREATE,
                 {static_cast<uint32_t>(view.tag), static_cast<uint32_t>(node.kind)});
        encode(batch, node);
        break;
      }
      case ShadowViewMutation::Delete: {
        auto tag = mutation.oldChildShadowView.tag;
        nodes_.erase(tag);
        if (touched_ == tag) touched_ = 0;
        batch.op(RN_DELETE, {static_cast<uint32_t>(tag)});
        break;
      }
      case ShadowViewMutation::Insert: {
        auto tag = mutation.newChildShadowView.tag;
        auto *parent = find(mutation.parentTag);
        auto *node = find(tag);
        if (!parent || !node) break;
        auto index = std::min<size_t>(mutation.index, parent->children.size());
        parent->children.insert(parent->children.begin() + index, tag);
        node->parent = mutation.parentTag;
        batch.op(RN_INSERT, {static_cast<uint32_t>(mutation.parentTag),
                             static_cast<uint32_t>(tag), static_cast<uint32_t>(index)});
        break;
      }
      case ShadowViewMutation::Remove: {
        auto tag = mutation.oldChildShadowView.tag;
        auto *parent = find(mutation.parentTag);
        if (!parent) break;
        auto &children = parent->children;
        auto child = std::find(children.begin(), children.end(), tag);
        if (child == children.end()) break;
        batch.op(RN_REMOVE,
                 {static_cast<uint32_t>(mutation.parentTag), static_cast<uint32_t>(tag),
                  static_cast<uint32_t>(child - children.begin())});
        children.erase(child);
        break;
      }
      case ShadowViewMutation::Update: {
        auto *node = find(mutation.newChildShadowView.tag);
        if (!node) break;
        store(*node, mutation.newChildShadowView);
        // The root's box is the window's: see encodeRoot().
        if (node->view.tag != root_) encode(batch, *node);
        break;
      }
    }
  }
  // A list that shrank must not stay scrolled past its end.
  for (auto &[tag, node] : nodes_) {
    if (node.kind == RN_KIND_SCROLL && (node.scrollX > 0 || node.scrollY > 0)) {
      scrollTo(batch, node, node.scrollX, node.scrollY, false);
    }
  }
  send(batch);
  syncModals();
}

void Mounting::command(Tag tag, const std::string &name, const folly::dynamic &args) {
  auto *node = find(tag);
  if (!node) return;
  Batch batch;
  if (node->kind == RN_KIND_ADDON) {
    auto at = batch.begin(RN_COMMAND);
    batch.words.push_back(tag);
    batch.string(name);
    batch.string(folly::toJson(args));
    batch.end(at);
  } else if (node->kind == RN_KIND_SCROLL && name == "scrollTo") {
    scrollTo(batch, *node, args[0].asDouble(), args[1].asDouble(), true);
  } else if (node->kind == RN_KIND_SCROLL && name == "scrollToEnd") {
    scrollTo(batch, *node, node->scrollX, 1e12f, true);
  } else if (name == "focus" || name == "blur") {
    batch.op(RN_FOCUS, {static_cast<uint32_t>(tag), name == "focus" ? 1u : 0u});
  } else if (name == "setTextAndSelection" && node->kind == RN_KIND_INPUT) {
    if (args[0].asInt() >= node->eventCount) {
      bool changed = args[1].isString() && args[1].getString() != node->value;
      if (changed) {
        node->value = args[1].getString();
        node->serial++;
      }
      int start = args.size() > 3 ? args[2].asInt() : -1;
      if (start >= 0) select(*node, start, args[3].asInt());
      if (changed || start >= 0) encodeInput(batch, *node);
    }
  }
  send(batch);
}

void Mounting::event(Tag tag, const std::string &name, const std::string &json) {
  auto *node = find(tag);
  if (!node || !node->view.eventEmitter) return;
  if (node->kind != RN_KIND_ADDON && (name == "pointerEnter" || name == "pointerLeave")) {
    hover(*node, name == "pointerEnter");
    return;
  }
  if (node->kind == RN_KIND_IMAGE) {
    imageEvent(*node, name, folly::parseJson(json));
    return;
  }
  if (node->kind == RN_KIND_MODAL) {
    requestClose(*node);
    return;
  }
  if (node->kind != RN_KIND_ADDON) return;
  auto emitter = std::static_pointer_cast<const ViewEventEmitter>(node->view.eventEmitter);
  emitter->dispatchEvent(name, folly::parseJson(json));
}

// The library tells no position, so the event has none.
void Mounting::hover(const Node &node, bool over) {
  auto emitter = std::static_pointer_cast<const ViewEventEmitter>(node.view.eventEmitter);
  PointerEvent event{};
  event.pointerType = "mouse";
  over ? emitter->onPointerEnter(event) : emitter->onPointerLeave(event);
}

void Mounting::imageEvent(const Node &node, const std::string &name, const folly::dynamic &data) {
  auto emitter = std::static_pointer_cast<const ImageEventEmitter>(node.view.eventEmitter);
  if (name == "loadStart") {
    emitter->onLoadStart();
    return;
  }
  auto source = sourceOf(node.view);
  if (name == "load") {
    source.size = {static_cast<Float>(data["width"].asInt()),
                   static_cast<Float>(data["height"].asInt())};
    source.scale = 1;
    emitter->onLoad(source);
  } else {
    emitter->onError(ImageErrorInfo{"cannot load " + source.uri, 0, {}});
  }
  emitter->onLoadEnd();
}

}  // namespace rnhost
