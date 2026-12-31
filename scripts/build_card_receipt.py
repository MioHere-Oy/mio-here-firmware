"""Build an isolated Card USB image for cloud issuance. Never publish to OTA."""
from pathlib import Path
import hashlib
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
work = root / ".build/card-receipt"
work.mkdir(parents=True, exist_ok=True)
base = (root / "platformio.ini").read_text(encoding="utf-8")
if base.count("[platformio]") != 1 or base.count("  platformio.local.ini") != 1:
    raise SystemExit("Unexpected PlatformIO configuration")
config = base.replace("[platformio]", "[platformio]\nbuild_dir = .build/card-receipt/build")
config = config.replace("  platformio.local.ini", "  .build/card-receipt/factory.ini")
(work / "platformio.ini").write_text(config, encoding="utf-8")
(work / "factory.ini").write_text("[env:miohere-card]\ncustom_factory_receipt = 1\n", encoding="utf-8")
subprocess.run(["pio", "run", "--project-conf", ".build/card-receipt/platformio.ini",
                "-e", "miohere-card"], cwd=root, check=True)
built = work / "build/miohere-card"
with zipfile.ZipFile(built / "miohere-miohere_card-ota.zip") as package:
    image = package.read("firmware.bin")
if not all(marker in image for marker in (b"receipt_schema", b"manifest_hash",
        b"payload_hash", b"STORAGE_MISMATCH", b"MioHere Card")):
    raise SystemExit("Missing Card receipt markers")
uf2 = (built / "firmware-card.uf2").read_bytes()
if b"".join(uf2[n+32:n+288] for n in range(0,len(uf2),512)) != image.ljust(len(uf2)//2,b"\xff"):
    raise SystemExit("UF2 payload mismatch")
print("Card factory application only, SHA256:", hashlib.sha256(uf2).hexdigest())
