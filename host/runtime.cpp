// Runs the app on ReactCxxPlatform's ReactHost. This is the platform's side of it: the components,
// the modules and where mounting goes.
#include "runtime.h"
#include "alert.h"
#include "appearance.h"
#include "frames.h"

#include "addon.h"
#include "http.h"

#include <filesystem>
#include <logger/react_native_log.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsOverridesOSSStable.h>
#include <react/http/IHttpClient.h>
#include <react/http/IWebSocketClient.h>
#include <react/logging/DefaultLogger.h>
#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/image/ImageComponentDescriptor.h>
#include <react/renderer/components/iostextinput/TextInputComponentDescriptor.h>
#include <react/renderer/components/modal/ModalHostViewComponentDescriptor.h>
#include <react/renderer/components/scrollview/ScrollContentViewComponentDescriptor.h>
#include <react/renderer/components/scrollview/ScrollViewComponentDescriptor.h>
#include <react/renderer/components/text/ParagraphComponentDescriptor.h>
#include <react/renderer/components/text/RawTextComponentDescriptor.h>
#include <react/renderer/components/text/TextComponentDescriptor.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include <react/renderer/scheduler/Scheduler.h>
#include <react/renderer/uimanager/IMountingManager.h>
#include <react/runtime/ReactHost.h>
#include <react/utils/ContextContainer.h>
#include <react/utils/RunLoopObserverManager.h>

#include <future>

namespace rnhost {

using namespace facebook;
using namespace facebook::react;

namespace {

constexpr SurfaceId kSurface = 1;

// Views take their configs from their JavaScript, not from the host.
class Flags : public ReactNativeFeatureFlagsOverridesOSSStable {
 public:
  bool useNativeViewConfigsInBridgelessMode() override { return false; }
  // `Pressable` then hears hovering through pointer events, which the host sends.
  bool shouldPressibilityUseW3CPointerEventsForHover() override { return true; }
};

void logJavaScript(const std::string &message, unsigned int level) {
  if (level >= ReactNativeLogLevelWarning) fprintf(stderr, "js: %s\n", message.c_str());
}

// Characters that mean something else in a URL are encoded.
std::string fileUrl(const std::string &path) {
  std::string url = "file://";
  for (char c : std::filesystem::absolute(path).generic_string()) {
    if (c == '%') url += "%25";
    else if (c == '#') url += "%23";
    else if (c == '?') url += "%3F";
    else url += c;
  }
  return url;
}

}  // namespace

// What Fabric tells the platform, passed on to the drawing thread. Called on either thread.
class Runtime::Mounter : public IMountingManager {
 public:
  explicit Mounter(Mounting &mounting) : mounting_(mounting) {
    add<ViewComponentDescriptor>();
    add<ParagraphComponentDescriptor>();
    add<TextComponentDescriptor>();
    add<RawTextComponentDescriptor>();
    add<ScrollViewComponentDescriptor>();
    add<ScrollContentViewComponentDescriptor>();
    add<TextInputComponentDescriptor>();
    add<ImageComponentDescriptor>();
    add<ModalHostViewComponentDescriptor>();
    // A refused name leaves the set, so mounting does not take that component for an add-on's.
    for (auto it = addonNames.begin(); it != addonNames.end();) {
      if (names_.insert(*it).second) {
        providers_->add(addonProvider(*it++));
      } else {
        fprintf(stderr, "add-on component %s: the name is taken\n", it->c_str());
        it = addonNames.erase(it);
      }
    }
    // Asked for on every use of a name that is not registered; React draws an empty view.
    providers_->setComponentDescriptorProviderRequest([this](ComponentName name) {
      std::lock_guard lock(unknownMutex_);
      if (unknown_.insert(name).second) {
        fprintf(stderr, "no native component named %s: it is drawn as an empty view\n", name);
      }
    });
  }

  // Cleared on the drawing thread; queued work then does nothing.
  std::shared_ptr<bool> alive = std::make_shared<bool>(true);

  void executeMount(SurfaceId surface, MountingTransaction &&transaction) override {
    auto shared = std::make_shared<MountingTransaction>(std::move(transaction));
    mainQueue.post([this, surface, shared, alive = alive] {
      if (!*alive) return;
      mounting_.apply(*shared);
      if (run_) run_([surface](Scheduler &scheduler) { scheduler.reportMount(surface); });
    });
  }
  void dispatchCommand(const ShadowView &view, const std::string &name,
                       const folly::dynamic &args) override {
    mainQueue.post([this, tag = view.tag, name, args, alive = alive] {
      if (*alive) mounting_.command(tag, name, args);
    });
  }
  // The native animation driver's changes of opacity and transform, which skip the commit.
  void synchronouslyUpdateViewOnUIThread(Tag tag, const folly::dynamic &changed) override {
    mainQueue.post([this, tag, changed, alive = alive] {
      if (!*alive || !registry_) return;
      mounting_.update(tag, [&](const ShadowView &view) {
        PropsParserContext context{view.surfaceId, *context_};
        return registry_->at(view.componentHandle)
            .cloneProps(context, view.props, RawProps(changed));
      });
    });
  }
  void setSchedulerTaskExecutor(SchedulerTaskExecutor &&run) noexcept override {
    run_ = std::move(run);
  }
  ComponentRegistryFactory getComponentRegistryFactory() override {
    return [this, providers = providers_](
               const EventDispatcher::Weak &dispatcher,
               const std::shared_ptr<const ContextContainer> &context) {
      auto registry = providers->createComponentDescriptorRegistry({dispatcher, context, nullptr});
      // Made on the drawing thread, before anything is mounted.
      registry_ = registry;
      context_ = context;
      return registry;
    };
  }
  bool hasComponent(const std::string &name) override { return names_.count(name) > 0; }

 private:
  template <typename Descriptor>
  void add() {
    auto provider = concreteComponentDescriptorProvider<Descriptor>();
    names_.insert(provider.name);
    providers_->add(provider);
  }

  Mounting &mounting_;
  std::shared_ptr<ComponentDescriptorProviderRegistry> providers_ =
      std::make_shared<ComponentDescriptorProviderRegistry>();
  std::set<std::string> names_;
  std::mutex unknownMutex_;
  std::set<std::string> unknown_;
  SchedulerTaskExecutor run_;
  ComponentDescriptorRegistry::Shared registry_;
  std::shared_ptr<const ContextContainer> context_;
};

Runtime::Runtime(std::string bundle, std::string metro, Screen screen, Mounting &mounting)
    : bundle_(std::move(bundle)), metro_(std::move(metro)), screen_(screen), mounting_(mounting) {
  static bool flags = [] {
    ReactNativeFeatureFlags::override(std::make_unique<Flags>());
    return true;
  }();
  (void)flags;
}

Runtime::~Runtime() { stop(); }

void Runtime::start() {
  mounter_ = std::make_shared<Mounter>(mounting_);
  events_ = std::make_shared<RunLoopObserverManager>();

  auto context = std::make_shared<const ContextContainer>();
  const bool dev = !metro_.empty();
  context->insert(HttpClientFactoryKey, httpClientFactory());
  context->insert(WebSocketClientFactoryKey, getWebSocketClientFactory());

  auto onError = [](jsi::Runtime &, const JsErrorHandler::ProcessedError &error) {
    fprintf(stderr, "JavaScript error: %s\n", error.message.c_str());
    if (error.isFatal) _exit(3);
  };
  TurboModuleProviders modules{
      // As it is when JavaScript asks: the window can learn its scale after start.
      [this, dev,
       script = fileUrl(bundle_)](const std::string &name,
                              const std::shared_ptr<CallInvoker> &invoker)
          -> std::shared_ptr<TurboModule> {
        // ReactCxxPlatform's knows where the development server's bundle came from.
        if (dev && name == "SourceCode") return nullptr;
        return getModule(name, invoker, screen(), script);
      }};
  ReactInstanceConfig config;
  config.appId = config.deviceName = "rnhost";
  config.enableDevMode = dev;
  config.enableInspector = false;
  if (dev) {
    auto colon = metro_.rfind(':');
    config.devServerHost = metro_.substr(0, colon);
    if (colon != std::string::npos) config.devServerPort = std::stoul(metro_.substr(colon + 1));
  }
  host_ = std::make_unique<ReactHost>(config, mounter_, events_, context, onError, logJavaScript,
                                      nullptr, modules, nullptr, nullptr, nullptr,
                                      frames::choreographer());
  if (!host_->loadScript(bundle_, bundle_)) {
    fprintf(stderr, "cannot read %s\n", bundle_.c_str());
    _exit(2);
  }
  mounting_.start(kSurface, screen_.width, screen_.height);
  host_->startSurface(kSurface, "main", folly::dynamic::object(), constraints(), layoutContext());
}

void Runtime::stop() {
  if (!host_) return;
  *mounter_->alive = false;
  host_->stopAllSurfaces();
  // Lets JavaScript finish unmounting before its thread stops.
  auto unmounted = std::make_shared<std::promise<void>>();
  host_->runOnRuntimeScheduler([unmounted](jsi::Runtime &) { unmounted->set_value(); },
                               SchedulerPriority::IdlePriority);
  unmounted->get_future().wait();
  // After unmounting, which can still ask for frames.
  frames::stop();
  host_.reset();
  // With JavaScript gone, nothing can ask for another.
  alert::stop();
  // Drops what the old instance queued while it can still be named.
  mainQueue.drain();
  mounter_.reset();
  events_.reset();
  mounting_.clear();
}

LayoutConstraints Runtime::constraints() const {
  LayoutConstraints constraints;
  constraints.minimumSize = constraints.maximumSize = {screen_.width, screen_.height};
  constraints.layoutDirection = LayoutDirection::LeftToRight;
  return constraints;
}

LayoutContext Runtime::layoutContext() const {
  LayoutContext layout;
  layout.pointScaleFactor = screen_.scale;
  return layout;
}

Screen Runtime::screen() const {
  std::lock_guard lock(screenMutex_);
  return screen_;
}

void Runtime::resize(Screen screen) {
  {
    std::lock_guard lock(screenMutex_);
    screen_ = screen;
  }
  if (!host_) return;
  mounting_.resize(screen.width, screen.height);
  // On the JavaScript thread, so that it cannot collide with a commit of React's. When the two
  // collide, React Native's retry finds its new views already laid out and never sends their
  // onLayout, which leaves a FlatList at its first rows.
  host_->runOnRuntimeScheduler([host = host_.get(), want = constraints(),
                                context = layoutContext()](jsi::Runtime &) {
    host->setSurfaceConstraints(kSurface, want, context);
  });
  host_->emitDeviceEvent(folly::dynamic::array("didUpdateDimensions", dimensions(screen)));
}

void Runtime::schemeChanged() {
  if (!host_) return;
  host_->emitDeviceEvent(folly::dynamic::array(
      "appearanceChanged", folly::dynamic::object("colorScheme", appearance::scheme())));
}

void Runtime::reload() {
  stop();
  start();
}

void Runtime::flushEvents() {
  mainQueue.drain();
  if (events_) events_->onRender();
}

}  // namespace rnhost
