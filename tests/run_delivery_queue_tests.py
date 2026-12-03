"""Exercise real overlaid queue functions with a deterministic clock and BLE link."""
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
source = root / '.build/MeshCore-81dbae592ffad40b4212bc0b37e82b38da08f4bc/examples/companion_radio/MyMesh.cpp'
text = source.read_text('utf-8')
assert 'MIOHERE_EVENT_DELIVERY_V1' in text, 'Build the firmware overlay first'
out = root / '.build/delivery-queue-test'
out.mkdir(exist_ok=True)
functions = []
for signature in ('void MyMesh::addToOfflineQueue(', 'int MyMesh::getFromOfflineQueue('):
    start = text.index(signature)
    brace = text.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    functions.append(text[start:end])
(out / 'delivery_queue_impl.h').write_text('\n'.join(functions), encoding='utf-8')
executable = out / ('queue-test.exe' if os.name == 'nt' else 'queue-test')
compatibility = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH'] if os.name == 'nt' else []
subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++17',
                '-DMIOHERE_INTEREST_ONLY', *compatibility,
                '-I'+str(root/'firmware/common'), '-I'+str(out),
                str(root/'tests/delivery_queue_test.cpp'), '-o', str(executable)], check=True)
subprocess.run([str(executable)], check=True)
print('Actual delivery queue: secured admission, hard deadline, no extension, drain, stale-batch discard and heartbeat passed.')
