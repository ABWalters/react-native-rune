// The views React Native mounted: kept as a tree, sent to the library as ops, and the target of
// its input. Scroll offsets live here, so scrolling is the same with every library. Drawing thread
// only.
#pragma once

#include "host.h"

#include <react/renderer/mounting/MountingTransaction.h>
#include <react/renderer/mounting/ShadowView.h>

#include <functional>
#include <unordered_map>

namespace rnhost {

// controls.cpp
bool isSwitch(const facebook::react::ShadowView &view);
bool switchIsOn(const facebook::react::ShadowView &view);

class Mounting {
 public:
  void start(facebook::react::SurfaceId root, float width, float height);
  void resize(float width, float height);
  void clear();
  void apply(const facebook::react::MountingTransaction &transaction);
  // Replaces a view's props with no commit of React's, as the native animation driver does.
  using PropsUpdate =
      std::function<facebook::react::Props::Shared(const facebook::react::ShadowView &)>;
  void update(facebook::react::Tag tag, const PropsUpdate &with);
  void command(facebook::react::Tag tag, const std::string &name, const folly::dynamic &args);

  void pointer(int phase, facebook::react::Tag tag, float x, float y);
  void wheel(float x, float y, float dx, float dy);
  void text(facebook::react::Tag tag, std::string value);
  void focus(facebook::react::Tag tag, bool focused);
  void submit(facebook::react::Tag tag);
  bool activate(facebook::react::Tag tag);  // false: no onAccessibilityTap
  void key(facebook::react::Tag tag, std::string name);
  void selection(facebook::react::Tag tag, size_t start, size_t end);  // byte offsets
  void event(facebook::react::Tag tag, const std::string &name, const std::string &json);

  size_t size() const { return nodes_.size(); }
  bool hasText(const std::string &needle) const;

 private:
  struct Node {
    facebook::react::ShadowView view;
    facebook::react::Tag parent = 0;
    std::vector<facebook::react::Tag> children;
    int kind = RN_KIND_VIEW;
    bool shown = false;  // a modal React has been told it sees
    float scrollX = 0, scrollY = 0;
    std::string value;  // what a text field holds
    std::string propValue;
    uint32_t serial = 0;
    int eventCount = 0;
    // The selection React last asked for, in UTF-16 units, and how often it has asked.
    int selectStart = 0, selectEnd = 0;
    uint32_t selectSerial = 0;
    std::pair<int, int> propSelection{-1, -1};
    bool described = false;  // the library holds accessibility words for it
  };

  Node *find(facebook::react::Tag tag);
  void encode(Batch &batch, Node &node);
  void encodeRoot(Batch &batch, float width, float height);
  void encodeInput(Batch &batch, Node &node);
  void encodeImage(Batch &batch, Node &node);
  void toggle(const Node &node);
  // modals.cpp
  void store(Node &node, const facebook::react::ShadowView &view);
  std::vector<facebook::react::Tag> modals();
  void syncModals();
  facebook::react::Tag topmost(float x, float y);
  void imageEvent(const Node &node, const std::string &name, const folly::dynamic &data);
  void requestClose(const Node &node);
  void hover(const Node &node, bool over);
  void encodeAccessibility(Batch &batch, Node &node);
  static void select(Node &node, int start, int end) {
    node.selectStart = start, node.selectEnd = end, node.selectSerial++;
  }
  void scrollTo(Batch &batch, Node &node, float x, float y, bool force);
  void send(Batch &batch);
  std::pair<float, float> origin(facebook::react::Tag tag);
  facebook::react::Tag hit(facebook::react::Tag tag, float x, float y);

  std::unordered_map<facebook::react::Tag, Node> nodes_;
  facebook::react::Tag root_ = 0;
  facebook::react::Tag touched_ = 0;
  float touchX_ = 0, touchY_ = 0;
};

}  // namespace rnhost
