"""Create a board-labelled application-only ZIP for the MioHere mobile updater."""

import argparse
import binascii
import hashlib
import json
import re
from pathlib import Path
import struct
import zipfile

BOARDS = {
    "miohere_t9_keyboard": ("miohere_t9_keyboard", "MioHere T9 Keyboard"),
    "miohere_t9_companion_ble": ("miohere_t9", "MioHere T9"),
    "lilygo_t_echo_companion_ble": ("lilygo_t_echo", "LilyGo T-Echo"),
    "miohere-card": ("miohere_card", "MioHere Card"),
}
APP_START = 0x26000
APP_LIMIT = 0xCC000


def application_version(binary):
    versions = set(re.findall(rb"(?<![A-Za-z0-9-])MioHere-\d+\.\d+\.\d+\x00", binary))
    if len(versions) != 1:
        raise ValueError("Application must contain one unambiguous MioHere version")
    return versions.pop()[:-1].decode("ascii")


def check_keyboard_target(binary, board):
    # Both T9 variants share a UF2 family and BLE scan name. The board's
    # device-query string must agree with the selected build environment.
    keyboard = b"MioHere T9 Keyboard\x00" in binary
    if keyboard != (board == "miohere_t9_keyboard") or (
        keyboard and b"MioHere Card\x00" in binary
    ):
        raise ValueError("Keyboard T9 application and packaging target disagree")


def check_receipt_target(binary, board):
    # USB model identifiers differ from OTA selectors. Never infer a keyboard
    # from the common BLE name or the UF2 family.
    identities = {
        "miohere_card": b',"board":"miohere_card","receipt_schema":1',
        "miohere_t9_keyboard": b',"board":"miohere_t9","variant":"keyboard","receipt_schema":1',
    }
    if (b"MioHere Card\x00" in binary) != (board == "miohere_card"):
        raise ValueError("Card application and packaging target disagree")
    found = {name for name, tag in identities.items() if tag in binary}
    expected = {board} if board in identities else set()
    if found != expected or (expected and not all(token in binary for token in (
        b"maintenance.identify.json", b"maintenance.status.json",
        b"maintenance.receipt.json", b'"manifest_hash"', b'"payload_hash"',
        b"STORAGE_MISMATCH", b"READBACK_FAILED",
    ))):
        raise ValueError("Wrong or missing USB receipt profile")


def check_uf2_target(build_dir, environment, name):
    board, _ = BOARDS[environment]
    if (name == "firmware-t9-keyboard.uf2") != (board == "miohere_t9_keyboard"):
        raise ValueError("Keyboard T9 UF2 filename and packaging target disagree")
    with zipfile.ZipFile(build_dir / "firmware.zip") as dfu:
        if dfu.namelist().count("firmware.bin") != 1:
            raise ValueError("Ambiguous DFU application")
        binary = dfu.read("firmware.bin")
        check_keyboard_target(binary, board)
        check_receipt_target(binary, board)


def package_ota(build_dir, environment):
    board, hardware = BOARDS[environment]
    with zipfile.ZipFile(build_dir / "firmware.zip") as source:
        if sorted(source.namelist()) != ["firmware.bin", "firmware.dat", "manifest.json"]:
            raise ValueError("Expected an application-only DFU ZIP")
        contents = {name: source.read(name) for name in source.namelist()}
    manifest = json.loads(contents["manifest.json"])
    if (manifest["manifest"].get("dfu_version") != 0.5
            or set(manifest["manifest"]) != {"application", "dfu_version"}
            or manifest["manifest"]["application"]["bin_file"] != "firmware.bin"
            or manifest["manifest"]["application"]["dat_file"] != "firmware.dat"):
        raise ValueError("Expected Legacy DFU application files")
    binary = contents["firmware.bin"]
    check_keyboard_target(binary, board)
    check_receipt_target(binary, board)
    version = application_version(binary)
    if not 8 <= len(binary) <= APP_LIMIT - APP_START or len(binary) % 4:
        raise ValueError("Application does not fit its flash region")
    stack, reset = struct.unpack_from("<II", binary)
    if (not 0x20000000 <= stack <= 0x20040000 or stack % 8
            or not reset & 1 or not APP_START <= reset < APP_START + len(binary)):
        raise ValueError("Invalid application vector table")
    init = contents["firmware.dat"]
    if len(init) != 14:
        raise ValueError("Unexpected DFU init packet")
    device, revision, app_version, count, softdevice, crc = struct.unpack("<HHIHHH", init)
    if device != 82 or count != 1 or softdevice != 0xB6 or crc != binascii.crc_hqx(binary, 0xFFFF):
        raise ValueError("DFU device, SoftDevice or CRC mismatch")
    metadata = {
        "schema": 1, "board": board, "hardware": hardware, "version": version,
        "application_start": APP_START, "application_size": len(binary),
        "sha256": hashlib.sha256(binary).hexdigest(),
    }
    output = build_dir / f"miohere-{board}-ota.zip"
    temporary = output.with_suffix(".zip.tmp")
    with zipfile.ZipFile(temporary, "w", compression=zipfile.ZIP_DEFLATED) as target:
        for name, content in contents.items():
            target.writestr(name, content)
        target.writestr("miohere.json", json.dumps(metadata, indent=2) + "\n")
    temporary.replace(output)
    print(f"OTA package: {output} ({output.stat().st_size} bytes)")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("environment", choices=BOARDS)
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    package_ota(root / ".pio/build" / arguments.environment, arguments.environment)
