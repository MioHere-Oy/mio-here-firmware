"""Apply the MioHere-only Companion policy to the pinned upstream source."""
import re
from pathlib import Path

MARKER = 'MIOHERE_INTEREST_PROFILE_V3'

def apply_profile(source):
    path=Path(source)/'examples/companion_radio/MyMesh.cpp'
    text=path.read_text('utf-8')
    if 'MIOHERE_PRODUCT_DEVICE_NAME' not in text:
        anchor='  _store->loadPrefs(_prefs);'
        if text.count(anchor)!=1: raise ValueError('Pinned product name preference load differs')
        text=text.replace(anchor,anchor+'''
#if defined(MIOHERE_INTEREST_ONLY) && defined(ADVERT_NAME)
  // MIOHERE_PRODUCT_DEVICE_NAME: product label is fixed, never a social alias.
  StrHelper::strncpy(_prefs.node_name, ADVERT_NAME, sizeof(_prefs.node_name));
#endif''',1)
        path.write_text(text,encoding='utf-8')
    # Routing is independent of App inbox policy. Keep MeshCore duplicate,
    # path-length and flood timing controls; enable its normal relay admission.
    if 'MIOHERE_RELAY_ENABLED' not in text:
        old='''bool MyMesh::allowPacketForward(const mesh::Packet* packet) {
  return _prefs.isRepeatEn();
}'''
        new='''bool MyMesh::allowPacketForward(const mesh::Packet* packet) {
#if defined(MIOHERE_INTEREST_ONLY)
  // MIOHERE_RELAY_ENABLED: public Tag channels use the MeshCore transport.
  return true;
#else
  return _prefs.isRepeatEn();
#endif
}'''
        if text.count(old)!=1: raise ValueError('Pinned MeshCore forwarding gate differs')
        text=text.replace(old,new,1)
        path.write_text(text,encoding='utf-8')
    if 'MIOHERE_FIXED_RADIO_PARAMS' not in text:
        pattern=r'(void MyMesh::handleCmdFrame\([^{}]*\)\s*\{)'
        body='''
#if defined(MIOHERE_INTEREST_ONLY)
    // MIOHERE_FIXED_RADIO_PARAMS: ordinary clients cannot retune the product.
    if (len > 0 && (cmd_frame[0] == CMD_SET_RADIO_PARAMS ||
                    cmd_frame[0] == CMD_SET_RADIO_TX_POWER)) {
      writeErrFrame(1); return;
    }
#endif
'''
        text,count=re.subn(pattern,lambda m:m[1]+body,text,count=1)
        if count!=1: raise ValueError('Pinned radio configuration gate differs')
        path.write_text(text,encoding='utf-8')
    if 'MIOHERE_PHONE_TIME_AUTHORITY' not in text:
        old='    if (secs >= curr) {'
        new='''    // MIOHERE_PHONE_TIME_AUTHORITY: phone correction may move time backwards.
#if defined(MIOHERE_INTEREST_ONLY)
    if (true) {
#else
    if (secs >= curr) {
#endif'''
        if text.count(old)!=1: raise ValueError('Pinned device time gate differs')
        text=text.replace(old,new,1)
        path.write_text(text,encoding='utf-8')
    if 'MIOHERE_ISSUANCE_RUNTIME_POLICY' not in text:
        text='#include "MioHereIssuance.h"\n'+text
        anchor='    memcpy(&secs, &cmd_frame[1], 4);'
        if text.count(anchor)!=1: raise ValueError('Pinned phone-time setter differs')
        text=text.replace(anchor,anchor+'\n#if defined(MIOHERE_INTEREST_ONLY)\n    miohere_issuance_set_time(secs);\n#endif',1)
        pattern=r'(void MyMesh::handleCmdFrame\([^{}]*\)\s*\{)'
        guard='''
#if defined(MIOHERE_INTEREST_ONLY)
    // MIOHERE_ISSUANCE_RUNTIME_POLICY: raw v1 Tag transmission is not a
    // compatibility fallback. Private v2 transport will own business sends.
    if (len > 0 && cmd_frame[0] == CMD_SEND_CHANNEL_DATA) {
      writeErrFrame(1); return;
    }
#endif
'''
        text,count=re.subn(pattern,lambda m:m[1]+guard,text,count=1)
        if count!=1: raise ValueError('Pinned issuance command gate differs')
        anchor='    if (data_type != 0xFFFF || data_len < 4 || data[0] != 0x49 ||'
        if MARKER in text:
            if text.count(anchor)!=1: raise ValueError('Pinned v1 data handler differs')
            text=text.replace(anchor,'    if (data_len >= 4 && data[2] == 1 && data[3] != 3) return; // no legacy Tag plaintext path\n'+anchor,1)
        path.write_text(text,encoding='utf-8')
    if MARKER in text: return
    if 'MIOHERE_INTEREST_PROFILE_V1' in text:
        old='data[3] < 1 || data[3] > 4'
        if text.count(old)!=1: raise ValueError('Pinned v1 interest profile differs')
        text=text.replace(old,'data[3] < 1 || data[3] > 5',1).replace('MIOHERE_INTEREST_PROFILE_V1','MIOHERE_INTEREST_PROFILE_V2',1)
    if 'MIOHERE_INTEREST_PROFILE_V2' in text:
        old='if (_serial == nullptr || !_serial->isConnected())'
        if text.count(old)!=1: raise ValueError('Pinned queue guard differs')
        text=text.replace(old,'if (_serial == nullptr || !_serial->isConnected() || !miohere_companion_accepting())',1)
        old='if (data_type != 0xFFFF || data_len < 4 || data[0] != 0x49 ||'
        if text.count(old)!=1: raise ValueError('Pinned data guard differs')
        text=text.replace(old,'if (!miohere_companion_accepting()) { offline_queue_len=0; return; }\n    '+old,1)
        old='if (cmd_frame[0] == CMD_DEVICE_QUERY) offline_queue_len = 0;'
        if text.count(old)!=1: raise ValueError('Pinned query guard differs')
        text=text.replace(old,old+'\n    if (cmd_frame[0] == CMD_SYNC_NEXT_MESSAGE && !miohere_companion_accepting()) offline_queue_len = 0;',1)
        text=text.replace('MIOHERE_INTEREST_PROFILE_V2',MARKER,1)
        text='extern "C" bool miohere_companion_accepting();\n'+text
        path.write_text(text,encoding='utf-8')
        return
    guards={
      'queueMessage':'return;',
      'onChannelMessageRecv':'return;',
      'onCLICommandRecv':"reply[0] = 0; return;",
      'onChannelDataRecv':'''if (!miohere_companion_accepting()) { offline_queue_len=0; return; }
    if (data_len >= 4 && data[2] == 1 && data[3] != 3) return;
    if (data_type != 0xFFFF || data_len < 4 || data[0] != 0x49 ||
        data[1] != 0x48 || data[2] != 1 || data[3] < 1 || data[3] > 5) return;''',
      'addToOfflineQueue':'''if (_serial == nullptr || !_serial->isConnected() || !miohere_companion_accepting()) {
      offline_queue_len = 0; return;
    }''',
      'handleCmdFrame':'''if (len == 0) return;
    if (cmd_frame[0] == CMD_DEVICE_QUERY) offline_queue_len = 0;
    if (cmd_frame[0] == CMD_SYNC_NEXT_MESSAGE && !miohere_companion_accepting()) offline_queue_len = 0;
    if (cmd_frame[0] == CMD_SEND_TXT_MSG || cmd_frame[0] == CMD_SEND_CHANNEL_TXT_MSG ||
        cmd_frame[0] == CMD_SEND_SELF_ADVERT || cmd_frame[0] == CMD_SEND_RAW_DATA ||
        cmd_frame[0] == CMD_SEND_CONTROL_DATA) { writeErrFrame(1); return; }''',
    }
    for name,body in guards.items():
        pattern=r'(void MyMesh::'+name+r'\([^{}]*\)\s*\{)'
        addition='\n#if defined(MIOHERE_INTEREST_ONLY)\n    '+body+'\n#endif\n'
        text,count=re.subn(pattern,lambda match:match[1]+addition,text,count=1)
        if count!=1: raise ValueError('Pinned Companion policy anchor missing: '+name)
    path.write_text('extern "C" bool miohere_companion_accepting();\n// '+MARKER+'\n'+text,encoding='utf-8')

if __name__=='__main__':
    import sys
    apply_profile(sys.argv[1])
