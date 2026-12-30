"""Verify the public directory compiler against the companion material writer."""

from pathlib import Path
import copy
import json
import runpy
import sys
from tempfile import TemporaryDirectory
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

compiler = runpy.run_path(
    str(Path(__file__).resolve().parents[2] / "scripts/t9_directory.py")
)
writer = runpy.run_path(sys.argv[1])
issuer, root, publisher = [Ed25519PrivateKey.generate() for _ in range(3)]
pin = issuer.public_key().public_bytes_raw().hex()
original = writer["create"](
    root,
    publisher,
    "Test Helsinki",
    "https://example.invalid",
    100,
    900,
    "test",
    description='Test only: "text" ää.',
)
writer["endorse"](original, issuer, 200, 800, "test")
header = compiler["header"]
assert "catalogCount=0" in header()


def reject(doc, anchor):
    try:
        list(compiler["approved"](doc, bytes.fromhex(anchor)))
    except (InvalidSignature, ValueError):
        return
    raise AssertionError("invalid directory accepted")


reject(original, root.public_key().public_bytes_raw().hex())
reject(original, Ed25519PrivateKey.generate().public_key().public_bytes_raw().hex())
for path in [
    ("identity", "name"),
    ("identity", "description"),
    ("identity_signature",),
    ("endorsements", 0, "signature"),
    ("endorsements", 0, "claim", "serial"),
    ("publishers", 0, "signature"),
    ("publishers", 0, "public_key"),
]:
    doc = copy.deepcopy(original)
    field = doc
    for part in path[:-1]:
        field = field[part]
    old = field[path[-1]]
    field[path[-1]] = ("0" if old[0] != "0" else "1") + old[1:]
    reject(doc, pin)
doc = copy.deepcopy(original)
doc["endorsements"] = []
reject(doc, pin)
with TemporaryDirectory() as folder:
    file = Path(folder) / "public.miohere-subscription"
    file.write_text(json.dumps(original), encoding="utf8")
    out = header(pin, folder)
    assert "catalogCount=1" in out
    file.with_name("duplicate.miohere-subscription").write_bytes(file.read_bytes())
    try:
        header(pin, folder)
    except ValueError:
        pass
    else:
        raise AssertionError("duplicate accepted")
if len(sys.argv) > 2:
    # Export only signed synthetic public material for the host and PIO checks.
    target = Path(sys.argv[2])
    target.mkdir(exist_ok=True)
    (target / "T9Catalog.h").write_text(out, encoding="utf8")
    (target / "test.miohere-subscription").write_text(
        json.dumps(original), encoding="utf8"
    )
    (target / "issuer.hex").write_text(pin, encoding="ascii")
print("Verified identity, endorsement, publisher, trust isolation and rejection cases.")
