#pragma once
namespace handheld {
struct Link {
  bool storage, owner, window, advertising, linked, connected;
};
Link readLink();
} // namespace handheld
