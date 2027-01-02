# The React Native host and the null library. React Native's C++ core and Hermes are built from
# the npm package in node_modules. The CMake files under cmake/ are react-native-gtk's (MIT, see
# NOTICE), with the GTK parts removed.
cmake_minimum_required(VERSION 3.25)
project(rnhost LANGUAGES C CXX)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "Build with Clang: React Native does not compile with GCC.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options("SHELL:$<$<COMPILE_LANGUAGE:CXX>:-include cstdint>")

if(WIN32)
  # windows.h without its min and max macros, the C library without its warnings and with M_PI, and
  # the macro React Native's Windows files look for.
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES
    _WINDOWS)
endif()

set(REACT_NATIVE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/node_modules/react-native")
set(REACT_COMMON_DIR "${REACT_NATIVE_DIR}/ReactCommon")
set(REACT_ANDROID_DIR "${REACT_NATIVE_DIR}/ReactAndroid")

find_package(Threads REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)
include(ReactNative)
include(ReactCxxPlatform)
include(Net)

add_executable(rnhost
  host/main.cpp host/runtime.cpp host/mounting.cpp host/input.cpp host/accessibility.cpp host/text.cpp
  host/modules.cpp host/events.cpp host/http.cpp host/addon.cpp host/frames.cpp
  host/controls.cpp host/linking.cpp
  host/modals.cpp host/appearance.cpp host/alert.cpp)
target_link_libraries(rnhost PRIVATE ${RN_HOST_LIBRARIES} ${RN_LIBRARIES} Threads::Threads ${CMAKE_DL_LIBS}
  rn_net
  $<$<PLATFORM_ID:Linux>:atomic>)
target_compile_options(rnhost PRIVATE -Wall -Wno-unused-parameter -fexceptions -frtti)
# Where the Hermes library is, which macOS does not find by itself.
set_property(TARGET rnhost APPEND PROPERTY BUILD_RPATH "${CMAKE_BINARY_DIR}/hermes/lib")
if(WIN32)  # Windows looks for DLLs next to the program.
  add_custom_command(TARGET rnhost POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_RUNTIME_DLLS:rnhost> "$<TARGET_FILE_DIR:rnhost>" COMMAND_EXPAND_LISTS)
endif()

add_library(rn_null SHARED null/null.cpp)
set_target_properties(rn_null PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)  # as elsewhere
