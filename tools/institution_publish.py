"""Offline signing for the MioHere institutional announcement protocol."""

import argparse
import hashlib
import json
import os
import sqlite3
import struct
import sys
import time
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey


GRANT_DOMAIN = b"MioHere.publisher.v1\0"
ANNOUNCEMENT_DOMAIN = b"MioHere.announcement.v1\0"


def load_private(path):
    return Ed25519PrivateKey.from_private_bytes(bytes.fromhex(path.read_text("ascii")))


def keygen(args):
    key = Ed25519PrivateKey.generate()
    fd = os.open(args.private_key, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w", encoding="ascii") as handle:
        handle.write(key.private_bytes_raw().hex() + "\n")
    print(key.public_key().public_bytes_raw().hex())


def authorize(args):
    root = load_private(args.root_key)
    root_public = root.public_key().public_bytes_raw()
    publisher = bytes.fromhex(args.publisher_public_key)
    if len(publisher) != 32 or publisher == root_public:
        raise ValueError("Use a separate 32-byte publisher public key.")
    if not 0 < args.not_before < args.not_after <= 0xFFFFFFFF:
        raise ValueError("Use an increasing validity window in unsigned Unix seconds.")
    window = struct.pack("<II", args.not_before, args.not_after)
    grant = {
        "public_key": publisher.hex(),
        "not_before": args.not_before,
        "not_after": args.not_after,
        "signature": root.sign(GRANT_DOMAIN + root_public + publisher + window).hex(),
    }
    print(json.dumps(grant, indent=2))


def reserve_sequence(database, publisher):
    connection = sqlite3.connect(database, isolation_level="IMMEDIATE")
    try:
        with connection:
            connection.execute(
                "CREATE TABLE IF NOT EXISTS sequences "
                "(publisher BLOB PRIMARY KEY, last INTEGER NOT NULL)"
            )
            sequence, = connection.execute(
                "INSERT INTO sequences VALUES (?, 1) "
                "ON CONFLICT DO UPDATE SET last = last + 1 RETURNING last",
                (publisher,),
            ).fetchone()
            if sequence > 0xFFFFFFFF:
                raise ValueError("Publisher sequence exhausted. Rotate the publisher key.")
    finally:
        connection.close()
    return sequence


def sign(args):
    key = load_private(args.publisher_key)
    public = key.public_key().public_bytes_raw()
    publisher_id = hashlib.sha256(public).digest()[:16]
    body = args.text.encode("utf-8")
    if not 1 <= len(body) <= 72:
        raise ValueError("Announcement text must occupy 1 to 72 UTF-8 bytes.")
    issued_at = int(time.time())
    output = args.output.open("xb")
    try:
        with output:
            sequence = reserve_sequence(args.sequence_db, public)
            header = b"IH\x01\x03" + publisher_id + struct.pack("<IIB", issued_at, sequence, len(body))
            data = header + body
            payload = data + key.sign(ANNOUNCEMENT_DOMAIN + data)
            output.write(payload)
    except (ValueError, OSError, sqlite3.Error):
        args.output.unlink(missing_ok=True)
        raise
    print(payload.hex())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    generate = commands.add_parser("keygen", help="Create an Ed25519 key and print its public key.")
    generate.add_argument("private_key", type=Path)
    generate.set_defaults(run=keygen)
    issue = commands.add_parser("authorize", help="Sign a publisher grant and print its JSON.")
    issue.add_argument("--root-key", required=True, type=Path)
    issue.add_argument("--publisher-public-key", required=True)
    issue.add_argument("--not-before", required=True, type=int)
    issue.add_argument("--not-after", required=True, type=int)
    issue.set_defaults(run=authorize)
    announce = commands.add_parser("sign", help="Produce a signed announcement and print its hex.")
    announce.add_argument("--publisher-key", required=True, type=Path)
    announce.add_argument("--sequence-db", required=True, type=Path)
    announce.add_argument("--text", required=True)
    announce.add_argument("--output", required=True, type=Path)
    announce.set_defaults(run=sign)
    args = parser.parse_args()
    try:
        args.run(args)
    except (ValueError, OSError, sqlite3.Error) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
