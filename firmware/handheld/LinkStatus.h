#pragma once
#include <stdint.h>
namespace handheld {
struct Link {
  bool storage, owner, window, advertising, linked, connected;
};
Link readLink();
uint32_t linkGeneration();
} // namespace handheld
