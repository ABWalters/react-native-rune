# Builds the part of folly React Native uses, as folly_runtime, from the
# release Dependencies.cmake downloads. Its own CMake project builds all of
# folly and needs many more libraries.

cmake_minimum_required(VERSION 3.25)
project(folly LANGUAGES CXX)

# Public, so React Native's code sees folly configured as it was built.
set(folly_flags
  # No generated folly-config.h: these flags configure it instead.
  -DFOLLY_NO_CONFIG=1
  -DFOLLY_MOBILE=0
  -DFOLLY_CFG_NO_COROUTINES=1)
# Windows has neither: folly's own stand-ins, added below, provide them.
if(NOT WIN32)
  list(APPEND folly_flags -DFOLLY_HAVE_CLOCK_GETTIME=1 -DFOLLY_HAVE_PTHREAD=1)
endif()

# Without this folly defines jemalloc's function names as variables, which other libraries (the TLS
# one, in net/) then call.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND folly_flags -DFOLLY_HAVE_WEAK_SYMBOLS=1)
endif()

add_library(folly_runtime STATIC
  folly/Conv.cpp
  folly/detail/StaticSingletonManager.cpp
  folly/memory/ReentrantAllocator.cpp
  folly/Demangle.cpp
  folly/FileUtil.cpp
  folly/Format.cpp
  folly/ScopeGuard.cpp
  folly/SharedMutex.cpp
  folly/String.cpp
  folly/Unicode.cpp
  folly/Uri.cpp
  folly/concurrency/CacheLocality.cpp
  folly/container/detail/F14Table.cpp
  folly/detail/FileUtilDetail.cpp
  folly/detail/Futex.cpp
  folly/detail/SplitStringSimd.cpp
  folly/detail/UniqueInstance.cpp
  folly/hash/SpookyHashV2.cpp
  folly/io/IOBuf.cpp
  folly/json/dynamic.cpp
  folly/json/json.cpp
  folly/json/json_pointer.cpp
  folly/lang/CString.cpp
  folly/lang/Exception.cpp
  folly/lang/SafeAssert.cpp
  folly/lang/ToAscii.cpp
  folly/memory/SanitizeAddress.cpp
  folly/memory/detail/MallocImpl.cpp
  folly/net/NetOps.cpp
  folly/portability/SysUio.cpp
  folly/synchronization/ParkingLot.cpp
  folly/synchronization/SanitizeThread.cpp
  folly/system/AtFork.cpp
  folly/system/ThreadId.cpp
  folly/system/ThreadName.cpp)
if(WIN32)
  foreach(name Builtins Dirent Fcntl Libgen Malloc PThread Sched Sockets Stdio Stdlib String SysFile
      SysMembarrier SysMman SysResource SysStat SysTime Time Unistd)
    target_sources(folly_runtime PRIVATE folly/portability/${name}.cpp)
  endforeach()
  target_sources(folly_runtime PRIVATE folly/net/detail/SocketFileDescriptorMap.cpp)
  # For the pthread stand-in above.
  set(thread_source "${RNGTK_THIRD_PARTY_DIR}/boost_thread/libs/thread/src/win32")
  add_library(boost_thread_windows STATIC
    "${thread_source}/thread.cpp" "${thread_source}/tss_dll.cpp" "${thread_source}/tss_pe.cpp")
  target_compile_definitions(boost_thread_windows
    PUBLIC BOOST_THREAD_USE_LIB PRIVATE BOOST_THREAD_BUILD_LIB)
  target_compile_options(boost_thread_windows PRIVATE -w -fexceptions -frtti)
  target_link_libraries(boost_thread_windows PRIVATE boost)
  target_link_libraries(folly_runtime PUBLIC boost_thread_windows)
  target_link_libraries(folly_runtime PUBLIC ws2_32)
  # Its Windows files warn, which React Native's -Werror would fail.
  target_compile_options(folly_runtime PRIVATE -w)
endif()
target_compile_options(folly_runtime PUBLIC ${folly_flags})
# folly picks up React Native's -Werror through fast_float, and uses
# std::unexpected_handler, which libstdc++ 16 deprecates.
target_compile_options(folly_runtime
  PRIVATE -Wno-sign-compare -Wno-error=deprecated-declarations)
target_include_directories(folly_runtime PUBLIC .)
target_link_libraries(folly_runtime
  PUBLIC boost double-conversion fast_float fmt glog)
