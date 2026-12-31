# USB identification and application updates

| Model | PlatformIO | OTA board | USB identification | UF2 family |
| --- | --- | --- | --- | --- |
| Card | miohere-card | miohere_card | board=miohere_card, variant omitted | 0xADA52840 |
| T9 Keyboard | miohere_t9_keyboard | miohere_t9_keyboard | board=miohere_t9, variant=keyboard | 0x239A0029 |

Build both normal targets with PlatformIO after source preparation. The
factory helper is an isolated build option, not a separate protocol.
Use the normal target outputs for candidate validation. Keep all publication
steps separate. Check version, application SHA-256 and matching UF2 bytes
before promoting the same application to USB and OTA.

Use the CDC application port, not the bootloader. The application descriptor
is 239A:8029 on both builds. The T9 bootloader can enumerate as 239A:0029.
Neither VID/PID, the advertised name, nor a UF2 family determines the board.
Read maintenance.identify.json or maintenance.status.json without changing
the clock, pairing or records. Require receipt_schema=1, the model above,
an uppercase 16-hex hardware_uid, firmware_version, auth_state and
current_device_id (null on blank hardware). NO_KEY alone does not prove
that a unit has never been issued. Match against the authoritative ledger.

Only accept SUCCESS after activation and exact storage readback. Verify
manifest_hash against the complete signed envelope and payload_hash against
the payload, and match the UID, record type, version and applicable identity.
The schedule may be staged before a device ID exists. A retry uses the same
signed bytes and version. Do not generate a new identity for a lost reply.
An existing device can require phone time after a reboot. USB maintenance
time does not substitute for paired phone time on the keyboard radio.

For a Card on older firmware, update the Card application first and then
read USB identity again. A keyboard unit reporting MioHere T9 Keyboard
uses its own OTA channel in a compatible app. A unit reporting MioHere T9
cannot be classified as keyboard hardware over BLE. Do not cross-flash it
automatically. Physically verify the keyboard, bootloader and installed S140
6.1.1 before a supervised keyboard USB migration, then re-identify.
Legacy BLE-only T9 hardware is never eligible for new issuance.
Application images start at 0x26000 and end before 0xCC000. They do not
install the bootloader, SoftDevice or issuance data.

Package markers are consistency checks, not a signature or a successful
hardware receipt. Use the authorized release source and perform hardware
acceptance separately.
