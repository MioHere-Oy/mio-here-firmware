#pragma once
#include <array>
#include <cstdint>

namespace ihere {
enum class TagCollection : std::uint8_t { My = 1, Find = 2 };
enum class HeatLevel : std::uint8_t { None, Low, Medium, High, Limited };
enum class RuntimeAuthState : std::uint8_t {
  AuthOk, Limited, Revoked, Unprovisioned, RmaRequired
};
enum class RadioMode : std::uint8_t { Silent, Discovery, Maintenance };

using CanonicalTagId = std::array<std::uint8_t, 8>;
// A walk-by page exposes several short, authenticated candidate tokens.  The
// page nonce is nevertheless long enough to make a recorded Reply useful only
// during the sender's very small local outstanding window.  It is not a clock
// and is never compared with a peer value.
using BeaconNonce = std::array<std::uint8_t, 6>;
using BeaconToken = std::array<std::uint8_t, 3>;
using BeaconMac = std::array<std::uint8_t, 4>;
using ReplyNonce = std::array<std::uint8_t, 4>;
using ReplyProof = std::array<std::uint8_t, 8>;
// Kept only for the inactive MatchEngine compatibility facade. It is not a
// V2 wire field and cannot authenticate or trigger a MatchCandidate.
using MatchToken = std::array<std::uint8_t, 8>;
using ContributionId = std::array<std::uint8_t, 6>;
using HeatToken = std::array<std::uint8_t, 8>;

enum class DiscoveryFrameType : std::uint8_t {
  // Values 0x6 and 0x7 deliberately make the paged walk-by wire format
  // incompatible with both V1 and V2. A receiver must never reinterpret an
  // older recorded frame as a current liveness proof.
  Beacon = 6,
  Reply = 7,
};

inline constexpr std::size_t kBeaconTokensPerPage = 4;

// Walk-by discovery is intentionally clock-free. One ordinary advertisement
// carries a page of exact-tag prefilters under one cryptographically random
// nonce. Only a Reply bound to a locally issued, still-outstanding nonce *and*
// page slot can create a MatchCandidate.
struct DiscoveryBeacon {
  TagCollection collection{TagCollection::My};
  std::uint8_t token_count{0};
  BeaconNonce nonce{};
  std::array<BeaconToken, kBeaconTokensPerPage> tokens{};
  BeaconMac mac{};
};

struct DiscoveryReply {
  TagCollection responder_collection{TagCollection::My};
  BeaconNonce target_nonce{};
  std::uint8_t target_slot{0};
  ReplyNonce nonce{};
  ReplyProof proof{};
};

struct MatchCandidate {
  CanonicalTagId tag_id{};
  std::uint8_t color_slot{0};
  std::int8_t rssi{0};
  std::uint32_t seen_at_ms{0};
};

struct HeatContribution {
  std::uint8_t protocol_version{1};
  std::uint8_t region_profile{0};
  // Wire-compatible legacy name. This is the sender's window counter low
  // word; verification never reconstructs a receiver-relative epoch.
  std::uint16_t epoch_low{0};
  ContributionId contribution_id{};
  HeatToken heat_token{};
  std::uint8_t weight_flags{0};
  std::uint8_t sequence{0};
  std::array<std::uint8_t, 6> mic{};
};
}  // namespace ihere
