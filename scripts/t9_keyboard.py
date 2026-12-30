"""Compile a private copy of the profiled mesh for the keyboard target only."""
from pathlib import Path

Import("env")
assert env.subst("$PIOENV") == "miohere_t9_keyboard"
root = Path(env.subst("$PROJECT_DIR"))
src = Path(env.subst("$PROJECT_SRC_DIR")).parent / "examples/companion_radio"
out = src.parent.parent / "variants/t9_keyboard"
out.mkdir(parents=True, exist_ok=True)
body = (src / "MyMesh.cpp").read_text(encoding="utf-8")


def replace_once(anchor, replacement):
    global body
    if body.count(anchor) != 1:
        raise ValueError("Pinned T9 integration point changed: " + anchor)
    body = body.replace(anchor, replacement)


replace_once('void MyMesh::loop() {', 'void MyMesh::loop() {\n  handheld::tick(*this, _serial && _serial->isConnected());')
replace_once('if(!miohere_companion_accepting() || data_type!=0xffff',
             'if((!miohere_companion_accepting() && !handheld::listening()) || data_type!=0xffff')
anchor = '  uint8_t channel_idx = private_payload ? private_slot : findChannelIdx(channel);'
replace_once(anchor, anchor + """
  if (handheld::listening())
    handheld::receive(channel_idx, data, data_len, pkt->isRouteFlood() ? pkt->getPathHashCount() : 0xff,
                      private_payload ? decoded.packet_id.data() : nullptr);
  if (!miohere_companion_accepting()) return;""")
anchor = 'if (txt_type != TXT_TYPE_PLAIN || !miohere_issuance_ready() || !miohere_companion_accepting()) return;'
replace_once(anchor, """if (txt_type != TXT_TYPE_PLAIN || !miohere_issuance_ready()) return;
  if (handheld::listening()) handheld::direct(from.id.pub_key, text);
  if (!miohere_companion_accepting()) return;""")
anchor = '    _listener->onACKRecv(ack_crc);'
ack = body.index(anchor)
pos = body.rindex('if (_listener)',0,ack)
body = body[:pos] + 'uint32_t localAck; memcpy(&localAck, data, 4); handheld::ack(localAck);\n  ' + body[pos:]
dest = out / 'KeyboardMesh.cpp'
content = '#include "KeyboardHooks.h"\n' + body
if not dest.exists() or dest.read_text(encoding='utf-8') != content:
    dest.write_text(content, encoding='utf-8')

# Keep portable UI implementations in their own translation units.
for path in (root / "firmware/handheld").glob("*.cpp"):
    target = out / ("ui_" + path.name)
    if not target.exists() or target.read_bytes() != path.read_bytes():
        target.write_bytes(path.read_bytes())
