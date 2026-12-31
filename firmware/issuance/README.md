# Issuance core

This directory vendors the owner-provided iHere signed-IHMF verification,
hardware-target payload validation, rollback/idempotence checks, activation and
A/B storage core. PROVENANCE.json records the exact source and hashes.
No private vault material or private/seed bytes are vendored. The runtime passes
a null logger so inherited trace hooks cannot emit secret payloads.
Only the Ed25519 verifier is instantiated; the HMAC compact-verifier header is
retained because legacy parsing references its format constants.

Reserved storage: 0xCC000..0xD3FFF (32KiB), below the existing MeshCore filesystem.
Ordinary firmware images end before 0xCC000. The hardware adapter must enforce
bounds, page alignment and flash readback before installing on actual devices.

Local hardening after the recorded source snapshot: Ed25519 verification also
checks reserved bytes, exact payload length and the declared payload SHA-256;
the verification-only TweetNaCl randombytes stub aborts instead of returning
predictable zero bytes. Future key generation must use an approved RNG provider.

VerifiedIssuanceStorage preserves full signed envelopes and exposes only
validated payloads to the activation core. Its refresh rechecks even after a
CRC-correct overwrite. evaluate_issuance binds the derived authorization to
signed validity and current schedule/profile; an unknown phone clock is a
separate state from recovery-required. The nRF52840 runtime integrates signed
storage, factory maintenance, protected transport and device-only restoration;
physical T9 acceptance is summarized in the repository README.


## Cloud issuance first articles

Run `python scripts/build_card_receipt.py` after the normal dependency preparation.
Use `--model card` or `--model t9` to opt into USB receipt schema 1. Application UF2 files are in separate target directories under `.build/card-receipt/build/`. T9 always means the keyboard board. The historical BLE test profile is excluded from issuance. Check the physical board before installing any UF2. Do not substitute a
public OTA package or infer support from the displayed firmware version.

The USB identity includes board and receipt_schema. A successful installation
returns manifest_hash for the complete signed record and payload_hash for
the signed payload. Both are SHA-256 over bytes read back from storage after
activation. A mismatch fails closed. The production issuer must verify the
target, both receipts and final identity, then reconcile the cloud result.
Never use a production UID to run automated tests.
