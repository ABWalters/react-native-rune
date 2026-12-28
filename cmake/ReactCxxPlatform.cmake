# Adds ReactCxxPlatform, React Native's C++ host layer: ReactHost, the JavaScript thread, timers,
# core modules and the development server client. The npm package leaves it out, so it comes from
# React Native's source at the same version.
#
# Defines RN_HOST_LIBRARIES, object libraries that an executable links directly. Include after
# Dependencies.cmake and ReactNative.cmake.

include_guard(GLOBAL)

string(JSON url GET "${third_party_archives_json}" react-native url)
file(READ "${REACT_NATIVE_DIR}/package.json" react_native_package)
string(JSON react_native_version GET "${react_native_package}" version)
if(NOT url MATCHES "/v${react_native_version}\\.tar\\.gz$")
  message(FATAL_ERROR "cmake/third-party-archives.json has ${url}, but the installed react-native "
    "is ${react_native_version}. The two must match.")
endif()

set(source "${RNGTK_THIRD_PARTY_DIR}/react-native")
rngtk_fetch_archive(react-native "${source}"
  PATTERNS "react-native-${react_native_version}/packages/react-native/ReactCxxPlatform")
set(REACT_CXX_PLATFORM_DIR "${source}/packages/react-native/ReactCxxPlatform")

# For the development server's messages.
rngtk_fetch_archive(nlohmann_json "${RNGTK_THIRD_PARTY_DIR}/nlohmann_json")
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE
  "${RNGTK_THIRD_PARTY_DIR}/nlohmann_json/include")

# The development server client hashes its device's name with SHA-256, the one thing it asks of
# OpenSSL: cmake/openssl/ has that, so building needs no OpenSSL.
add_library(rn_sha256 INTERFACE)
target_include_directories(rn_sha256 INTERFACE "${CMAKE_CURRENT_LIST_DIR}/openssl")
add_library(OpenSSL::Crypto ALIAS rn_sha256)

# react/utils is headers only here: host/events.cpp takes the place of its one source file.
add_library(react_cxx_platform_react_utils INTERFACE)
target_include_directories(react_cxx_platform_react_utils INTERFACE "${REACT_CXX_PLATFORM_DIR}")
target_link_libraries(react_cxx_platform_react_utils INTERFACE
  react_debug react_renderer_core react_utils)

# Boost is headers only here. On Windows its headers would otherwise ask the linker for libraries.
add_compile_definitions(BOOST_ALL_NO_LIB)

set(RN_HOST_LIBRARIES)
foreach(module coremodules devsupport http io logging renderer/scheduler runtime threading
    nativemodule renderer/uimanager)
  add_subdirectory("${REACT_CXX_PLATFORM_DIR}/react/${module}" "ReactCxxPlatform/${module}")
  string(REPLACE "/" "_" name "react_cxx_platform_react_${module}")
  list(APPEND RN_HOST_LIBRARIES ${name})
endforeach()

# Its WebSocket client, which its CMake files leave to each platform to add.
target_sources(react_cxx_platform_react_http PRIVATE
  "${REACT_CXX_PLATFORM_DIR}/react/http/platform/cxx/WebSocketClient.cpp")
target_link_libraries(react_cxx_platform_react_http boost glog react_debug)
