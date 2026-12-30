"""Read the keyboard firmware's sanitized USB status on an explicit CDC port."""

import argparse
import json
import re
import time

KEYS = {
    "schema",
    "target",
    "version",
    "driver",
    "display_address",
    "matrix",
    "back_gpio",
    "key_test",
    "keys_seen",
    "settings",
    "phone_time",
}


def parse(line):
    if len(line) > 300 or not line.startswith(b"MKEY "):
        raise ValueError("Missing keyboard response")
    duplicate = []

    def unique(pairs):
        if len(pairs) != len(dict(pairs)):
            duplicate.append(True)
        return dict(pairs)

    record = json.loads(line[5:].decode("ascii"), object_pairs_hook=unique)
    if duplicate or not isinstance(record, dict) or set(record) != KEYS:
        raise ValueError("Unexpected keyboard status format")
    for field in KEYS - {"target", "driver", "version"}:
        if type(record[field]) is not int:
            raise ValueError("Invalid status field type")
    if record["schema"] != 1 or record["target"] != "miohere_t9_keyboard":
        raise ValueError("Unrecognized firmware target")
    if not isinstance(record["version"], str) or not re.fullmatch(
        r"MioHere-[0-9]+\.[0-9]+\.[0-9]+", record["version"]
    ):
        raise ValueError("Invalid firmware version")
    if record["driver"] not in ("SSD1306", "SH1106") or record[
        "display_address"
    ] not in (0, 60, 61):
        raise ValueError("Invalid display status")
    for field in ("matrix", "back_gpio", "key_test", "settings", "phone_time"):
        if record[field] not in (0, 1):
            raise ValueError("Invalid status flag")
    if not 0 <= record["keys_seen"] <= (18 + record["back_gpio"]) * record["key_test"]:
        raise ValueError("Invalid physical key count")
    return record


def query(port):
    port.reset_input_buffer()
    if port.write(b"K") != 1:
        raise RuntimeError("USB query failed")
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        line = port.read_until(b"\n", size=301)
        if line.startswith(b"MKEY "):
            return parse(line)
    raise RuntimeError("No keyboard response. Check the selected port and firmware.")


def main():
    import serial
    from serial.tools import list_ports

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--port", required=True, help="Known T9 keyboard CDC port, for example COM8"
    )
    parser.add_argument(
        "--watch", type=int, default=1, choices=range(1, 121), metavar="SECONDS"
    )
    args = parser.parse_args()
    if args.port not in {p.device for p in list_ports.comports()}:
        parser.error("The selected serial port is not present.")
    try:
        with serial.Serial(args.port, 115200, timeout=0.25, write_timeout=1) as port:
            time.sleep(0.25)
            for i in range(args.watch):
                if i:
                    time.sleep(1)
                print(json.dumps(query(port)), flush=True)
    except (ValueError, RuntimeError, serial.SerialException):
        parser.error("No valid keyboard status. Check the firmware and selected port.")


if __name__ == "__main__":
    main()
