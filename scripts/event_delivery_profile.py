"""Bound pending BLE delivery while allowing an idle Core Bluetooth session."""
from pathlib import Path


def apply_profile(source):
    path = Path(source) / 'examples/companion_radio/MyMesh.cpp'
    text = path.read_text('utf-8')
    if 'MIOHERE_EVENT_DELIVERY_V1' in text:
        return
    def replace(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise ValueError('Pinned event delivery anchor differs: ' + old[:80])
        text = text.replace(old, new, 1)
    replace('void MyMesh::addToOfflineQueue(const uint8_t frame[], int len) {', '''void MyMesh::addToOfflineQueue(const uint8_t frame[], int len) {
#if defined(MIOHERE_INTEREST_ONLY)
  if (miohere_delivery_event_mode() && !miohere_delivery_pending()) offline_queue_len=0;
  if (!miohere_delivery_begin()) { offline_queue_len=0; return; }
#endif''')
    replace('int MyMesh::getFromOfflineQueue(uint8_t frame[]) {', '''int MyMesh::getFromOfflineQueue(uint8_t frame[]) {
#if defined(MIOHERE_INTEREST_ONLY)
  if (!miohere_delivery_readable()) { offline_queue_len=0; return 0; }
#endif''')
    replace('    return len;\n  }\n  return 0; // queue is empty', '''#if defined(MIOHERE_INTEREST_ONLY)
    if (offline_queue_len==0) miohere_delivery_drained();
#endif
    return len;
  }
  return 0; // queue is empty''')
    replace('if (cmd_frame[0] == CMD_DEVICE_QUERY) offline_queue_len = 0;', '''if (cmd_frame[0] == CMD_DEVICE_QUERY) {
      offline_queue_len = 0; miohere_delivery_drained();
    }''')
    declarations = '''// MIOHERE_EVENT_DELIVERY_V1
extern "C" bool miohere_delivery_pending();
extern "C" bool miohere_delivery_event_mode();
extern "C" bool miohere_delivery_begin();
extern "C" bool miohere_delivery_readable();
extern "C" void miohere_delivery_drained();
'''
    path.write_text(declarations + text, encoding='utf-8')
