# MioHere Firmware

[Keyboard T9 controls and checks](docs/t9-keyboard.md) · [Protocol](docs/protocol.md) · [Security](SECURITY.md) · [Contributing](CONTRIBUTING.md)

MioHere is an interest-channel firmware built on a pinned MeshCore companion transport. It supports public Tag messages, institution announcements and approximate Tag heatmap contributions through the MioHere App.

Original software is Copyright © 2026 **MioHere Oy**, released under [MIT](LICENSE). MeshCore, the Arduino framework and other dependencies retain their own terms: [NOTICE](NOTICE), [third-party notices](THIRD_PARTY_NOTICES.md).

## Behavior

- Same-Tag listeners receive without membership approval or first advertising their interests.
- Tag text and emoji use a 120-byte UTF-8 budget. Private text uses native MeshCore peer encryption and its 160-byte text budget. Both use Node IDs.
- Native MeshCore plain private text and ACKs are supported. Location-free signed adverts introduce reply keys. Native public channel text, CLI messages and location advertisements remain blocked.
- Mesh forwarding runs independently of the phone inbox; transport duplicate handling, path bounds and scheduling remain enabled.
- The phone supplies time. Unknown time after boot is distinct from missing issuance.
- One physical RST clears Bluetooth ownership for no-PIN re-pairing; normal software/OTA restart preserves bonds and identity.
- A live App lease gates delivery to the phone. The keyboard T9 also has a local, RAM-only inbox after owner phone time sync. Reconnecting does not replay its history to the App.
- Signed issuance records gate protected traffic; private transport covers discovery, Tag messages and coarse areas.
- Owner-secured settings expose forwarding hops, path-hash length and timing, while ordinary radio retuning/power writes remain blocked.

## Build targets

| PlatformIO environment | Board metadata | Bluetooth name | Validation |
| --- | --- | --- | --- |
| `miohere_t9_companion_ble` | `miohere_t9` | **MioHere T9** | Historical BLE test target only; not for new devices |
| `miohere_t9_keyboard` | `miohere_t9_keyboard` | **MioHere T9** | OLED and keypad. Full production issuance acceptance pending. |
| `miohere-card` | `miohere_card` | **MioHere Card** | USB identification verified on a Card; full issuance acceptance pending |

The **MioHere-0.11.2** release for Card and T9 Keyboard includes [USB identification and verified installation receipts](docs/usb-release.md). The legacy BLE-only T9 stays at 0.11.1 and is excluded from new issuance. Building a candidate does not publish it. `boards/` contains software variant definitions. Hardware CAD, PCB layouts, manufacturing and OEM documents are private and are not distributed.

## Build

The PlatformIO default is Card. In VS Code, select the target explicitly
before uploading. Use `miohere-card` for Card and `miohere_t9_keyboard`
for T9. Never use the historical BLE-only test target to update a keyboard
radio. Both models share a USB identifier.

Requirements: Python 3.12+, PlatformIO Core and internet access for initial pinned dependencies. Compilation does not require a radio or private issuance vault. From the repository root:

```sh
python scripts/build_firmware.py --prepare
pio run -e miohere-card
pio run -e miohere_t9_keyboard
```

Preparation verifies pinned source identities and downloads dependencies into ignored `.build/`. PlatformIO uses `.pio/`. Machine-specific overrides belong in ignored `platformio.local.ini`. The public source contains a factory **public verification anchor**, not issuer private keys or device/network seeds. Community issuers must use their own keys/material; compiling a verifier does not grant official issuance.

## Artifacts and memory boundaries

Each build produces `.pio/build/<environment>/miohere-<board>-ota.zip`: application image, DFU metadata and `miohere.json`. Bootloader/SoftDevice updates are excluded. Board-supported USB recovery artifacts are produced only where the family/layout is known. Never cross-flash board packages.

Card builds also produce `firmware-card.uf2` for USB drag-and-drop installation.
It uses the generic nRF52840 application family `0xADA52840`, supported by
Adafruit-compatible UF2 bootloaders, and requires S140 6.1.1 with application
start `0x26000`. A mounted USB drive alone does not establish compatibility;
check its `INFO_UF2.TXT` and bootloader documentation. Factory Card bootloaders
have not been physically inspected. This file updates only the application,
not the bootloader or SoftDevice. Firmware installation does not issue device
authorization material. App Bluetooth updates continue to use the OTA ZIP.

| Region | Range |
| --- | --- |
| Application | `0x26000` to exclusive `0xCC000` |
| Issuance | `0xCC000..0xD3FFF`, 32 KiB |
| Existing filesystem | `0xD4000..0xF3FFF` |

Linker, packaging and App validators enforce the application boundary. Normal updates preserve issuance/filesystem records. Package hashes detect corruption; they are not firmware-publisher signatures.

## Pairing and light

An unbound radio admits bonded Just Works pairing for a bounded window. Confirm the phone dialog when shown; no PIN is entered. Press RST once to clear a previous owner, or use the connected App Unpair action. This preserves Node ID and issuance.

| State | LED |
| --- | --- |
| Ready, advertising / waiting | One 100 ms pulse every 2 seconds |
| Ready, connected | Off |
| Missing/invalid issuance requiring recovery | Two short pulses every 2 seconds, including while connected |

T9 GPIO behavior has been checked. Physical Card optical validation remains separate.

## Issuance and recovery

Signed manifests bind material to the hardware UID. Persistent records are revalidated; signature, scope, payload hash, version and activation rules gate business traffic. App recovery uses a device-authorized credential and a fresh service challenge; delivery is sealed to the requesting device and does not restore phone history.

Factory vaults, signing keys, real DeviceSeed/KeySchedule seeds, seed-bearing manifests, ownership databases and restoration deliveries stay outside the checkout. Reserved flash storage is not a hardware secure element. See [security boundaries](docs/security-model.md).

## Verification

Build a target first to resolve its Crypto dependency. With Python `cryptography` and Clang available, run:

```sh
python tests/run_issuance_core_tests.py
python scripts/check_public_tree.py
```

`CC` and `CXX` select host compilers. Synthetic tests cover signed storage, UID binding, rollback/idempotence, interrupted writes, independent crypto vectors, private transport, recovery proof and business-setting bounds. They neither require production credentials nor touch radios.

Physical integration has covered dual BLE-only T9s, server-downloaded Android BLE OTA, same-Tag text/emoji, signed feed filtering, background reception, non-retrieval of missed traffic, actual material-loss recovery, unpair/re-pair and heatmap withdrawal. This is not a range, battery-life, three-radio multi-hop, production-certification or physical Card claim. Internal logs and real device identifiers are not distributed.

## Layout

| Path | Responsibility |
| --- | --- |
| `boards`, `platform/nrf52` | Software variants, toolchain and shared configuration |
| `firmware/common` | Policy, LED, lease and business-setting interfaces |
| `firmware/issuance` | Verified storage, activation, private transport and recovery |
| `scripts` | Pinned preparation, overlays and application packaging |
| `tests`, `tools` | Synthetic verification and institution publishing utilities |

Do not add hardware designs, private material or generated evidence. The public-tree guard rejects prohibited paths even if force-added to Git.
