# Node emoji identity format

Firmware 0.11.0 and App 0.16.0 use node identity kind 6 with a little-endian
uint16 avatar ID. IDs are indexes into the pinned App emoji catalog; ID 0 is
the default. `MioHereEmojiCatalog.h` defines the shared count (1,850 entries).
The App generator preserves every existing ID before appending new entries.

The authenticated local BLE representation contains the 16-byte local header,
32-byte node key, 2-byte avatar ID, 1-byte Tag count and sorted length-prefixed
Tags. The key's SHA-256 prefix must match the sender Node ID. Unknown avatar IDs
and malformed tag records are rejected.

The private air representation retains the 29-byte private transport header.
Its encrypted body is 98 bytes: node key (32), avatar ID (2), and four opaque
Tag tokens (64). A 16-byte authentication tag makes the complete packet 143
bytes, within the 165-byte business payload ceiling. Raw Tag names and avatar
IDs are not added as separate cleartext adverts.

This is a pre-release wire change, not a compatibility bridge to the previous
kind-6 body. Update the App first, then update all radios communicating with
each other to 0.11.0. Native MeshCore private-text addressing, encryption and ACK
semantics are unchanged. A local route read uses the existing Companion contact
response, independent of the emoji identity packet.

Host tests verify round-trip identity at avatar ID 600, invalid IDs, key binding,
tamper rejection, matching Tag scopes and independent ChaCha20-Poly1305 decoding.
Hardware/build evidence must be reported separately from codec test success.
