#include "http.h"

#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <atomic>
#include <thread>

namespace rnhost {
namespace {

using namespace facebook::react;
namespace beast = boost::beast;
using tcp = boost::asio::ip::tcp;

// A cancelled request runs to its end and then says nothing.
struct Token : http::IRequestToken {
  std::shared_ptr<std::atomic_bool> cancelled = std::make_shared<std::atomic_bool>(false);
  void cancel() noexcept override { *cancelled = true; }
};

struct Response {
  unsigned status;
  http::Headers headers;
  std::string body;
};

Response fetch(const std::string &method, const std::string &url, const http::Headers &headers,
               const std::string &body) {
  constexpr std::string_view kScheme = "http://";
  if (url.compare(0, kScheme.size(), kScheme) != 0) throw std::runtime_error("not an http URL");
  auto slash = url.find('/', kScheme.size());
  auto authority = url.substr(kScheme.size(), slash - kScheme.size());
  auto target = slash == std::string::npos ? "/" : url.substr(slash);
  auto colon = authority.rfind(':');
  auto host = authority.substr(0, colon);
  auto port = colon == std::string::npos ? "80" : authority.substr(colon + 1);

  boost::asio::io_context io;
  beast::tcp_stream stream(io);
  stream.connect(tcp::resolver(io).resolve(host, port));
  beast::http::request<beast::http::string_body> request{
      beast::http::string_to_verb(method), target, 11};
  request.set(beast::http::field::host, authority);
  for (const auto &[name, value] : headers) request.set(name, value);
  request.body() = body;
  request.prepare_payload();
  beast::http::write(stream, request);

  beast::flat_buffer buffer;
  beast::http::response_parser<beast::http::string_body> parser;
  parser.body_limit(boost::none);  // a development bundle is larger than the default 8 MB
  beast::http::read(stream, buffer, parser);

  auto &message = parser.get();
  Response response{message.result_int(), {}, std::move(message.body())};
  for (const auto &field : message) {
    response.headers.emplace_back(std::string(field.name_string()), std::string(field.value()));
  }
  return response;
}

class Client : public IHttpClient {
 public:
  std::unique_ptr<http::IRequestToken> sendRequest(
      http::NetworkCallbacks &&callbacks, const std::string &method, const std::string &url,
      const http::Headers &headers, const http::Body &body, uint32_t,
      std::optional<std::string>) override {
    auto token = std::make_unique<Token>();
    std::thread([callbacks = std::move(callbacks), method, url, headers,
                 text = body.string.value_or(""), cancelled = token->cancelled] {
      std::string error;
      try {
        auto response = fetch(method, url, headers, text);
        if (*cancelled) return;
        if (callbacks.onResponse) callbacks.onResponse(response.status, response.headers);
        if (callbacks.onBody) callbacks.onBody(folly::IOBuf::copyBuffer(response.body));
      } catch (const std::exception &e) {
        error = e.what();
      }
      if (!*cancelled && callbacks.onResponseComplete) callbacks.onResponseComplete(error, false);
    }).detach();
    return token;
  }
};

}  // namespace

HttpClientFactory devHttpClientFactory() {
  return [] { return std::make_unique<Client>(); };
}

}  // namespace rnhost
