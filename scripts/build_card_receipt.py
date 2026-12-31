"""Build an isolated factory USB image for cloud issuance. Never publish to OTA."""
from pathlib import Path
import argparse
import hashlib
import subprocess
import zipfile

profiles = {
    "card": ("miohere-card", "firmware-card.uf2", b"MioHere Card", b'miohere_card'),
    "t9": ("miohere_t9_companion_ble", "firmware-t9.uf2", b"MioHere T9", b'"variant":"standard"'),
    "t9-keyboard": ("miohere_t9_keyboard", "firmware-t9-keyboard.uf2", b"MioHere T9 Keyboard", b'"variant":"keyboard"'),
}
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--model", choices=profiles, default="card")
target, filename, name, marker=profiles[parser.parse_args().model]

root = Path(__file__).resolve().parents[1]
work = root / ".build/card-receipt"
work.mkdir(parents=True, exist_ok=True)
base = (root / "platformio.ini").read_text(encoding="utf-8")
if base.count("[platformio]") != 1 or base.count("  platformio.local.ini") != 1:
    raise SystemExit("Unexpected PlatformIO configuration")
config = base.replace("[platformio]", "[platformio]\nbuild_dir = .build/card-receipt/build")
config = config.replace("  platformio.local.ini", "  .build/card-receipt/factory.ini")
(work / "platformio.ini").write_text(config, encoding="utf-8")
(work / "factory.ini").write_text("".join(f"[env:{item[0]}]\ncustom_factory_receipt = 1\n" for item in profiles.values()), encoding="utf-8")
subprocess.run(["pio", "run", "--project-conf", ".build/card-receipt/platformio.ini",
                "-e", target], cwd=root, check=True)
built = work / "build" / target
with zipfile.ZipFile(next(built.glob("*-ota.zip"))) as package:
    image = package.read("firmware.bin")
if not all(marker in image for marker in (b"receipt_schema", b"manifest_hash",
        b"payload_hash", b"STORAGE_MISMATCH", name, marker)):
    raise SystemExit("Missing factory receipt markers")
uf2 = (built / filename).read_bytes()
if b"".join(uf2[n+32:n+288] for n in range(0,len(uf2),512)) != image.ljust(len(uf2)//2,b"\xff"):
    raise SystemExit("UF2 payload mismatch")
print(target, "factory application only, SHA256:", hashlib.sha256(uf2).hexdigest())
