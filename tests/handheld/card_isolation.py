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
    if b"MioHere Card" not in actual:
        raise SystemExit("Not a Card baseline")
    print("Card byte-identical:", len(actual), hashlib.sha256(actual).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    args = parser.parse_args()
    builds = Path(__file__).resolve().parents[2] / ".pio/build"
    check(args.baseline, builds/"miohere-card/firmware.zip",
          builds/"miohere_t9_keyboard/firmware.zip")
