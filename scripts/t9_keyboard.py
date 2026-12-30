"""Compile a private copy of the profiled mesh for the keyboard target only."""
from pathlib import Path
import runpy

Import("env")
if env.subst("$PIOENV") != "miohere_t9_keyboard":
    raise RuntimeError("Keyboard overlay cannot run on other targets")
root = Path(env.subst("$PROJECT_DIR"))
runpy.run_path(str(root / "scripts/t9_wire.py"))["install"](env, root)
src = Path(env.subst("$PROJECT_SRC_DIR")).parent / "examples/companion_radio"
out = src.parent.parent / "variants/t9_keyboard"
out.mkdir(parents=True, exist_ok=True)
compile_directory = runpy.run_path(str(root / "scripts/t9_directory.py"))["header"]
directory = compile_directory(env.GetProjectOption("custom_t9_issuer_public_hex", ""),
                              env.GetProjectOption("custom_t9_directory", ""))
header = out / "T9Catalog.h"
if not header.exists() or header.read_text(encoding="utf-8") != directory:
    header.write_text(directory, encoding="utf-8")



def replace_once(anchor, replacement):
    global body
    if body.count(anchor) != 1:
        raise ValueError("Pinned T9 integration point changed: " + anchor)
    body = body.replace(anchor, replacement)


# The shared profile generates a fresh owner-gated transport per environment.
transport = root / ".build/miohere-pairing/miohere_t9_keyboard/SerialBLEInterface.cpp"
body = transport.read_text(encoding="utf-8")
replace_once("if (dest[4]==10 || dest[4]==11) return len;",
             "if (dest[4]==10 || dest[4]==11 || dest[4]==12 || dest[4]==13 || dest[4]==14) return len;")
anchor = 'static SerialBLEInterface* instance = nullptr;'
replace_once(anchor, anchor + """
#include "LinkStatus.h"
#include "KeyboardHooks.h"
static volatile uint32_t linkEpoch;
uint32_t handheld::linkGeneration(){return linkEpoch;}
handheld::Link handheld::readLink() {
  return {miohere_bond_store_ok, miohere_pairing.owner(), miohere_pairing.window(millis()),
          Bluefruit.Advertising.isRunning(), Bluefruit.connected() > 0,
          instance && instance->isConnected()};
}
""")
replace_once("miohere_pairing.disconnect(connection_handle);",
             "++linkEpoch; miohere_pairing.disconnect(connection_handle);")
replace_once("    if (diagnostic == '?') {", """    if (diagnostic == 'K') {
      char report[256]{};
      if (handheld::keyboardStatus(report,sizeof(report))) Serial.println(report);
    } else if (diagnostic == '?') {""")
transport.write_text(body, encoding="utf-8")

body = (src / "MyMesh.cpp").read_text(encoding="utf-8")
replace_once("  bootstrapRTCfromContacts();", "  // Keyboard time is set only by the paired phone.")
replace_once("    miohere_issuance_set_time(secs);", """    if (!_serial || !_serial->isConnected() || !handheld::syncClock(secs)) {
      writeErrFrame(ERR_CODE_ILLEGAL_ARG); return;
    }
    miohere_issuance_set_time(secs);""")
replace_once("      getRTCClock()->setCurrentTime(secs);", "      // Keyboard clock was synchronized above.")
anchor = 'void MyMesh::handleCmdFrame(size_t len) {'
replace_once(anchor, anchor + '''
  if(len>=5 && !memcmp(cmd_frame,"\\xf0MH\\x01\\x0e",5)){
    uint8_t reply[8]={0xf0,'M','H',1,14,1};
    int result=handheld::mapChunk(cmd_frame+5,len-5);
    if(result>=0){reply[5]=0;reply[6]=result;reply[7]=result>>8;}
    _serial->writeFrame(reply,sizeof(reply));
    return;
  }
  if(len==5 && !memcmp(cmd_frame,"\\xf0MH\\x01\\x0d",5)){
    uint8_t reply[139]={0xf0,'M','H',1,13,1};
    const size_t n=handheld::takeReport(reply+6,sizeof(reply)-6);
    if(n)reply[5]=0;
    _serial->writeFrame(reply,n+6);
    return;
  }
  if (len>=5 && !memcmp(cmd_frame,"\\xf0MH\\x01\\x0c",5)) {
    uint8_t reply[6]={0xf0,'M','H',1,12,1};
    if (miohere_issuance_ready()) reply[5]=handheld::importGrant(cmd_frame+5,len-5);
    _serial->writeFrame(reply,sizeof(reply));
    return;
  }''')
replace_once('void MyMesh::loop() {', 'void MyMesh::loop() {\n  handheld::tick(*this, _serial && _serial->isConnected());')
replace_once('if(!miohere_companion_accepting() || data_type!=0xffff',
             'if((!miohere_companion_accepting() && !handheld::listening()) || data_type!=0xffff')
anchor = '  uint8_t channel_idx = private_payload ? private_slot : findChannelIdx(channel);'
replace_once(anchor, anchor + """
  if (handheld::listening())
    handheld::receive(channel_idx, data, data_len, pkt->isRouteFlood() ? pkt->getPathHashCount() : 0xff,
                      private_payload ? decoded.packet_id.data() : nullptr,
                      private_payload ? decoded.sent_at : 0);
  if (!miohere_companion_accepting()) return;""")
anchor = 'if (txt_type != TXT_TYPE_PLAIN || !miohere_issuance_ready() || !miohere_companion_accepting()) return;'
replace_once(anchor, """if (txt_type != TXT_TYPE_PLAIN || !miohere_issuance_ready()) return;
  if (handheld::listening()) handheld::direct(from.id.pub_key, text);
  if (!miohere_companion_accepting()) return;""")
anchor = '    _listener->onACKRecv(ack_crc);'
ack = body.index(anchor)
pos = body.rindex('if (_listener)',0,ack)
body = body[:pos] + 'uint32_t localAck; memcpy(&localAck, data, 4); const auto* t9Peer=handheld::ack(localAck);\n  ' + body[pos:]
replace_once("  return checkConnectionsAck(data);", """  if (t9Peer) {
    auto *peer=lookupContactByPubKey(t9Peer, PUB_KEY_SIZE);
    if (peer) return peer;
  }
  return checkConnectionsAck(data);""")
# Both companion and keypad writes share the keyboard-only checked commit.
replace_once("if(!setChannel(channel_idx,channel) || !getChannel(channel_idx,channel)) {writeErrFrame(ERR_CODE_BAD_STATE);return;}\n        saveChannels();",
             "if(!handheld::commitChannel(*this,channel_idx,channel) || !getChannel(channel_idx,channel)) {writeErrFrame(ERR_CODE_BAD_STATE);return;}")
replace_once("if (setChannel(channel_idx, channel)) {\n      saveChannels();",
             "if (handheld::commitChannel(*this, channel_idx, channel)) {")
dest = out / 'KeyboardMesh.cpp'
content = '#include "KeyboardHooks.h"\n' + body
if not dest.exists() or dest.read_text(encoding='utf-8') != content:
    dest.write_text(content, encoding='utf-8')

# The shared base rejects direct text before queueMessage when no phone is
# listening. Compile a keyboard-only variant, leaving the original untouched.
base = src.parent.parent / "src/helpers/BaseChatMesh.cpp"
profile = runpy.run_path(str(root / "scripts/t9_direct.py"))["profile"]
content = profile(base.read_text(encoding="utf-8"))
dest = out / "KeyboardBase.cpp"
if not dest.exists() or dest.read_text(encoding="utf-8") != content:
    dest.write_text(content, encoding="utf-8")

# Keep portable UI implementations in their own translation units.
for path in (root / "firmware/handheld").glob("*.cpp"):
    target = out / ("ui_" + path.name)
    if not target.exists() or target.read_bytes() != path.read_bytes():
        target.write_bytes(path.read_bytes())
