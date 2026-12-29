#include "http.h"

#include <rn_net.h>

#include <cstdio>

namespace rnhost {
namespace {

using namespace facebook::react;

struct Token : http::IRequestToken {
  uint64_t id;
  explicit Token(uint64_t id) : id(id) {}
  void cancel() noexcept override { rnnet_cancel(id); }
};

void handle(void *context, const rnnet_event *event) {
  auto *callbacks = static_cast<http::NetworkCallbacks *>(context);
  if (event->kind == RNNET_RESPONSE) {
    http::Headers headers;
    for (size_t i = 0; i < event->header_count; i++) {
      headers.emplace_back(event->headers[i].name, event->headers[i].value);
    }
    if (callbacks->onResponse) callbacks->onResponse(event->status, std::move(headers));
  } else if (event->kind == RNNET_BODY) {
    auto body = folly::IOBuf::copyBuffer(event->data, event->len);
    if (callbacks->sendIncrementalUpdates && callbacks->onBodyIncremental) {
      callbacks->onBodyIncremental(event->received, event->total, std::move(body));
    } else if (callbacks->onBody) {
      callbacks->onBody(std::move(body));
    }
  } else {
    // A cancelled request says no more: React Native has already forgotten it.
    if (event->status != RNNET_CANCELLED && callbacks->onResponseComplete) {
      std::string error(reinterpret_cast<const char *>(event->data), event->len);
      callbacks->onResponseComplete(std::move(error), event->status == RNNET_TIMED_OUT);
    }
    delete callbacks;
  }
}

// No exception may reach Rust, which calls this.
void deliver(void *context, const rnnet_event *event) noexcept {
  try {
    handle(context, event);
  } catch (const std::exception &e) {
    fprintf(stderr, "networking: %s\n", e.what());
  }
}

std::vector<rnnet_pair> pairs(const http::Headers &headers) {
  std::vector<rnnet_pair> pairs;
  for (const auto &[name, value] : headers) pairs.push_back({name.c_str(), value.c_str()});
  return pairs;
}

class Client : public IHttpClient {
 public:
  std::unique_ptr<http::IRequestToken> sendRequest(
      http::NetworkCallbacks &&callbacks, const std::string &method, const std::string &url,
      const http::Headers &headers, const http::Body &body, uint32_t timeout,
      std::optional<std::string>) override {
    if (body.blob) {
      if (callbacks.onResponseComplete) callbacks.onResponseComplete("cannot send a Blob", false);
      return nullptr;
    }
    auto list = pairs(headers);
    rnnet_request request{};
    request.method = method.c_str();
    request.url = url.c_str();
    request.headers = list.data();
    request.header_count = list.size();
    request.timeout_ms = timeout;
    request.incremental = callbacks.sendIncrementalUpdates;
    std::vector<std::vector<rnnet_pair>> partHeaders;
    std::vector<rnnet_part> parts;
    if (body.formData) {
      partHeaders.reserve(body.formData->size());
      for (const auto &field : *body.formData) {
        const auto &own = partHeaders.emplace_back(pairs(field.headers));
        parts.push_back({field.fieldName.c_str(), own.data(), own.size(),
                         field.string ? field.string->c_str() : nullptr,
                         field.string ? field.string->size() : 0,
                         field.uri ? field.uri->c_str() : nullptr});
      }
      request.parts = parts.data();
      request.part_count = parts.size();
    } else if (body.base64) {
      request.base64 = body.base64->c_str();
    } else if (body.string) {
      request.body = reinterpret_cast<const uint8_t *>(body.string->data());
      request.body_len = body.string->size();
    }
    auto *context = new http::NetworkCallbacks(std::move(callbacks));
    return std::make_unique<Token>(rnnet_send(&request, deliver, context));
  }
};

}  // namespace

HttpClientFactory httpClientFactory() {
  return [] { return std::make_unique<Client>(); };
}

}  // namespace rnhost
