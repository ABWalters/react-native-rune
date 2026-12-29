# The networking library (net/), which Cargo builds as a static library for the host.
set(RN_NET_TARGET "${CMAKE_BINARY_DIR}/net")
set(RN_NET_LIBRARY
  "${RN_NET_TARGET}/release/${CMAKE_STATIC_LIBRARY_PREFIX}rn_net${CMAKE_STATIC_LIBRARY_SUFFIX}")
add_custom_target(rn_net_build
  COMMAND ${CMAKE_COMMAND} -E env "CARGO_TARGET_DIR=${RN_NET_TARGET}"
    cargo build --release --locked -p rn-net
    --manifest-path "${CMAKE_CURRENT_SOURCE_DIR}/rune/Cargo.toml"
  BYPRODUCTS "${RN_NET_LIBRARY}"
  USES_TERMINAL VERBATIM)
add_library(rn_net STATIC IMPORTED)
add_dependencies(rn_net rn_net_build)
# The system libraries Rust's standard library and the certificate check need.
if(APPLE)
  set(RN_NET_SYSTEM "-framework Security" "-framework CoreFoundation"
    "-framework SystemConfiguration" iconv)
elseif(WIN32)
  set(RN_NET_SYSTEM advapi32 bcrypt crypt32 kernel32 ncrypt ntdll secur32 userenv ws2_32)
else()
  set(RN_NET_SYSTEM m ${CMAKE_DL_LIBS})
endif()
set_target_properties(rn_net PROPERTIES
  IMPORTED_LOCATION "${RN_NET_LIBRARY}"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/net/include"
  INTERFACE_LINK_LIBRARIES "${RN_NET_SYSTEM}")
