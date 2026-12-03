# Security and release boundary

Signed, UID-bound device/schedule records are revalidated from reserved storage;
CRC alone does not prove issuance. The verifier checks payload hash, size, scope,
versions and activation consistency. Tests cover tampering, rollback, idempotence
and interrupted writes. Unknown phone time is not treated as a lost seed.

PrivateTagCodec uses secret-backed authenticated encryption and bounded freshness
checks for discovery, Tag chat and coarse-area contributions. Same-Tag listeners
with valid material can receive without publishing first. Public channels are not
confidential invitation-only groups.

The public factory anchor is a verification key. It is intentionally readable.
Private signers, per-device seeds, shared schedule seeds, seed-bearing signed
manifests, credential exports and issuer/ownership/recovery databases are never
public build inputs. A signed seed manifest is still confidential.

Recovery credentials are bound to an authorized recovery key. Fresh service
challenges and device-specific X25519/HKDF/AEAD delivery prevent a claimed UID
alone from authorizing recovery. Cryptographic correctness does not make this
nRF52840 partition a secure enclave or protect it against every physical attack.

Forks can change local policy. They cannot manufacture a valid official issuer
signature merely by replacing a check. Extracted material and boot/readout
protection are separate production-security considerations.

No hardware CAD, PCB, enclosure, manufacturing or OEM documents are included.
The software variant files required to compile remain under `boards/`.
