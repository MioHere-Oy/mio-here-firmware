"""Typed, owner-only routing preferences; no generic CLI/configuration tunnel."""
from pathlib import Path
import re


def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Pinned business configuration anchor differs: ' + old[:80])
    return text.replace(old, new, 1)


def apply_profile(source):
    root = Path(source)
    path = root / 'examples/companion_radio/NodePrefs.h'
    text = path.read_text(encoding='utf-8')
    if 'MIOHERE_BUSINESS_PREFS_V1' not in text:
        text = once(text, 'uint8_t disable_fwd = 1;',
                    'uint8_t disable_fwd = 1;\n    uint8_t flood_max = 64; // MIOHERE_BUSINESS_PREFS_V1')
        text = once(text, '//def("f_max", flood_max);', 'def("f_max", flood_max);')
        text = once(text, 'bool isRepeatEn() const { return repeat.disable_fwd == 0; }',
                    'uint8_t getFloodMax() const { return repeat.flood_max; }\n'
                    '  void setFloodMax(uint8_t value) { repeat.flood_max = value; }\n'
                    '  bool isRepeatEn() const { return repeat.disable_fwd == 0; }')
        path.write_text(text, encoding='utf-8')

    path = root / 'examples/companion_radio/DataStore.cpp'
    text = path.read_text(encoding='utf-8')
    if 'MIOHERE_ATOMIC_PREFS' not in text:
        old = '''bool DataStore::savePrefs(NodePrefs& _prefs) {
  File file = openWrite(_fs, "/prefs.json");
  if (file) {
    bool success = _prefs.saveSerial(file);
    file.close();
    return success;
  }
  return false;
}'''
        new = '''bool DataStore::savePrefs(NodePrefs& _prefs) {
  // MIOHERE_ATOMIC_PREFS: a failed write must preserve the previous settings.
  File file = openWrite(_fs, "/prefs.json.tmp");
  if (!file) return false;
  const bool success = _prefs.saveSerial(file);
  file.flush();file.close();
  if (!success) return false;
  return _fs->rename("/prefs.json.tmp", "/prefs.json");
}'''
        text = once(text, old, new)
        path.write_text(text, encoding='utf-8')

    path = root / 'examples/companion_radio/MyMesh.cpp'
    text = path.read_text(encoding='utf-8')
    if 'MIOHERE_BUSINESS_COMMANDS_V1' in text:
        return
    text = '#include "MioHereBusinessSettings.h"\n#include "MioHereIssuance.h"\n' + text
    text = once(text, '  // MIOHERE_RELAY_ENABLED: public Tag channels use the MeshCore transport.\n  return true;',
                '  // MIOHERE_RELAY_ENABLED: relay remains enabled, with a business hop limit.\n'
                '  return !packet->isRouteFlood() || packet->getPathHashCount() < _prefs.getFloodMax();')
    text = once(text, '  _store->loadPrefs(_prefs);',
                '  _store->loadPrefs(_prefs);\n'
                '  if (!MioHereBusinessSettings::read(_prefs).valid()) MioHereBusinessSettings{}.apply(_prefs);')
    guard = r'''
  // MIOHERE_BUSINESS_COMMANDS_V1. Serial BLE forwards these only after its
  // encrypted owner gate. The typed record has no radio/identity/key fields.
  if (len>=5 && cmd_frame[0]==0xf0 && cmd_frame[1]=='M' && cmd_frame[2]=='H' && cmd_frame[3]==1 &&
      (cmd_frame[4]==10 || cmd_frame[4]==11)) {
    uint8_t response[15]={0xf0,'M','H',1,cmd_frame[4],0};
    if ((cmd_frame[4]==10 && len!=5) || (cmd_frame[4]==11 && len!=14)) {
      response[5]=2;_serial->writeFrame(response,6);return;
    }
    if (cmd_frame[4]==11) {
      MioHereBusinessSettings requested;
      if (!miohere_issuance_ready() || !MioHereBusinessSettings::decode(cmd_frame+5,len-5,requested)) {
        response[5]=1;_serial->writeFrame(response,6);return;
      }
      const auto previous=MioHereBusinessSettings::read(_prefs);
      requested.apply(_prefs);
      if (!_store->savePrefs(_prefs)) {
        previous.apply(_prefs);response[5]=3;
      } else {
        // Avoid putting the nested native preference serializers on loop stack.
        static NodePrefs verified;
        _store->loadPrefs(verified);
        if (MioHereBusinessSettings::read(verified)!=requested) {
          previous.apply(_prefs);_store->savePrefs(_prefs);response[5]=3;
        }
      }
    }
    const auto live=MioHereBusinessSettings::read(_prefs);
    if (!live.valid()) {response[5]=3;_serial->writeFrame(response,6);return;}
    live.encode(response+6);_serial->writeFrame(response,sizeof(response));return;
  }
'''
    text, count = re.subn(r'(void MyMesh::handleCmdFrame\([^{}]*\)\s*\{)',
                          lambda m: m[1] + guard, text, count=1)
    if count != 1:
        raise ValueError('Pinned business command handler differs')
    path.write_text(text, encoding='utf-8')
