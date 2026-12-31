"""Compare application payloads, not ZIP timestamps or generated file order."""
import argparse
import hashlib
from pathlib import Path
from zipfile import ZipFile


def binary(path):
    with ZipFile(path) as package:
        return package.read("firmware.bin")


def check(baseline, current, keyboard):
    reference, actual, handheld = map(binary, (baseline, current, keyboard))
    if actual != reference:
        raise SystemExit("Card program changed. Rebuild both with identical SOURCE_DATE_EPOCH.")
    for label in (b"MioHere T9 Keyboard", b"Discovery on", b"Tag channels"):
        if label in actual or label not in handheld:
            raise SystemExit("Incorrect target isolation: " + repr(label))
    # The reset-pin handoff is specific to measured loader builds.
    factory = bytes.fromhex("c1b9d98855b7a7007e3d0174e09c06c6b14c1a40ba10350bfc352b163d44c61f")
    branded = bytes.fromhex("0f5151aa02878a38063e1a2ebaf3f8f690c02ea309e16333be7f8955b1da970b")
    if factory not in handheld or branded not in handheld or branded in actual:
        raise SystemExit("Incorrect keyboard reset profile isolation")
    if b"MioHere Card" not in actual:
        raise SystemExit("Not a Card baseline")
    print("Card byte-identical:", len(actual), hashlib.sha256(actual).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    args = parser.parse_args()
    builds = Path(__file__).resolve().parents[2] / ".pio/build"
    profiles = builds.parents[1] / ".build/miohere-pairing"
    for target, extra in (("miohere-card", ""), ("miohere_t9_keyboard", " || dest[4]==12 || dest[4]==13 || dest[4]==14")):
        serial = (profiles / target / "SerialBLEInterface.cpp").read_text(encoding="utf-8")
        gate = "if (!isConnected() || !miohere_pairing.owner()) return 0;"
        dispatch = f"if (dest[4]==10 || dest[4]==11{extra}) return len;"
        if gate + " " + dispatch not in " ".join(serial.split()) or any(serial.count(f"dest[4]=={op}") != int(bool(extra)) for op in (12,13,14)):
            raise SystemExit("Unexpected owner gate or grant dispatch in " + target)
    check(args.baseline, builds/"miohere-card/firmware.zip",
          builds/"miohere_t9_keyboard/firmware.zip")
