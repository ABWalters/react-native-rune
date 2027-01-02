#include "modules.h"
#include "alert.h"
#include "appearance.h"

#include "frames.h"
#include "host.h"
#include "linking.h"

#include <ReactCommon/CallInvoker.h>
#include <folly/dynamic.h>
#include <jsi/JSIDynamic.h>

#include <map>

namespace rnhost {

using namespace facebook;
using namespace facebook::react;

namespace {

// A module as a table of functions.
class Module : public TurboModule {
 public:
  using Method = std::function<jsi::Value(jsi::Runtime &, const jsi::Value *, size_t)>;

  Module(std::string name, std::shared_ptr<CallInvoker> invoker)
      : TurboModule(std::move(name), std::move(invoker)) {}

  Module &constants(folly::dynamic value) {
    methods_["getConstants"] = [value](jsi::Runtime &rt, const jsi::Value *, size_t) {
      return jsi::valueFromDynamic(rt, value);
    };
    return *this;
  }
  Module &method(const std::string &name, Method method) {
    methods_[name] = std::move(method);
    return *this;
  }
  jsi::Value get(jsi::Runtime &rt, const jsi::PropNameID &propName) override {
    auto found = methods_.find(propName.utf8(rt));
    if (found == methods_.end()) return jsi::Value::undefined();
    return jsi::Function::createFromHostFunction(
        rt, propName, 0,
        [method = found->second](jsi::Runtime &rt, const jsi::Value &, const jsi::Value *args,
                                 size_t count) { return method(rt, args, count); });
  }

 private:
  std::map<std::string, Method> methods_;
};

jsi::Value nothing(jsi::Runtime &, const jsi::Value *, size_t) {
  return jsi::Value::undefined();
}

// Tells `Appearance` of the app's own choice, after the caller has noted it.
void emitScheme(const std::shared_ptr<CallInvoker> &invoker) {
  invoker->invokeAsync([](jsi::Runtime &rt) {
    auto emitter = rt.global().getPropertyAsObject(rt, "__rctDeviceEventEmitter");
    auto event = jsi::Object(rt);
    event.setProperty(rt, "colorScheme",
                      jsi::String::createFromUtf8(rt, appearance::scheme()));
    emitter.getPropertyAsFunction(rt, "emit")
        .callWithThis(rt, emitter, "appearanceChanged", event);
  });
}

}  // namespace

folly::dynamic dimensions(const Screen &screen) {
  folly::dynamic metrics = folly::dynamic::object("width", screen.width)("height", screen.height)(
      "scale", screen.scale)("fontScale", 1);
  return folly::dynamic::object("window", metrics)("screen", metrics);
}

std::shared_ptr<TurboModule> getModule(const std::string &name,
                                       const std::shared_ptr<CallInvoker> &invoker,
                                       const Screen &screen, const std::string &script) {
  auto module = std::make_shared<Module>(name, invoker);
  if (name == "PlatformConstants") {
    module->constants(folly::dynamic::object("isTesting", false)("forceTouchAvailable", false)(
        "reactNativeVersion",
        folly::dynamic::object("major", 0)("minor", 89)("patch", 1)("prerelease", nullptr))(
        "osVersion", "18.0")("systemName", "iOS")("interfaceIdiom", "phone"));
  } else if (name == "DeviceInfo") {
    module->constants(folly::dynamic::object("Dimensions", dimensions(screen)));
  } else if (name == "SettingsManager") {  // iOS's user defaults, which development mode reads
    module->constants(folly::dynamic::object("settings", folly::dynamic::object()))
        .method("setValues", nothing)
        .method("deleteValues", nothing);
  } else if (name == "SourceCode") {
    // Where `require`d files are found: beside the bundle.
    module->constants(folly::dynamic::object("scriptURL", script));
  } else if (name == "ImageLoader") {  // <Image> insists on it; its methods are not here yet
  } else if (name == "AppState") {
    module->constants(folly::dynamic::object("initialAppState", "active"))
        .method("getCurrentAppState",
                [](jsi::Runtime &rt, const jsi::Value *args, size_t) {
                  auto state = jsi::Object(rt);
                  state.setProperty(rt, "app_state", "active");
                  args[0].asObject(rt).asFunction(rt).call(rt, state);
                  return jsi::Value::undefined();
                })
        .method("addListener", nothing)
        .method("removeListeners", nothing);
  } else if (name == "AlertManager") {
    module->method("alertWithArgs", [invoker](jsi::Runtime &rt, const jsi::Value *args,
                                              size_t count) {
      return alert::show(rt, args, count, invoker);
    });
  } else if (name == "Appearance") {
    module
        ->method("getColorScheme",
                 [](jsi::Runtime &rt, const jsi::Value *, size_t) {
                   return jsi::Value(rt, jsi::String::createFromUtf8(rt, appearance::scheme()));
                 })
        .method("setColorScheme",
                [invoker](jsi::Runtime &rt, const jsi::Value *args, size_t count) {
                  auto before = appearance::scheme();
                  appearance::choose(count > 0 && args[0].isString()
                                         ? args[0].getString(rt).utf8(rt)
                                         : "");
                  if (appearance::scheme() != before) emitScheme(invoker);
                  return jsi::Value::undefined();
                })
        .method("addListener", nothing)
        .method("removeListeners", nothing);
  } else if (name == "KeyboardObserver") {
    module->method("addListener", nothing).method("removeListeners", nothing);
  } else if (name == "LinkingManager") {
    module->method("addListener", nothing)
        .method("removeListeners", nothing)
        .method("getInitialURL", linking::initialUrl)
        .method("canOpenURL",
                [invoker](jsi::Runtime &rt, const jsi::Value *args, size_t count) {
                  return linking::canOpen(rt, args, count, invoker);
                })
        .method("openURL",
                [invoker](jsi::Runtime &rt, const jsi::Value *args, size_t count) {
                  return linking::open(rt, args, count, invoker);
                })
        .method("openSettings", linking::openSettings);
  } else if (name == "RnFrames") {  // js/frames.js
    module->method("next", [invoker](jsi::Runtime &rt, const jsi::Value *args, size_t) {
      frames::next({rt, args[0].asObject(rt).asFunction(rt), invoker});
      return jsi::Value::undefined();
    });
  } else if (name == "Clipboard") {
    module->method("setString", [](jsi::Runtime &rt, const jsi::Value *args, size_t) {
      auto text = args[0].asString(rt).utf8(rt);
      mainQueue.post([text] {
        backend.clipboard(reinterpret_cast<const uint8_t *>(text.data()), text.size());
      });
      return jsi::Value::undefined();
    });
  } else {
    return nullptr;  // ReactCxxPlatform has the rest
  }
  return module;
}

}  // namespace rnhost
