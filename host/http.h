// The HTTP client React Native's development server support downloads the app with.
#pragma once

#include <react/http/IHttpClient.h>

namespace rnhost {

// Plain http only: for a development server on this machine or its network.
facebook::react::HttpClientFactory devHttpClientFactory();

}  // namespace rnhost
