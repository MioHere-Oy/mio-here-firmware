"""Compile/run the actual migrated issuance core with synthetic signed material.

No production secrets or devices are touched. The fixture key is test-only.
"""
from pathlib import Path
import hashlib
import os
import struct
import subprocess
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives import serialization

root = Path(__file__).resolve().parents[1]
out = root / '.build' / 'issuance-migration'
out.mkdir(parents=True, exist_ok=True)
key = Ed25519PrivateKey.from_private_bytes(hashlib.sha256(b'MioHere HOST TEST ONLY issuer').digest())
public = key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)

def payload(kind, changed=False, generation=1):
    data = bytearray(72 if kind else 128)
    struct.pack_into('<IBB', data, 0, 0x56504849, 1, kind)
    data[6] = 7 if kind else 0
    data[8:24] = b'0011223344556677'
    data[24:26] = bytes([0, 0])  # factory V1 FI / EU868 encoding
    struct.pack_into('<I', data, 28, generation)
    if kind:
        struct.pack_into('<II', data, 32, 1700000000 if generation==1 else 1800000000, 2000000000)
        data[40:72] = bytes([0x22 if generation==1 else 0x44]) * 32
    else:
        label = b'MIOHERE-FI-2612-000001'
        struct.pack_into('<H', data, 26, len(label))
        data[32:64] = bytes([0x33 if changed else 0x11]) * 32
        data[64:64+len(label)] = label
    return bytes(data)

def manifest(kind, version=2, changed=False, bad_hash=False, generation=1):
    data = payload(kind, changed, generation)
    digest = hashlib.sha256(data).digest() if not bad_hash else bytes(32)
    body = struct.pack('<IBBHIII', 0x49484D46, 1, 2 if kind else 1, 0,
                       version, 1700000000, 2000000000) + digest + struct.pack('<H', len(data)) + data
    return body + key.sign(body)

fixtures = {'test_public_key': public, 'schedule_manifest': manifest(1),
            'device_manifest': manifest(0), 'older_device_manifest': manifest(0, 1),
            'conflicting_device_manifest': manifest(0, changed=True),
            'bad_hash_manifest': manifest(0, bad_hash=True),
            'rotated_schedule_manifest': manifest(1,3,generation=2),
            'rotated_device_manifest': manifest(0,4,generation=2)}
# Independent server implementation creates a sealed recovery delivery. Test
# entropy and keys are deliberately fixed and never used by the firmware RNG.
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
entropy = bytes(range(1,49))
receiver = X25519PrivateKey.from_private_bytes(entropy[:32])
server = X25519PrivateKey.from_private_bytes(bytes(range(100,132)))
receiver_public = receiver.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
server_public = server.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
uid = b'0011223344556677'
request = b'MHRQ\x01'+uid+entropy[32:]+receiver_public
inner = b'MHRM\x01\x02'+uid
for kind in (1,0):
    value = manifest(kind)
    inner += bytes([kind,0])+struct.pack('<H',len(value))+value
header = b'MHRB\x01'+uid+entropy[32:]+server_public+bytes(range(12))+struct.pack('<H',len(inner))
transport_key = HKDF(algorithm=hashes.SHA256(),length=32,salt=entropy[32:],
    info=b'MioHere/device-restoration/v1'+uid+receiver_public+server_public).derive(server.exchange(receiver.public_key()))
fixtures.update(recovery_entropy=entropy,recovery_request=request,recovery_plain=inner,
    recovery_sealed=header+ChaCha20Poly1305(transport_key).encrypt(bytes(range(12)),inner,header))
overlap = b'MHRM\x01\x03'+uid
for kind,value in ((1,manifest(1)),(1,manifest(1,3,generation=2)),(0,manifest(0,4,generation=2))):
    overlap += bytes([kind,0])+struct.pack('<H',len(value))+value
fixtures['recovery_overlap'] = overlap
header = '#pragma once\n#include <cstdint>\n'
for name in ('device_manifest','schedule_manifest'):
    fixtures[name+'_sha'] = hashlib.sha256(fixtures[name]).digest()
for name, data in fixtures.items():
    header += 'static const std::uint8_t '+name+'[] = {'+','.join(str(x) for x in data)+'};\n'
(out/'issuance_test_vectors.h').write_text(header, encoding='utf-8')
if os.name == 'nt':
    clang = os.environ.get('CC', 'clang')
    cpp = os.environ.get('CXX', 'clang++')
    compatibility = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH']
else:
    clang, cpp, compatibility = os.environ.get('CC', 'clang'), os.environ.get('CXX', 'clang++'), []
includes = ['-I'+str(root/'firmware/issuance/include'),
            '-I'+str(root/'firmware/common'),
            '-I'+str(root/'firmware/issuance/include/ihere/security/tweetnacl'), '-I'+str(out)]
crypto = root/'.pio/libdeps/miohere_t9_companion_ble/Crypto'
includes.append('-I'+str(crypto))
objects = []
for name in ['tweetnacl', 'randombytes_stub']:
    obj = out/(name+'.o')
    subprocess.run([str(clang), *includes, '-c', str(root/'firmware/issuance/src/security/tweetnacl'/(name+'.c')), '-o', str(obj)], check=True)
    objects.append(str(obj))
sources = [str(p) for p in (root/'firmware/issuance/src').rglob('*.cpp')]
sources += [str(crypto/(name+'.cpp')) for name in
            ['AuthenticatedCipher','Cipher','ChaCha','ChaChaPoly','Poly1305','Crypto']]
exe = out/('issuance-core-test.exe' if os.name == 'nt' else 'issuance-core-test')
subprocess.run([str(cpp), '-std=c++17', *compatibility, *includes,
                str(root/'tests/issuance_core_test.cpp'), str(root/'tests/private_tag_protocol_test.cpp'),
                str(root/'tests/recovery_receiver_test.cpp'),
                str(root/'tests/business_settings_test.cpp'),
                *sources, *objects, '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True, cwd=out)
# Independent implementation checks the exact IETF AEAD result, not a same-code round trip.
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
wire = (out/'private-chat-vector.bin').read_bytes()
scope = bytes(range(1,9)) + bytes([6]) + b'hiking'
traffic_key = HKDF(algorithm=hashes.SHA256(),length=32,salt=struct.pack('<I',7),
                   info=b'MioHere/v2/channel-chat\0'+scope).derive(bytes([0x22])*32)
plain = ChaCha20Poly1305(traffic_key).decrypt(wire[21:29]+wire[12:16],wire[29:],wire[:29])
assert plain == b'x'*120
identity_wire = (out/'private-identity-vector.bin').read_bytes()
identity_key = HKDF(algorithm=hashes.SHA256(),length=32,salt=struct.pack('<I',7),
    info=b'MioHere/v2/node-identity\0'+identity_wire[4:12]).derive(bytes([0x22])*32)
identity_plain = ChaCha20Poly1305(identity_key).decrypt(identity_wire[21:29]+identity_wire[12:16],identity_wire[29:],identity_wire[:29])
assert identity_plain[:32] == bytes([0x77])*32 and b'hiking' not in identity_wire
assert len(identity_plain) == 98 and struct.unpack_from('<H',identity_plain,32)[0] == 600
import hmac
proof=(out/'recovery-proof-vector.bin').read_bytes()
recovery_mac_key=HKDF(algorithm=hashes.SHA256(),length=32,salt=b'0011223344556677',
                      info=b'MioHere/recovery-credential/v1').derive(bytes([0x33])*32)
assert hmac.compare_digest(proof[-32:],hmac.new(recovery_mac_key,proof[:-32],hashlib.sha256).digest())
print('Migrated issuance core: signed install, activation, UID binding, hash, rollback, idempotence and interrupted-write checks passed.')
print('Private Tag codec: matching, text/heat encryption, byte budget, freshness, tamper rejection and independent ChaCha20-Poly1305 verification passed.')
print('Device-authorized portable recovery credential proof: UID/public-key binding and independent HMAC verification passed.')
print('Device-only recovery receiver: independent X25519/HKDF/AEAD vector, tamper, wrong target, timeout, low-order key and replay checks passed.')
