#pragma once
#include "ihere/security/private_tag_protocol.hpp"
#include <cstring>

namespace miohere {
inline const char* localTag(const char* name) {
  constexpr char prefix[] = "#miohere-tag-";
  constexpr std::size_t length = sizeof(prefix) - 1;
  return name && std::strncmp(name, prefix, length) == 0 &&
      ihere::security::PrivateTagProtocol::valid_tag(name + length)
      ? name + length : nullptr;
}
}
