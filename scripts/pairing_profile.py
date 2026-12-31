"""Build pairing overlays without changing the pinned framework sources."""
from pathlib import Path

RUNTIME = r'''
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
#include <utility/bonding.h>
#include "MioHerePairingPolicy.h"
#include "MioHereStatusLed.h"
#include "MioHereForegroundLease.h"
#include "MioHereIssuance.h"
static MioHereForegroundLease miohere_foreground;
#include <SHA256.h>
static MioHerePairingPolicy miohere_pairing;
static bool miohere_bond_store_ok = false;
static uint32_t miohere_loader_pin = 0;
static uint32_t miohere_entry_reset = 0, miohere_early_reset = 0, miohere_cached_reset = 0;
__attribute__((constructor(101))) static void miohere_capture_reset_early() {
  miohere_loader_pin = NRF_TIMER2->CC[2];
  NRF_TIMER2->CC[2] = 0;
  miohere_entry_reset = NRF_TIMER2->CC[1];
  NRF_TIMER2->CC[1] = 0;
  miohere_early_reset = NRF_POWER->RESETREAS;
}
static uint32_t miohere_connect_started = 0;
static bool miohere_unpair_pending=false;
static uint32_t miohere_unpair_started=0;
static inline void miohere_pair_trace(const char* phase) {
#if defined(MIOHERE_PAIRING_TRACE)
  if(Serial) Serial.printf("MUNPAIR phase=%s irq=%lu stack_words=%lu up=%lu\n",phase,
      (unsigned long)__get_IPSR(),(unsigned long)uxTaskGetStackHighWaterMark(nullptr),(unsigned long)millis());
#else
  (void)phase;
#endif
}
static int miohere_bond_state() {
  using namespace Adafruit_LittleFS_Namespace;
  File dir(BOND_DIR_PRPH, FILE_O_READ, InternalFS);
  if (!dir || !dir.isDirectory()) return -1;
  File file(InternalFS);
  bool found = false;
  while ((file = dir.openNextFile(FILE_O_READ))) {
    if (!file.isDirectory()) found = true;
    file.close(); if (found) break;
  }
  dir.close(); return found ? 1 : 0;
}
extern "C" bool miohere_ble_pairing_allowed(uint16_t handle) {
  return miohere_bond_store_ok && miohere_pairing.request(handle, millis());
}
static bool miohere_factory_pin_reset() {
  // Compatibility only for the measured factory loader. Other loaders use
  // native RESETREAS; never infer physical reset merely from a warm boot.
  if (miohere_loader_pin != 1 || NRF_UICR->NRFFW[0] != 0xf4000) return false;
  const uint32_t mbr = *(volatile uint32_t*)0xff8;
  if (mbr != 0xffffffff && mbr != 0xf4000) return false;
  const uint8_t expected[32] = {
    0xc1,0xb9,0xd9,0x88,0x55,0xb7,0xa7,0x00,0x7e,0x3d,0x01,0x74,0xe0,0x9c,0x06,0xc6,
    0xb1,0x4c,0x1a,0x40,0xba,0x10,0x35,0x0b,0xfc,0x35,0x2b,0x16,0x3d,0x44,0xc6,0x1f};
  uint8_t digest[32]; SHA256 hash;
  hash.reset(); hash.update((const void*)0xf4000,0xa000); hash.finalize(digest,sizeof(digest));
#if defined(MIOHERE_T9_KEYBOARD)
  // Same reset handoff, with the keyboard OLED branding resources installed.
  static const uint8_t keyboard_display[32] = {
    0x0f,0x51,0x51,0xaa,0x02,0x87,0x8a,0x38,0x06,0x3e,0x1a,0x2e,0xba,0xf3,0xf8,0xf6,
    0x90,0xc0,0x2e,0xa3,0x09,0xe1,0x63,0x33,0xbe,0x7f,0x89,0x55,0xb1,0xda,0x97,0x0b};
  if (memcmp(digest,keyboard_display,sizeof(digest)) == 0) return true;
#endif
  return memcmp(digest,expected,sizeof(digest)) == 0;
}
static void miohere_pairing_begin() {
  miohere_issuance_begin();
  miohere_cached_reset = readResetReason();
  const uint32_t reason = miohere_entry_reset | miohere_cached_reset;
  const bool physical = MioHerePairingPolicy::physicalReset(reason) || miohere_factory_pin_reset();
  if (physical) Bluefruit.Periph.clearBonds();
  const int bonds = miohere_bond_state();
  miohere_bond_store_ok = bonds >= 0 && (!physical || bonds == 0);
  miohere_pairing.begin(bonds > 0, millis());
  if (Serial) Serial.printf("MioHere BLE: reset=0x%08lx pin=%u bonds=%d store=%u pair=%u\n",
    (unsigned long)reason, physical, bonds, miohere_bond_store_ok,
    miohere_bond_store_ok && miohere_pairing.window(millis()));
}
'''


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Pinned pairing anchor missing/ambiguous: ' + old[:70])
    return text.replace(old, new, 1)


def security_overlay(source):
    text = source.read_text(encoding='utf-8')
    declaration = '\nextern "C" bool miohere_ble_pairing_allowed(uint16_t handle);\n'
    text = replace_once(text, '#include "bluefruit.h"', '#include "bluefruit.h"' + declaration)
    anchor = '      ble_gap_sec_params_t const* peer = &evt->evt.gap_evt.params.sec_params_request.peer_params;'
    guard = '''
      if (conn->getRole() == BLE_GAP_ROLE_PERIPH &&
          (!peer->bond || !miohere_ble_pairing_allowed(conn_hdl))) {
        sd_ble_gap_sec_params_reply(conn_hdl, BLE_GAP_SEC_STATUS_PAIRING_NOT_SUPP, NULL, NULL);
        return;
      }
'''
    return '// MioHere pairing-request gate overlay.\n' + replace_once(text, anchor, anchor + guard)


def serial_overlay(source):
    text = source.read_text(encoding='utf-8')
    text = replace_once(text, 'static SerialBLEInterface* instance = nullptr;', RUNTIME + '''
static SerialBLEInterface* instance = nullptr;
extern "C" bool miohere_companion_accepting() {
  return instance && instance->isConnected() && miohere_foreground.active(millis()) && miohere_issuance_ready();
}
extern "C" bool miohere_delivery_pending() { return miohere_foreground.pendingDelivery(); }
extern "C" bool miohere_delivery_event_mode() { return miohere_foreground.eventMode(); }
extern "C" bool miohere_delivery_begin() {
  return miohere_companion_accepting() && miohere_foreground.beginDelivery(millis());
}
extern "C" bool miohere_delivery_readable() {
  return miohere_companion_accepting() && miohere_foreground.readable(millis());
}
extern "C" void miohere_delivery_drained() { miohere_foreground.drained(); }
''')
    text = replace_once(text, '    instance->_conn_handle = connection_handle;', '''    instance->_conn_handle = connection_handle;
    miohere_connect_started = millis();
    miohere_foreground.stop();
    if (!miohere_bond_store_ok || (!miohere_pairing.owner() && !miohere_pairing.window(millis()))) {
      instance->disconnect(); return;
    }
    if (miohere_pairing.owner()) {
      BLEConnection* conn = Bluefruit.Connection(connection_handle);
      bond_keys_t keys;
      if (!conn || !conn->loadBondKey(&keys)) { instance->disconnect(); return; }
    }''')
    text = replace_once(text, '      instance->_conn_handle = BLE_CONN_HANDLE_INVALID;', '''      miohere_foreground.stop();
      miohere_pairing.disconnect(connection_handle);
      miohere_pair_trace("callback_cancel_begin");
      miohere_recovery_cancel();
      miohere_pair_trace("callback_cancel_end");
      instance->_conn_handle = BLE_CONN_HANDLE_INVALID;''')
    text = replace_once(text, '      instance->_isDeviceConnected = true;', '''      if (miohere_pairing.pending(connection_handle)) return;
      BLEConnection* secure = Bluefruit.Connection(connection_handle);
      bond_keys_t keys;
      if (!miohere_bond_store_ok || !miohere_pairing.owner() || !secure ||
          !secure->secured() || !secure->loadBondKey(&keys)) {
        instance->disconnect(); return;
      }
      instance->_isDeviceConnected = true;''')
    text = replace_once(text, '        BLE_DEBUG_PRINTLN("SerialBLEInterface: pairing successful");', '''        BLEConnection* conn = Bluefruit.Connection(connection_handle);
        bond_keys_t keys;
        const bool stored = conn && conn->loadBondKey(&keys);
        if (!miohere_pairing.complete(connection_handle, true, stored, millis())) {
          if (conn) conn->removeBondKey();
          instance->disconnect(); return;
        }
        SerialBLEInterface::onSecured(connection_handle);
        BLE_DEBUG_PRINTLN("SerialBLEInterface: pairing successful");''')
    text = replace_once(text, '        BLE_DEBUG_PRINTLN("SerialBLEInterface: pairing failed, disconnecting");', '''        miohere_pairing.complete(connection_handle, false, false, millis());
        BLE_DEBUG_PRINTLN("SerialBLEInterface: pairing failed, disconnecting");''')
    text = replace_once(text, '  char charpin[20];\n  snprintf(charpin, sizeof(charpin), "%lu", (unsigned long)pin_code);', '  (void)pin_code; // Legacy API argument is not a pairing credential.')
    text = replace_once(text, '  Bluefruit.begin();', '  Bluefruit.begin();\n  miohere_pairing_begin();')
    text = replace_once(text, '  Bluefruit.Security.setMITM(true);\n  Bluefruit.Security.setPIN(charpin);\n  Bluefruit.Security.setIOCaps(true, false, false);\n  Bluefruit.Security.setPairPasskeyCallback(onPairingPasskey);', '''  // Just Works; services still require encrypted, bonded connections.
  Bluefruit.Security.setMITM(false);
  Bluefruit.Security.setIOCaps(false, false, false);''')
    text = text.replace('SECMODE_ENC_WITH_MITM', 'SECMODE_ENC_NO_MITM')
    text = replace_once(text, '  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);', '  Bluefruit.autoConnLed(false);\n  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);')
    text = replace_once(text, 'size_t SerialBLEInterface::checkRecvFrame(uint8_t dest[]) {', r'''size_t SerialBLEInterface::checkRecvFrame(uint8_t dest[]) {
#if !defined(ENABLE_USB_INTERFACE)
  while (Serial && Serial.available()) {
    const int diagnostic = Serial.read();
    if (miohere_issuance_usb_byte(static_cast<uint8_t>(diagnostic))) continue;
    if (diagnostic == '?') {
    Serial.printf("MPAIR loaderpin=%08lx entry=%08lx early=%08lx cached=%08lx live=%08lx files=%d store=%u owner=%u window=%u up=%lu\n",
      (unsigned long)miohere_loader_pin, (unsigned long)miohere_entry_reset, (unsigned long)miohere_early_reset, (unsigned long)miohere_cached_reset,
      (unsigned long)NRF_POWER->RESETREAS, miohere_bond_state(), miohere_bond_store_ok,
      miohere_pairing.owner(), miohere_pairing.window(millis()), (unsigned long)millis());
    } else if (diagnostic == 'F') {
      Serial.printf("MFRONT accepting=%u lease=%u connected=%u up=%lu\n", miohere_companion_accepting(), miohere_foreground.active(millis()), isConnected(), (unsigned long)millis());
    } else if (diagnostic == 'L') {
#ifdef LED_CONN
      Serial.printf("MLED advertising=%u connected=%u pin=%u up=%lu\n", Bluefruit.Advertising.isRunning(), _conn_handle != BLE_CONN_HANDLE_INVALID, digitalRead(LED_CONN), (unsigned long)millis());
#endif
    } else if (diagnostic == 'U') {
      Serial.printf("MBOOT rst0=%08lx rst1=%08lx uicrbl=%08lx mbrbl=%08lx gp0=%02lx gp1=%02lx ver=%08lx\n",
        (unsigned long)NRF_UICR->PSELRESET[0],(unsigned long)NRF_UICR->PSELRESET[1],
        (unsigned long)NRF_UICR->NRFFW[0],(unsigned long)*(volatile uint32_t*)0xff8,
        (unsigned long)NRF_POWER->GPREGRET,(unsigned long)NRF_POWER->GPREGRET2,(unsigned long)bootloaderVersion);
    } else if (diagnostic == 'B') {
      const uint32_t a=NRF_UICR->NRFFW[0],b=*(volatile uint32_t*)0xff8;
      const uint32_t start=(b>=0xe0000 && b<=0xfc000 && !(b%4096))?b:a;
      if(start>=0xe0000 && start<=0xfc000 && !(start%4096) &&
          (!(a>=0xe0000 && a<=0xfc000 && !(a%4096)) || a==start)) {
        const uint32_t bytes=0xfe000-start; // exclude MBR/settings and all application/bond storage
        Serial.printf("BLDR %08lx %08lx\n",(unsigned long)start,(unsigned long)bytes);
        Serial.write((const uint8_t*)start,bytes);
      } else Serial.println("BLDR invalid");
    }
  }
#endif
  if (_conn_handle!=BLE_CONN_HANDLE_INVALID && miohere_foreground.expired(millis())) {
    miohere_foreground.stop();
    _isDeviceConnected=false;clearBuffers();disconnect();
  }
  if (miohere_unpair_pending && (uint32_t(millis()-miohere_unpair_started)>=300 || _conn_handle==BLE_CONN_HANDLE_INVALID)) {
    miohere_pair_trace("finish_begin");
    miohere_unpair_pending=false;
    miohere_pairing.begin(false,millis());
    _isDeviceConnected=false;clearBuffers();
    miohere_pair_trace("buffers_cleared");
    disconnect();
    miohere_pair_trace("disconnect_requested");
  }
  if (_conn_handle != BLE_CONN_HANDLE_INVALID && !isConnected() &&
      (miohere_pairing.expired(millis()) || (!miohere_pairing.pending(_conn_handle) && uint32_t(millis()-miohere_connect_started)>15000))) {
    miohere_pairing.disconnect(_conn_handle); disconnect();
  }
#ifdef LED_CONN
  if (miohereStatusLedOn(millis(), _isEnabled, Bluefruit.Advertising.isRunning(), _conn_handle != BLE_CONN_HANDLE_INVALID, miohere_issuance_requires_recovery())) ledOn(LED_CONN);
  else ledOff(LED_CONN);
#endif''')
    text = replace_once(text, '    shiftRecvQueueLeft();\n    return len;', r'''    shiftRecvQueueLeft();
    if (len>=5 && dest[0]==0xf0 && dest[1]=='M' && dest[2]=='H' && dest[3]==1) {
      if (!isConnected() || !miohere_pairing.owner()) return 0;
      if (dest[4]==10 || dest[4]==11) return len; // typed MyMesh business configuration
      uint8_t reply[208]={0xf0,'M','H',1,dest[4],0};
      size_t bytes=6;
      if (dest[4]==1 && len==5) {
        memcpy(reply+6,&miohere_entry_reset,4);memcpy(reply+10,&miohere_cached_reset,4);
        reply[14]=miohere_bond_state()+1;reply[15]=miohere_pairing.window(millis());reply[16]=miohere_pairing.owner();
        bytes=17;
      } else if (dest[4]==2 && len==6 && dest[5]==0xa5) {
        miohere_pair_trace("clear_bonds_begin");
        Bluefruit.Periph.clearBonds();
        miohere_pair_trace("clear_bonds_end");
        if (miohere_bond_state()!=0) reply[5]=1;
        else {miohere_unpair_pending=true;miohere_unpair_started=millis();}
      } else if (dest[4]==3 && len==6 && dest[5]<=2) {
        miohere_foreground.select(dest[5],millis());
      } else if (dest[4]==4 && len==5) {
        bytes=6+miohere_issuance_status(reply+6,sizeof(reply)-6);
      } else if (dest[4]==5 && len==5) {
        const auto size=miohere_recovery_request(reply+6,sizeof(reply)-6);
        if(size)bytes=6+size;else reply[5]=1;
      } else if (dest[4]==6 && len==39) {
        const size_t size=size_t(dest[5])|(size_t(dest[6])<<8);
        if(!miohere_recovery_upload_begin(size,dest+7))reply[5]=1;
      } else if (dest[4]==7 && len>7 && len<=187) {
        const size_t offset=size_t(dest[5])|(size_t(dest[6])<<8);
        if(!miohere_recovery_upload_chunk(offset,dest+7,len-7))reply[5]=1;
      } else if (dest[4]==9 && len==6 && dest[5]==0xa5) {
        // Signature validation and flash readback can exceed the 6s business
        // lease. Suspend it while this secured-owner maintenance blocks the
        // loop; renew only a previously live lease before delivering the reply.
        const bool restore_lease=miohere_foreground.active(millis());
        const uint8_t restore_mode=miohere_foreground.mode();
        miohere_foreground.stop();
        const bool restored=miohere_recovery_commit();
        if(restore_lease)miohere_foreground.select(restore_mode,millis());
        if(!restored)reply[5]=1;
      } else if (dest[4]==8 && len==53) {
        const auto size=miohere_recovery_enroll(dest+5,dest+37,reply+6,sizeof(reply)-6);
        if(size)bytes=6+size;else reply[5]=1;
      } else reply[5]=2;
      writeFrame(reply,bytes);
      if(dest[4]==2) miohere_pair_trace(reply[5]==0?"ack_queued":"ack_failed");
      return 0;
    }
    return len;''')
    return '// MioHere reset-pairing overlay.\n' + text


def startup_overlay(source):
    text=source.read_text(encoding='utf-8')
    # Read-only probe of the factory loader main-frame PINRESET slot before
    # the application stack fill overwrites it. No policy depends on this yet.
    text=replace_once(text, 'Reset_Handler:', r"""Reset_Handler:
    ldr r0, =0x2003FFAC
    ldr r1, [r0]
    ldr r0, =0x4000A548
    str r1, [r0]
""")
    # TIMER2 CC0 is already the bootloader version handoff. CC1 is used only
    # between reset entry and constructor(101), then immediately released.
    anchor='/* Execute SystemInit function. */\n    bl SystemInit'
    replacement=r"""/* MioHere: capture reset cause before SystemInit/newlib can clear it. */
    ldr r0, =0x40000400
    ldr r1, [r0]
    ldr r0, =0x4000A544
    str r1, [r0]
/* Execute SystemInit function. */
    bl SystemInit"""
    return replace_once(text,anchor,replacement)

def main_task_overlay(source):
    text=source.read_text(encoding='utf-8')
    # Ed25519 verification + typed install/readback is deeper than the original
    # radio-only call chain. Keep this change scoped to our generated framework.
    return replace_once(text, '#define LOOP_STACK_SZ       (256*4)',
                        '#define LOOP_STACK_SZ       (256*8) // MioHere issuance: 8 KiB task stack')


def install(env, root, upstream):
    root = Path(root)
    output = root / '.build/miohere-pairing' / env.subst('$PIOENV')
    output.mkdir(parents=True, exist_ok=True)
    framework = root / Path(env.subst(env.GetProjectOption('custom_pairing_framework')))
    security = framework / 'libraries/Bluefruit52Lib/src/BLESecurity.cpp'
    serial = Path(upstream) / 'src/helpers/nrf52/SerialBLEInterface.cpp'
    startup = framework / 'cores/nRF5/linker/gcc_startup_nrf52840.S'
    main_task = framework / 'cores/nRF5/main.cpp'
    replacements = {security.resolve(): output / 'BLESecurity.cpp', serial.resolve(): output / 'SerialBLEInterface.cpp', startup.resolve(): output / 'gcc_startup_nrf52840.S', main_task.resolve(): output / 'main.cpp'}
    for source, content in [(security, security_overlay(security)), (serial, serial_overlay(serial)), (startup,startup_overlay(startup)), (main_task,main_task_overlay(main_task))]:
        target = replacements[source.resolve()]
        if not target.exists() or target.read_text(encoding='utf-8') != content:
            target.write_text(content, encoding='utf-8')
    env.Append(CPPPATH=[str(root / 'firmware/common'), str(serial.parent)])

    def middleware(buildenv, node):
        source = Path(node.srcnode().get_abspath()).resolve()
        if source.name == 'main.cpp' and source.parent.name == 'nRF5':
            if source.read_text(encoding='utf-8') != main_task.read_text(encoding='utf-8'):
                raise ValueError('Installed framework loop task differs from pinned source')
            print('MioHere: using issuance-sized main task stack')
            return buildenv.File(str(replacements[main_task.resolve()]))
        # PlatformIO may install the framework as a copy rather than using the
        # original file:// directory. Match this library translation unit and
        # verify its pinned contents before replacing the installed copy.
        if source.name == 'gcc_startup_nrf52840.S':
            if source.read_text(encoding='utf-8') != startup.read_text(encoding='utf-8'):
                raise ValueError('Installed reset entry differs from the pinned source')
            print('MioHere: using reset-entry capture overlay')
            return buildenv.File(str(replacements[startup.resolve()]))
        if source.name == 'BLESecurity.cpp':
            if source.read_text(encoding='utf-8') != security.read_text(encoding='utf-8'):
                raise ValueError('Installed BLESecurity differs from the pinned source')
            print('MioHere: using pairing-gated BLESecurity overlay')
            return buildenv.File(str(replacements[security.resolve()]))
        replacement = replacements.get(source)
        return buildenv.File(str(replacement)) if replacement else node

    env.AddBuildMiddleware(middleware)
