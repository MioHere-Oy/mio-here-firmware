# T9 keyboard development target

Build with `pio run -e miohere_t9_keyboard` after the normal pinned source preparation.
The Card target and the existing BLE-only T9 have separate build filters. Only the
keyboard target compiles the handheld adapter, U8g2 and the instrumented copy of
MyMesh. The copy is generated under variants/t9_keyboard. Its receive hooks run
after the existing Tag decoder and separate local delivery from the phone lease.
No phone backlog is added. The BLE product label remains MioHere T9. The hardware
query and OTA catalog key are MioHere T9 Keyboard and miohere_t9_keyboard.
The OTA candidate is local only. Existing public catalogs do not offer this build.

## Upgrade isolation

The keyboard build reports MioHere T9 Keyboard in the 40-byte hardware
field. The legacy T9 shares the scan name and UF2 family 0x239A0029.
Only install firmware-t9-keyboard.uf2 on a confirmed keyboard board.
A drag-and-drop bootloader cannot distinguish these models by family.
Do not rename a legacy OTA or UF2 as a keyboard update.

Before publishing UF2 and OTA outputs the build checks the compiled device
query string against the selected target. The App checks the keyboard marker
and compiled version in the OTA binary, compares a recovery UF2 against its
exact payload, and checks hardware, device identity and version on reconnect.
These are accidental mix-up checks. They do not authenticate a publisher
or prove that a board running the wrong firmware is physically that model.

Build miohere-card, miohere_t9_companion_ble and miohere_t9_keyboard together.
In the App checkout run flutter test with
--dart-define=T9_OTA_BUILD_ROOT=ABSOLUTE_FIRMWARE_BUILD_DIRECTORY
and test/keyboard_ota_test.dart. The directory is the firmware .pio/build
folder. This uses real application files and simulated reconnects. Physical
DFU, storage preservation and recovery still require hardware acceptance.

## Home navigation

The bent arrow in a page title matches the key directly above 1, below
Left. Tap it to go back one level. Holding DEL for 800 ms is an alternative.
In Key test the arrow is itself under test, so hold DEL to exit.
The application displays the MioHere mark and company name for 1.1 seconds
without pausing radio processing. A factory bootloader may draw its own
screen before application startup. Application UF2 files do not replace it.
The keyboard target recognizes the original loader and a display-only
MioHere variant for the same reset-pin handoff. This check requires an
exact loader digest, the expected flash address and the pin marker.
It does not authorize firmware updates. Never distribute the loader as a
keyboard application or flash a generic loader onto a provisioned device.
The factory UF2 loader staging area overlaps the secondary filesystem.



Keys 1 to 4 jump to the first item in a section. Left/right switch sections
while retaining the row. Up/down step through all 16 entries. Only OK
activates an entry. Returning home retains the previous selection. Press
Back on Home to return to the first Tag entry.

| Key | Section | Entries |
| --- | --- | --- |
| 1 | MioHere T9 | Tag channels, all messages, private chats, signed feeds |
| 2 | Nodes | Heard nodes, contacts, ignored nodes, avatar |
| 3 | Nearby | Discovery, offline map, withdraw area, alerts |
| 4 | Settings | Radio details, advanced, language, key test |

All messages includes private messages. Private chats is a filtered view
of the same history. Reading in either view updates both counters.
Announcement counts are separate. Discovery shows App when controlled by
the connected phone. The radio does not infer the phone's discovery setting.
Run tests/handheld/render.py to inspect both languages in
.build/panel-render/menu.png.

## Controls

Up/down select, OK opens or submits, Back returns, DEL deletes a character.
On the Tag list, star toggles inclusion in discovery, DEL requests confirmation
before removing the shared radio slot. While a phone session is connected,
the phone owns slot allocation and deletion. Existing local conversations remain
usable. Keyboard actions check the displayed Tag before acting on a selected row.
Right on a Tag opens a relative density view of received coarse areas. Left/right
change the display scale (1, 5, 10 or 20 km per cell). The view centres on the
most recently received matching area and uses a dithered intensity scale. It
can switch to a transferred street basemap with hash. At most 64 latest observations are kept in memory
for 15 minutes, including withdrawals to prevent stale reappearance.
The screen sleeps after 60 seconds of inactivity. The wake press is consumed
without triggering the selected action, while radio processing continues. A maximum of four names can be selected.
Discovery starts off after boot. The handset shares only selected names still
present on the radio, in encrypted introductions and interest frames.
Choose the Tags to share with star before enabling Discovery. The keyboard
sends one complete interest list and one identity frame, using the same
four-Tag limit and 40 second interval with 20 percent jitter as the App
default. A queue failure schedules another attempt after 15 seconds.
Stopping Discovery or removing the last shared Tag attempts one empty
interest withdrawal. The radio does not guarantee delivery. An incoming
phone connection stops keyboard discovery without overwriting the phone's
advertisement. After disconnection, enable keyboard discovery explicitly.
The phone has its own discovery control and local ignore list.

Recent on the selected Tag counts distinct matching interest advertisements
heard over the configured observation window (120 seconds by default), excluding this node and locally ignored
nodes. Up to 64 recent snapshots are kept in RAM, including withdrawals.
This is a bounded local observation count, not a channel population limit or
a guarantee that a node is reachable. The direct-message key list and
message history remain independent.

Multi-tap 1 cycles punctuation, 2-9 letters, 0 space, star additional symbols.
Hash cycles lower case, capitals and digits. Left/right move the insertion point.
Wait 750 ms between letters on the same key. Channel messages allow 120 UTF-8 bytes and private messages allow 160, including emoji. Select Language on the home screen
to switch between English and Finnish. In Finnish, key 2 also cycles through
ä and å, and key 6 includes ö. Hash toggles uppercase and numeric entry.
Tag names and hex key entry retain their restricted alphabet. The 6x10 font
shows Latin-1 text. Unsupported scalars display as one question mark per
scalar and the received bytes are retained in the inbox.
The message view uses up/down for history and left/right for more text.
The local ring retains 24 messages in RAM. The home menu shows unread
messages. The viewer displays the phone-synchronized UTC receipt time,
keeps the selected message stable as new items arrive, and resets the
page offset when the selected entry is evicted. The most recent 64
authenticated Tag packet IDs are checked for duplicate delivery. No phone replay is implied.
The 32-entry heard list replaces the least recently heard unselected node
when full. This is a local cache, not a limit on the channel population.
Star on a received channel message opens the sender with that message's Tag
and observed relay count when known. Back restores the same retained item.
Without a unique cached key for the eight-byte ID, only local ignore actions
are available. A matched introduction is a routing hint, not proof that the
channel message was individually signed. Saved contacts are independent.
The heard list uses OK for private composition, right for public key,
DEL for local ignore/unignore. Private delivery means a matching radio ACK.
Routing changes are staged with left/right, reviewed and saved with OK, then checked by readback.
Signed feeds accept eight manually entered Ed25519 signing keys in hex. A raw
signer is not an institution endorsement. Removing one requires confirmation.
Local feed keys, ignored IDs and sharing choices use a separate internal FS file.

Each publisher has four volatile bulletin slots. The home and feed menus
count unread items. OK opens the oldest retained unread item or the newest
read item. Up/down browse the selected publisher. Plain text fits four
lines of 18 characters. Left/right page through mixed emoji text. Reaching
the final page marks the item read. The UTC time is local receipt time.
OK opens the full signer key and Back returns to the item. If a new bulletin
evicts the currently viewed item, the reader returns to the feed list.
Unsubscribing removes that key's retained bulletins. Neither bulletin bodies
nor the sequence high-water mark persist across power loss.

## Avatars and inline emoji

Avatar opens the 1,849-entry emoji selector plus the default ID 0.
Left/right move one entry, up/down move five, star/hash jump between groups,
and digit keys enter an ID directly. OK saves the selection. The next allowed
encrypted identity announcement includes the little-endian 16-bit ID. Selecting
an avatar never enables discovery or adds shared Tags. The radio and phone
maintain separate local preferences for the same node.

Press Up in a channel or direct composer to insert an emoji. Back returns
without changing the draft. Mixed text uses two rows with 16-pixel glyphs.
The viewer pages with left/right. Unsupported characters outside the catalog
and Latin-1 font use a question mark. Monochrome symbols can look identical
when their originals differ by colour. Use the number and localized name
in the picker to distinguish them.

The checked-in font data is generated offline from the App catalog and
[Google Noto Emoji](https://github.com/google/fonts/tree/main/ofl/notoemoji).
Run scripts/build_handheld_avatars.py with the pinned NotoEmoji variable TTF
and the App lib/domain/node_avatar.dart as arguments. The generator requires
freetype-py and uharfbuzz, neither of which is used on the device.

Shared monochrome shapes occupy one glyph slot each. Token offsets are
16-bit and names share a byte-pair dictionary. Name lookup starts at
every eighth record and expands a single name into a caller-owned 64-byte
buffer with a bounded 16-byte stack. Long names use up to three display
lines. For lossless verification add --reference .build/avatar-reference.bin
to the generator command and pass that path to the compiled avatars.cpp
test. It compares every decoded bitmap, English name, Finnish name and
UTF-8 sequence in numeric order. The original unpacked catalog SHA-256 is
05eca307ac979c6a872e1f30699e6fdf379ebf9ce4fb224515ed21562bd7e465.

## Offline publisher grants

On a connected and authorized keyboard T9, open an already subscribed
institution in the App. Choose Copy to T9 for the desired signer. A successful
write adds or renews that signer on the radio. Remove the copy independently
using DEL and OK in Signed feeds. The App still verifies the institution
package and any configured issuer endorsement. The radio verifies the root's
Ed25519 grant at import and on boot, and checks the publisher signature,
identity window, grant window, issue time and sequence on reception.
An owner-provided label is not proof of an issuer endorsement. The device
shows MioHere verification only for a current exact match in its trusted offline directory. Existing bare keys and grants
from another root cannot be silently replaced. Each of eight slots stores a
signer. The replay high-water mark is currently session-local.

Keyboard-only secured owner operation 12 carries the 32-byte institution root,
32-byte signer, two little-endian uint32 grant endpoints, 64-byte grant
signature, two little-endian uint32 identity endpoints, one label length
and 1 to 32 UTF-8 bytes. The identity window and label come from the phone.
The signature binds the root, signer and grant endpoints under the existing
MioHere.publisher.v1 NUL-terminated domain. A six-byte reply echoes the
maintenance header and operation. Only status zero confirms persistence.

## Optional offline institution directory

No issuer is trusted by default. The directory menu is hidden without entries.
A release maintainer can add these two settings under the keyboard environment
in an untracked platformio.local.ini file. Use an independently approved
issuer public key, never a key learned from a downloaded package.

- custom_t9_issuer_public_hex: 64 lowercase hex characters.
- custom_t9_directory: a local folder containing only approved public
  *.miohere-subscription documents. The build Python needs cryptography.

The compiler validates the institution signature, pinned issuer endorsement
and its binding to the canonical identity, and the signing grants. Only
reviewed identity metadata, public keys, grant and validity bounds are
compiled into the immutable catalog. Invalid packages abort the build.
This embedded profile supports up to 16 unique signers, a single matching
endorsement per package, 32 UTF-8 name bytes and a 16 KiB total budget.
The catalog is a snapshot. Replacement or removal of an issuer endorsement
requires a firmware refresh. The App directory remains independent.

In Signed feeds select Offline directory. Up/down selects a signer,
left/right pages the introduction. OK reviews the full name and signer
fingerprint. Confirm again to subscribe. The radio rechecks dates and
the grant signature before saving. In a feed press OK to inspect its key.
Only an exact, currently valid catalog match is labeled MioHere verified.
That label refers to the institution. Signature verified on a bulletin
refers only to the publisher signature. No arbitrary phone-provided label
or bare publisher key is promoted to an issuer endorsement.

For synthetic verification run tests/handheld/directory.py with the App's
scripts/subscription_material.py path and an ignored test output folder.
Build tests/handheld/directory.cpp with firmware/handheld and that folder
on the include path. Never ship a test directory in a release.

## Local alerts and ignored nodes

Press Left on a selected Tag to toggle message sounds and new-node sounds
independently. The Alerts menu controls private messages and verified bulletins.
Message sounds default on, new-node sounds off. Tones use P1.01 with a three
second cooldown. Muting preserves reception and unread counts. Each peer retains
four recent Tag associations in RAM. A first observation after eviction or reboot
can trigger a new-node alert again.

DEL on a heard node opens the reason menu. Choose a preset or enter a local
note of up to 48 UTF-8 bytes. Ignored nodes can be reviewed and unblocked with
confirmation from the home menu even without a recent radio introduction.
Press Left in Ignored nodes to replace the reason without unblocking. A
failed save preserves the previous reason. Ignoring hides retained incoming
messages from that node and clears their unread indicators. Outgoing
messages remain visible. Unblocking shows still-retained history without
replaying alerts. Messages skipped while ignored cannot be recovered.
Reasons and sound preferences are device-local. No reason is sent over the air.
Version 1 settings are verified and migrated when next saved. The checksum
detects accidental damage and does not provide confidentiality.

## Bring-up and limits

The V1.0 schematic shows I2C on P0.13/14, keypad reset P0.19, interrupt
P0.20, matrix rows 0/1/2/4 and columns 0/1/2. Direct active-low controls are
P0.28/04/30/31/26/09/21 (up/down/left/right/OK/USER/DEL).
The USER to Back mapping requires P0.09 to be usable as GPIO. The panel
reads NFCPINS at startup. When protected as NFC it skips GPIO configuration
and polling for that pin, so it cannot block the other keys. No UICR writes
are requested by the panel. Tap DEL to delete on release. Hold DEL for
800 ms to go back without first deleting. The fallback works in either mode.

Open Key test from Home to see the last input, distinct physical key count,
matrix availability and Back pin mode. Exercise Up, Left, OK, Right, Back,
Down, DEL, digits 1 through 9, star, zero and hash. Dots are untested keys.
Repeated inputs do not increase the count. The fallback never counts as a
physical Back press. Expect 18/19 when NFC prevents the physical Back input.
Hold DEL to exit. The diagnostic does not execute normal menu actions.

The V1.0 board assembly places the switched accessory supply at the upper
side-key position (S3 on the enclosure), the power controller button at S2,
and the hardware slide switch at SW1. Neither side button has a separate
MCU key signal on that revision. Keep these hardware controls out of the
software key test. Check physical alignment on the actual build. The display
connector does not identify the controller. The default is a 128x64 SSD1306,
with T9_OLED_SH1106 for an SH1106. Check 0x3c/0x3d and orientation on hardware.
See the [TI keypad event table](https://www.ti.com/lit/ds/symlink/tca8418.pdf).

## Read-only USB bring-up

After confirming the board and its CDC port, run
`python tools/t9_keyboard_status.py --port COM8 --watch 30` using pyserial.
Replace COM8 with the confirmed port. The tool sends only the ASCII byte K
at 115200 baud. It does not scan other ports, set the clock, provision,
reset, enter DFU, change Bluetooth ownership or submit network requests.
Do not run concurrently with the provisioning tool or serial monitor.

The MKEY line reports the firmware target and version, compiled display
driver, OLED address (60 or 61 decimal, zero if unavailable), keypad
availability, Back pin mode, settings load and phone time status. The
distinct key count is reported only in the Key test page. No key sequence,
Node ID, hardware UID, contact, Tag, credential or message is returned.
These fields are software observations, not physical board identification,
screen image verification or a signature. A missing reply does not establish
a specific model. Do not use it to select an image automatically.

## Time authority

The keyboard target reads time from the paired owner's BLE clock command.
A cold boot has no phone anchor. GPS, automatic RTC probing and historical
contact dates do not initialize the business clock. USB maintenance time
can still support provisioning, but cannot on its own open business traffic.
After a phone sync, authorization, V2 timestamps and the keyboard UI use
the same UTC anchor. A further owner sync can correct time in either
direction. Radio details > Authorization shows UTC and time since sync.

The main loop extends raw 32-bit scheduler ticks at 1024 Hz before converting
to seconds or milliseconds. This handles repeated tick wraps provided the
loop runs at least once in each 48.5-day period. Sleep and UI deadlines use
elapsed ticks and do not jump on phone clock correction. A UTC overflow
requires a new sync. Test tests/handheld/clock.cpp with a C++17 compiler
and firmware/handheld on the include path. Drift during long disconnected
operation still depends on the physical oscillator.

Initial clock synchronization and a valid issuance remain required after cold boot.
After synchronization the phone may disconnect. No guessed date is used.
GPS does not set the clock. Verification of issuer endorsements outside the built-in directory
and independent recovery workflows
remain under development. Network services and current provisioning remain on
the companion path. The handset does not replace phone-owned slots during a connection. Do not deploy before coexistence,
keyboard, display, RF, reboot persistence and power tests on physical hardware.

## Report a channel message through the phone

On a received Tag message press star, then hash on the sender page. Connect
the paired phone and confirm with OK on the radio. Within 60 seconds use
Device > Review a T9 report in a configured MioHere App. Only one message
body, sender node and receipt time are copied to the phone. No Tag, contact
label, history or private message is included. Select a reason on the phone
and review the exact submission. Only the final confirmation submits it.
The policy check requires a network connection. There is no background upload.

The owner-only operation F0 4D 48 01 0D has no request body. Response status
1 after this header means unavailable. Status 0 adds eight node bytes, four
little-endian UTC seconds, a byte length and 1 to 120 UTF-8 bytes. A read
consumes consent even if BLE delivery fails. Back, sleep, link loss, expired
authorization, message eviction and timeout invalidate the pending selection.
The device keeps only a volatile reference into its inbox. The phone must
request explicitly and validate its connection generation and frame length.
Compile tests/handheld/report.cpp and pass an optional output path to write
the synthetic vector for the App test via --dart-define=T9_REPORT_VECTOR=PATH.

## Keyboard-only storage commits

The local options record uses InternalFS at 0xED000 (28 KiB). The existing
channel table uses ExtraFS at 0xD4000 (100 KiB). Neither region includes
the issuance area [0xCC000, 0xD4000). A write first replaces a stale
temporary file and checks that the new file opens empty. After closing,
the implementation reopens it and checks its length and every byte before
renaming it over the live file. Channel changes restore the previous RAM
slot on failure. Withdrawal of local discovery consent is saved first,
including on paired phone slot replacement. If the channel write then fails,
the previous channel remains available with discovery consent withdrawn.
No cross-filesystem atomicity is assumed.

For tests/handheld/checked_file.cpp compile lfs.c and lfs_util.c as C from
the pinned Adafruit_LittleFS/src/littlefs folder and link the objects into
the C++17 test. Include that folder, firmware/handheld, firmware/common and
firmware/issuance/include. The test remounts snapshots after logical block
operations and exercises failed rename and full storage. It does not emulate
the physical page cache, partial hardware writes or actual BLE bond records.
Verify power loss, reboot and bond survival on the board before release.

## OLED rendering checks

The portable OledRenderer draws to a caller-provided U8g2 framebuffer.
The board adapter handles discovery, power, input and I2C presentation.
Incoming messages use a left outline and outgoing messages a right inverted
box. Plain text wraps at word boundaries when possible. Long unbroken
strings wrap at 20 glyphs. A successful final-page paint clears unread
state. For mixed text the same 120-pixel content width is used for
pagination and drawing.

After a keyboard build, run python tests/handheld/render.py with clang,
clang++ and Pillow available. It links the actual U8g2 raster routines
and 6x10 font from PlatformIO, checks static translation widths and bubble
alignment and writes twelve example frames to .build/panel-render/gallery.png.
These are host-rendered sample states. They cannot validate the physical
screen, controller, I2C cable, panel orientation or keypad wiring.

## Controller workflow test

Run python tests/handheld/controller.py after a keyboard PlatformIO build.
It compiles unmodified copies of the production controller, radio actions,
settings adapter, input and avatar library with the V2 codec. The only files
on the host test include path are temporary stand-ins for hardware and
external services. The test drives tick through key events, checks all Home
entries, decodes sent frames and injects independently encoded peer events.
It checks that an incoming message cannot redirect a reply or report, that
a phone slot change cannot redirect deletion, and that Back returns from
alerts, heat and a cancelled removal to the same Tag by name.

Hardware inputs, OLED, time source, authorization state, native private
transport, USB, BLE and physical storage are simulated in this test. Use
the separate storage, rendering, grant and dispatch tests for those code
paths and verify on the actual board before release.

## Panel fault handling

Keyboard builds alone compile a private copy of the pinned nRF52 Wire
master with a 15 ms deadline per transfer. A timeout resets the controller
and reports a failed read or write. The panel checks OLED acknowledgements
during updates and probes the display before acting on a key. After startup,
wake or rediscovery, actions require a completed redraw and 50 ms without
held navigation buttons or pending matrix events. If display communication
fails, the local UI returns to Home, discards its draft and cancels pending
GPS and report selections. A failed paint does not consume unread flags.

Run python tests/handheld/wire_timeout.py after building the keyboard
target to exercise the generated master methods against stalled register
events. The test needs clang++. Acknowledgements cannot establish that
pixels are visible. Check controller selection, physical keys, FIFO recovery,
unplugged panel, stuck bus, wake and concurrent radio reception on hardware.

## Advanced settings

The Advanced menu separates shared Routing, local Discovery timing and
read-only Radio activity. Up/down selects a field. Left/right changes
the value. Star/hash use larger routing steps. Zero stages the defaults
for the current section only. OK opens review. Confirm with OK again to
save or press Back to return without committing. If the live routing
values changed since opening the editor, saving is refused. OK reloads
the current values. The routing summary uses RX for receive delay, F for
flood delay and D for direct delay. These are dimensionless factors.

Local discovery allows intervals of 40, 60, 120 and 300 seconds with
20 percent jitter. Recent observations cover 2, 5 or 10 minutes. These
settings are not copied to the phone. The v6 options record migrates
v1 through v5 to 40 seconds and two minutes. Radio activity shows sent
and received flood/direct counts, airtime and remaining transmit budget
in milliseconds, and uptime in seconds. Air parameters cannot be edited.

## Radio details

Use Left/Right or Up/Down to cycle through the summary, authorization and
Bluetooth screens. OK advances and Back returns home. The summary shows
firmware, short node ID, estimated battery percentage and millivolts.
Only the state and time-known flag from the existing authorization status
are interpreted for display. Material faults require recovery or support.
A validity failure may be before or after the allowed window, so check
phone time first. The screen cannot renew a grant or restore keys itself.

Bluetooth advertising with a stored owner means reconnect. Pairing open
requires a usable bond store, no owner, an active pairing window, active
advertising and no link in progress. The display reads the same policy
as the BLE transport. It does not initiate unpairing or change permissions.
Use the paired phone to reconnect. Physical RST clears pairing on devices
with the supported reset path. Verify this on the keyboard board before use.
Build tests/handheld/status.cpp with C++17 and include paths
firmware/handheld and firmware/issuance/include for status mapping tests.

## One-shot coarse area

With a valid issued radio and synchronized clock, disconnect the phone,
mark a Tag with star and enable Discovery. Open its map with Right, press
OK and choose 1, 5 (default), 10 or 20 km using Left/Right. These values
describe nominal cell sizes, not guaranteed distances from a cell centre.
OK starts GPS acquisition for at most two minutes. A valid GPGGA or GNGGA
fix is quantized immediately and powers down the receiver. Only an additional
OK within one minute queues one cell for that Tag. Back cancels. No automatic
renewal, raw coordinates on the radio link, persistent fix or GPS clock update.
A phone connection or loss of authorization cancels the operation.

Withdraw area on Home queues a radio-wide withdrawal without GPS, independent
of current discovery settings. It applies to the same identity's previous
area across Tags. Delivery is best effort and the phone can later contribute
again if enabled. T9 orders updates by authenticated packet time before
sequence and prioritizes withdrawal on same-second conflicts. Received cells
expire locally after 15 minutes. This cannot erase copies retained elsewhere.

Board assumptions pending physical validation: P1.02 high enables Q5/Q3,
U3 TXD feeds P0.15 and the receiver emits NMEA at 9600 baud. Check UART
polarity, power-down current, cold start, cancellation, RF delivery and
withdrawal on hardware before release. Compile tests/handheld/area.cpp with
C++17 and firmware/handheld on the include path for the parser and grid tests.

## TMAP offline sheet

Connect the authorized keyboard radio. In the App, open a local TMAP
package, pan to the desired area and select Map tools > Copy area to T9.
Zoom 14 or closer uses street detail. Lower zooms use the regional view.
Review the transfer before confirming. The saved region discloses the chosen
map area to the paired radio. It includes no phone markers, device fixes,
messages or heat observations. Four adjacent TMAP tiles around the nearest
tile corner become a 256 by 256 monochrome sheet with at most 32 named
places. Tile colors are optimized for the Helsinki package. This is an
orientation aid with limited coverage, not a street navigation system.

After disconnecting, open Offline map. Arrows pan. OK and star select the
next and previous place. DEL then OK removes the sheet. From a Tag's heat
view, hash opens the sheet with the Tag's locally received coarse areas.
Only observations within the sheet and viewport appear. The map is held
in RAM until power off or replacement. Source imagery and places for the
bundled Helsinki map © OpenStreetMap contributors, ODbL 1.0.
See https://www.openstreetmap.org/copyright and the App's assets/maps/NOTICE.txt.

Keyboard-only owner operation 14 carries a little-endian uint16 offset,
a final flag and 1 to 160 bytes. A successful reply echoes the next offset.
Disconnection, changing BLE session or 15 seconds idle invalidates partial
data. The previous sheet remains visible until the new one passes size,
bounds, name and truncated SHA-256 checks. The digest is for integrity,
not source authentication. Headers encode scale 1 or 2 (z12 or z14),
two uint16 top-left tile indices and one POI count. The bitmap is LSB
first, followed by 24-byte POIs (pixel x/y and a zero-terminated 22-byte
name buffer) and the first 16 digest bytes. Maximum size 8982 bytes.

## Tag reading

The Tag menu shows per-channel unread counts. OK opens the oldest unread
message, or the latest retained message when all have been read. Up moves
towards newer messages and Down towards older ones, wrapping within that
Tag. Left/right page through text. OK composes even in an empty channel.
Back cancels composition and returns to the channel. Sending selects the
queued item without marking other messages read. Private conversations
never enter this view, even when their discovery context matches the Tag.
Selection follows a message serial, not its ring index. Eviction returns
the reader to the Tag list. The same 24 RAM slots serve all readers.

## Nodes on a Tag

Press hash in the Tag reader, including an empty channel, or on a channel
item in All messages. Star still opens the sender of one received message.
The channel view lists only locally heard introductions carrying that Tag
and a public key. It omits ignored nodes. This is a local discovery history,
not a participant roster or an online indicator. The separate Recent
counter measures short-lived interest advertisements and can differ.

Up/down selects a node. Right shows its full public key, Left edits its
local contact label, OK starts a private message and DEL opens the ignore
flow. The Tag you opened supplies the initial private chat context even
when the node advertised several interests. A full public key pins the
selection during updates. Back restores the retained message and page.
If that message has rolled out of the inbox, the radio reports its expiry.

## Standalone direct reception

Only the keyboard build compiles KeyboardBase.cpp instead of BaseChatMesh.cpp.
Native contacts have priority in the existing bounded MeshCore peer search.
Unused candidate slots can also match full public keys in saved labels and
recent Tag introductions. The sender hint only narrows the candidate list.
MeshCore still performs its native authentication before dispatch. Temporary
candidates are limited to plain direct messages, never inserted into the
phone contact database or forwarded to the phone as ambiguous prefixes.
Both sides must know each other's public keys. With discovery disabled, a
peer without the key may be unable to receive a first message.

A synchronized, authorized T9 can accept a private message locally without
a phone lease. Locally ignored senders are not admitted by the standalone
path. An independently active phone retains its own acceptance policy.
Local ACKs return the matched full-key contact to MeshCore for normal
timeout and retransmission handling. Ambiguous pending local ACKs do not
mark multiple conversations delivered. Run tests/handheld/direct_dispatch.py
with the generated MeshCore root after building to exercise the generated
receive branches. This does not replace two-radio testing.

## Private chats

Chats groups the private items in the same 24-message ring by full public key.
Up/down selects a conversation. Left edits its local label, Right inspects
the key and OK opens the messages. Up/down then browses that peer only,
left/right pages the body, OK replies and Back returns to the list.
Opening the list does not mark messages read. Messages still shows all traffic.
The optional Tag is local discovery context carried forward while the thread
remains in memory. It is not a routing claim or a field in private packets.
A newly arrived message does not redirect a selected reply. If the selected
message rolls out of memory the reader returns to the list. No chat history
is written to flash.

## Local contacts

In Heard nodes press Left to save a label, then OK to confirm. Contacts
stores up to 16 full public keys with one owner label each (16 UTF-8 bytes).
The list is local and independent of discovery. Choose a saved contact
and use Right to inspect its public key, Left to rename, DEL then OK to
remove, or OK to compose a private message. A saved contact does not imply
reachability. Removing it does not unblock a node or clear message history.
Settings v5 reads v1 through v4 with an empty contact list. No label is
copied into the mesh contact name, advertising packet or outgoing text.

## Verification

Run the complete host suite from the prepared firmware checkout with
Python 3.12+, clang/clang++, Pillow, cryptography, PlatformIO and a Flutter
checkout with dependencies installed. Supply an independently saved Card
firmware.zip outside .pio/build and the same SOURCE_DATE_EPOCH used to
build it. The matching keyboard App checkout defaults to ../mio-here-app.

```sh
python tests/handheld/acceptance.py --baseline /path/to/card-before.zip --epoch 1796676773 --app ../mio-here-app
```

Use --flutter to specify the Flutter executable if needed. Fetch the App's
Git LFS assets first. The suite checks the Helsinki TMAP checksum, uses the
App's native reader to export two real map regions, and passes the Dart
outputs through the keyboard map decoder. It also tests signed publisher
grants from the App, a selected report in the other direction, and all
three generated OTA packages. Test material stays in ignored temporary
directories. Per-run logs and the host-pass.json report are under
.build/keyboard-check-*. Inspect the listed skips, working tree state and
application hashes. This suite does not flash hardware, deploy services,
or perform the physical acceptance checks.


Compile each of tests/handheld/input.cpp and tests/handheld/avatars.cpp
with firmware/handheld/Input.cpp and firmware/handheld/Avatars.cpp using
C++17 and include directories firmware/handheld and firmware/common. Compile tests/handheld/storage.cpp with
firmware/issuance/src/security/sha256_hmac.cpp and both firmware/handheld
and firmware/issuance/include plus firmware/common on the include path. The test
checks input timing, rollover, matrix numbering, bounds, consent, mute policy,
feed framing and ACK state. Its injected feed verifier tests dispatch only.
For Card regression, save a clean baseline firmware.zip, rebuild with identical
SOURCE_DATE_EPOCH, then run `python tests/handheld/card_isolation.py BASELINE.zip`.
The check compares the complete application bytes and verifies target markers.
Never compare ZIP container timestamps as application content.
