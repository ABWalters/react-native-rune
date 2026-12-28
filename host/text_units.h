// React Native counts a field's text in UTF-16 units; the library counts bytes of UTF-8.
#pragma once

#include <string>

namespace rnhost {

// The bytes of the UTF-8 character at `at`.
inline size_t charBytes(const std::string &s, size_t at) {
  size_t end = at + 1;
  while (end < s.size() && (s[end] & 0xc0) == 0x80) end++;
  return end - at;
}

// The length in UTF-16 units of the first `bytes` of `s`.
inline long units16(const std::string &s, size_t bytes = std::string::npos) {
  long count = 0;
  for (size_t at = 0; at < s.size() && at < bytes; at += charBytes(s, at))
    count += charBytes(s, at) == 4 ? 2 : 1;
  return count;
}

// Where the UTF-16 unit `unit` starts, in bytes, at most the end.
inline size_t bytesAt(const std::string &s, long unit) {
  size_t at = 0;
  for (long count = 0; at < s.size() && count < unit; at += charBytes(s, at))
    count += charBytes(s, at) == 4 ? 2 : 1;
  return at;
}

}  // namespace rnhost
