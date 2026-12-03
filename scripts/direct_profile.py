"""Admit MeshCore plain direct text; retain MioHere privacy and live-App gates."""
from pathlib import Path
import re

MARKER = 'MIOHERE_DIRECT_TEXT_V1'


def apply_profile(source):
    base = Path(source) / 'src/helpers/BaseChatMesh.cpp'
    body = base.read_text(encoding='utf-8')
    if 'MIOHERE_DIRECT_RECEIVE_ADMISSION' not in body:
        anchor = '    if (flags == TXT_TYPE_PLAIN) {'
        if body.count(anchor) != 1:
            raise ValueError('Pinned direct ACK admission differs')
        body = '#include "MioHereIssuance.h"\nextern "C" bool miohere_companion_accepting();\n' + body.replace(anchor, anchor + '''
#if defined(MIOHERE_INTEREST_ONLY)
      // MIOHERE_DIRECT_RECEIVE_ADMISSION: do not acknowledge messages we cannot accept.
      if (!miohere_issuance_ready() || !miohere_companion_accepting()) return;
#endif
''', 1)
        base.write_text(body, encoding='utf-8')
    path = Path(source) / 'examples/companion_radio/MyMesh.cpp'
    text = path.read_text(encoding='utf-8')
    if MARKER in text:
        return
    blocked = 'cmd_frame[0] == CMD_SEND_TXT_MSG || cmd_frame[0] == CMD_SEND_CHANNEL_TXT_MSG'
    if text.count(blocked) != 1:
        raise ValueError('Pinned direct-send policy differs')
    text = text.replace(blocked, 'cmd_frame[0] == CMD_SEND_CHANNEL_TXT_MSG', 1)
    text = text.replace('cmd_frame[0] == CMD_SEND_SELF_ADVERT || ', '', 1)
    # Native signed public-key introductions never include Tags or coordinates.
    text = text.replace('createSelfAdvert(_prefs.node_name, sensors.node_lat, sensors.node_lon)', 'createSelfAdvert(_prefs.node_name)')
    for name, code in [('isAutoAddEnabled', 'return miohere_issuance_ready();'),
                       ('shouldAutoAddContactType', 'return miohere_issuance_ready() && contact_type == ADV_TYPE_CHAT;')]:
        pattern = r'(bool MyMesh::' + name + r'\([^{}]*\) const\s*\{)'
        text, changed = re.subn(pattern, lambda m: m[1] + '\n#if defined(MIOHERE_INTEREST_ONLY)\n  ' + code + '\n#endif\n', text, count=1)
        if changed != 1:
            raise ValueError('Pinned native contact admission differs: ' + name)
    pattern = r'(void MyMesh::queueMessage\([^{}]*\)\s*\{)\s*#if defined\(MIOHERE_INTEREST_ONLY\)\s*return;\s*#endif'
    text, count = re.subn(pattern, r'\1\n#if defined(MIOHERE_INTEREST_ONLY)\n  if (txt_type != TXT_TYPE_PLAIN || !miohere_issuance_ready() || !miohere_companion_accepting()) return;\n#endif', text, count=1)
    if count != 1:
        raise ValueError('Pinned direct receive policy differs')
    text = text.replace('data[3] > 5', 'data[3] > 6')
    pattern = r'(void MyMesh::handleCmdFrame\([^{}]*\)\s*\{)'
    guard = '''
#if defined(MIOHERE_INTEREST_ONLY)
  // MIOHERE_DIRECT_TEXT_V1: commands and native public text remain blocked.
  if (len > 0 && cmd_frame[0] == CMD_SEND_TXT_MSG &&
      (len < 14 || len > 173 || cmd_frame[1] != TXT_TYPE_PLAIN ||
       memchr(cmd_frame + 13, 0, len - 13) != nullptr ||
       !miohere_issuance_ready() || !miohere_companion_accepting())) {
    writeErrFrame(ERR_CODE_UNSUPPORTED_CMD); return;
  }
  if (len > 0 && cmd_frame[0] == CMD_ADD_UPDATE_CONTACT && len < 136) {
    writeErrFrame(ERR_CODE_ILLEGAL_ARG); return;
  }
  if (len > 0 && cmd_frame[0] == CMD_SEND_SELF_ADVERT &&
      (!miohere_issuance_ready() || !miohere_companion_accepting())) {
    writeErrFrame(ERR_CODE_UNSUPPORTED_CMD); return;
  }
#endif
'''
    text, count = re.subn(pattern, lambda m: m[1] + guard, text, count=1)
    if count != 1:
        raise ValueError('Pinned direct command handler differs')
    path.write_text(text, encoding='utf-8')
