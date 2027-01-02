#include "alert.h"

#include "host.h"

#include <folly/dynamic.h>
#include <jsi/JSIDynamic.h>
#include <react/bridging/Bridging.h>

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace rnhost::alert {

namespace jsi = facebook::jsi;
using Callback = facebook::react::AsyncCallback<double, std::string>;

namespace {

struct Waiting {
  Callback callback;
  std::vector<double> keys;  // React Native's name for each button
};

std::mutex mutex;  // JavaScript asks, the drawing thread answers
std::map<int32_t, Waiting> waiting;
int32_t last = 0;

// A string as a field of the block, which a zero byte would end early.
std::string field(const folly::dynamic *value) {
  auto found = value && value->isString() ? value->getString() : "";
  std::erase(found, '\0');
  return found;
}

std::string text(const folly::dynamic &args, const char *name) {
  return field(args.get_ptr(name));
}

}  // namespace

jsi::Value show(jsi::Runtime &runtime, const jsi::Value *args, size_t,
                const std::shared_ptr<facebook::react::CallInvoker> &invoker) {
  auto given = jsi::dynamicFromValue(runtime, args[0]);
  Waiting alert{{runtime, args[1].asObject(runtime).asFunction(runtime), invoker}, {}};
  // The title and message, then each button's style and label, each ended by a zero byte.
  std::string blob = text(given, "title") + '\0' + text(given, "message") + '\0';
  auto cancel = text(given, "cancelButtonKey"), destructive = text(given, "destructiveButtonKey");
  if (auto *buttons = given.get_ptr("buttons"); buttons && buttons->isArray()) {
    for (const auto &button : *buttons) {
      for (const auto &[key, label] : button.items()) {
        auto name = key.asString();
        blob += name == cancel ? 'c' : name == destructive ? 'd' : 'n';
        blob += field(&label);
        blob += '\0';
        alert.keys.push_back(std::stod(name));
      }
    }
  }
  if (alert.keys.empty()) {
    blob += std::string("nOK") + '\0';
    alert.keys.push_back(0);
  }
  int32_t id;
  {
    std::lock_guard lock(mutex);
    id = ++last;
    waiting.emplace(id, std::move(alert));
  }
  mainQueue.post([id, blob] {
    {
      std::lock_guard lock(mutex);
      if (!waiting.count(id)) return;  // stopped since
    }
    backend.alert(id, reinterpret_cast<const uint8_t *>(blob.data()), blob.size());
  });
  return jsi::Value::undefined();
}

void answer(int32_t id, int32_t index) {
  std::lock_guard lock(mutex);
  auto found = waiting.find(id);
  if (found == waiting.end()) return;
  auto &keys = found->second.keys;
  if (index >= 0 && static_cast<size_t>(index) < keys.size()) {
    found->second.callback.call(keys[index], std::string());
  }
  waiting.erase(found);
}

void stop() {
  {
    std::lock_guard lock(mutex);
    waiting.clear();
  }
  backend.alert(0, nullptr, 0);
}

}  // namespace rnhost::alert
