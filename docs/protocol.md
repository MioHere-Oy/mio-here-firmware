# MioHere companion protocol overview

The product uses a secured Nordic UART Service: service
`6e400001-b5a3-f393-e0a9-e50e24dcca9e`, phone-to-radio characteristic
`6e400002-b5a3-f393-e0a9-e50e24dcca9e`, and radio-to-phone notifications
`6e400003-b5a3-f393-e0a9-e50e24dcca9e`.
Bonded/encrypted ownership is required before business and maintenance access.

The maintained MeshCore companion interface supplies device info, phone-time
synchronization, battery, stats, channel configuration and application data.
The product overlay accepts native MeshCore plain private text and location-free
public-key introductions, while rejecting native public-channel text, location
advertisements and radio parameter/power writes. It does not expose arbitrary
CLI execution or private-key export through the App.

Product maintenance requests begin `F0 4D 48 01`, followed by an operation byte.
The runtime source is authoritative for strict lengths and status replies.

| Operation | Purpose |
| --- | --- |
| 1 | Pairing diagnostic status |
| 2 | Secured-owner unpair; explicit confirmation byte required |
| 3 | Start/renew or stop the App business lease |
| 4 | Issuance status |
| 5–9 | Bounded recovery request/upload/enroll/commit operations |
| 10–11 | Read/write typed business settings |

Business settings schema1 is nine bytes: schema, hop limit, path-hash bytes and
three little-endian scaled timing factors. Bounds are 1–64 hops, 1–3 hash bytes,
receive factor0–20 and flood/direct factor0–2. GET is five request bytes; SET
is14; successful replies are15. The interface carries no radio waveform or seed fields.

Local channel names identify discovery, per-Tag traffic and institution
announcements. PrivateTagCodec and the actual runtime bridge protect the Tag
discovery/chat/coarse-area path; those local names are not proof of an on-air
plaintext path. Same-Tag receive admission does not require prior publication.

Institution identity, publisher grants and announcements use bounded signed
formats. A receiver's subscription and signature checks decide what its App
displays. Raw keys and locally assigned labels cannot create an official
institution verification badge.

Phone time is authoritative. The device must receive a phone time after boot
before time-bound issuance becomes ready. Expired, missing/invalid and unknown-time
states are distinct. See code/tests for exact formats and failure conditions.

## Native private text

Use the pinned Companion commands: 9 for complete contact records, 30 for full-key contact lookup, 2 for plain direct text and 10 for receive draining. Private send uses type 0, the MeshCore attempt byte, authoritative phone timestamp, a six-byte public-key prefix and up to 160 UTF-8 text bytes. Longer retry attempts follow the upstream extended-attempt rules. Native channel text and CLI text are not enabled by this feature.

Response 6 reports queue acceptance, a four-byte expected ACK and an estimated timeout. It is not delivery confirmation. Push 0x82 confirms only its matching ACK. Receive codes 7/16 retain the standard MeshCore layouts; the App timestamps display/history with its own receipt time. Native signed adverts carry the fixed product name and public key without coordinates or Tags.

Private V2 kind 6 is a Tag-discovery identity record, not a replacement direct-message protocol: an encrypted 96-byte body contains the 32-byte native public key and four 16-byte opaque Tag tokens. The decoder checks SHA-256(public key)[0:8] against the Node ID and exposes only locally matched Tags. Total wire size is 141 bytes. Direct messages themselves continue to use standard MeshCore encryption and routing.

Private-text admission is checked before ACK generation. Missing issuance or an inactive App lease means no acceptance ACK and no offline inbox. Relaying remains independent. App local ignore rules also apply to direct text, without broadcasting a block or memo to other nodes.
