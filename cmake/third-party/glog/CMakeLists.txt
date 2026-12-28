# glog on Windows, from the headers and sources its release has for it. ReactAndroid's CMake file,
# which the other platforms use, is for Unix only.
cmake_minimum_required(VERSION 3.25)
project(glog LANGUAGES CXX)

set(src glog-0.3.5/src)
add_library(glog STATIC
  ${src}/demangle.cc
  ${src}/logging.cc
  ${src}/raw_logging.cc
  ${src}/symbolize.cc
  ${src}/utilities.cc
  ${src}/vlog_is_on.cc
  ${src}/windows/port.cc)
# config.h and port.h.
target_include_directories(glog PRIVATE ${src}/windows)
target_include_directories(glog PUBLIC exported)
# A static library, and no ERROR macro, which windows.h has already.
target_compile_definitions(glog PUBLIC GOOGLE_GLOG_DLL_DECL= GLOG_NO_ABBREVIATED_SEVERITIES)
# Windows has snprintf of its own.
target_compile_definitions(glog PRIVATE HAVE_SNPRINTF)
target_compile_options(glog PRIVATE -w)
