"""Compile a reviewed, signed, public directory for the keyboard build only."""

import hashlib
import json
import re
import struct
from pathlib import Path
from urllib.parse import urlsplit


def require(value):
    if not value:
        raise ValueError("Invalid T9 directory material")


def unique(items):
    require(len(items) == len(dict(items)))
    return dict(items)


def load(path):
    raw = Path(path).read_bytes()
    require(len(raw) <= 256 * 1024)
    return json.loads(raw.decode("utf-8"), object_pairs_hook=unique)


def canonical(obj):
    return json.dumps(
        obj, ensure_ascii=False, separators=(",", ":"), sort_keys=True
    ).encode()


def binary(value, size):
    require(isinstance(value, str) and re.fullmatch("[0-9a-f]{%d}" % (2 * size), value))
    return bytes.fromhex(value)


def window(obj):
    lo, hi = obj["not_before"], obj["not_after"]
    require(type(lo) is int and type(hi) is int and 0 <= lo < hi <= 0xFFFFFFFF)
    return lo, hi


def verify(key, domain, payload, signature):
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey

    Ed25519PublicKey.from_public_bytes(key).verify(signature, domain + b"\0" + payload)


def approved(package, issuer):
    require(
        set(package)
        == {
            "type",
            "version",
            "identity",
            "identity_signature",
            "publishers",
            "endorsements",
        }
    )
    require(
        package["type"] == "miohere.institution-subscription"
        and type(package["version"]) is int
        and package["version"] == 1
    )
    identity = package["identity"]
    require(
        set(identity) - {"description"}
        == {
            "schema",
            "name",
            "public_key",
            "not_before",
            "not_after",
            "serial",
            "website",
        }
    )
    require(type(identity["schema"]) is int and identity["schema"] == 1)
    name, description = identity["name"], identity.get("description", "")
    require(
        isinstance(name, str)
        and name.strip()
        and len(name.encode()) <= 32
        and all(c.isprintable() for c in name)
    )
    require(
        isinstance(description, str)
        and len(description) <= 4000
        and len(description.encode()) <= 8192
        and "\0" not in description
    )
    require(isinstance(identity["serial"], str) and 1 <= len(identity["serial"]) <= 120)
    site = identity["website"]
    require(
        isinstance(site, str)
        and len(site) <= 512
        and (not site or (urlsplit(site).scheme == "https" and urlsplit(site).hostname))
    )
    root = binary(identity["public_key"], 32)
    require(root != issuer)
    lo, hi = window(identity)
    signed = canonical(identity)
    verify(
        root, b"miohere.identity.v1", signed, binary(package["identity_signature"], 64)
    )
    anchors = []
    claims = package["endorsements"]
    require(isinstance(claims, list) and 1 <= len(claims) <= 16)
    for proof in claims:
        require(set(proof) == {"claim", "signature"})
        claim = proof["claim"]
        require(
            set(claim)
            == {
                "schema",
                "serial",
                "not_before",
                "not_after",
                "issuer_key_id",
                "identity_sha256",
            }
        )
        require(
            type(claim["schema"]) is int
            and claim["schema"] == 1
            and isinstance(claim["serial"], str)
        )
        require(claim["identity_sha256"] == hashlib.sha256(signed).hexdigest())
        if claim["issuer_key_id"] != hashlib.sha256(issuer).hexdigest():
            continue
        verify(
            issuer,
            b"miohere.endorsement.v1",
            canonical(claim),
            binary(proof["signature"], 64),
        )
        anchors.append(window(claim))
    require(len(anchors) == 1)
    start, end = anchors[0]
    publishers = package["publishers"]
    require(isinstance(publishers, list) and 1 <= len(publishers) <= 16)
    for pub in publishers:
        require(set(pub) == {"public_key", "not_before", "not_after", "signature"})
        key = binary(pub["public_key"], 32)
        require(key not in (issuer, root))
        a, b = window(pub)
        require(max(a, start, lo) < min(b, end, hi))
        msg = root + key + struct.pack("<II", a, b)
        sig = binary(pub["signature"], 64)
        verify(root, b"MioHere.publisher.v1", msg, sig)
        raw = (
            msg
            + sig
            + struct.pack("<II", lo, hi)
            + bytes([len(name.encode())])
            + name.encode()
        )
        yield key, raw, start, end, description.encode()


def header(pin=None, directory=None):
    require(bool(pin) == bool(directory))
    lines = ["#pragma once", '#include "OfflineDirectory.h"', "namespace handheld {"]
    rows = []
    seen = set()
    total = 0
    if pin:
        issuer = binary(pin, 32)
        paths = sorted(Path(directory).glob("*.miohere-subscription"))
        require(1 <= len(paths) <= 16)
        for path in paths:
            for key, raw, start, end, desc in approved(load(path), issuer):
                require(key not in seen and len(rows) < 16)
                seen.add(key)
                total += len(raw) + len(desc) + 32
                require(total <= 16384)
                n = len(rows)
                lines.append(
                    "static constexpr uint8_t material%d[]={%s};"
                    % (n, ",".join(map(str, raw)))
                )
                # Hex escapes only. Never insert untrusted text into C++ syntax.
                lines.append(
                    'static constexpr char about%d[]="%s";'
                    % (n, "".join("\\x%02x" % c for c in desc))
                )
                rows.append(
                    "{material%d,sizeof(material%d),%du,%du,about%d}"
                    % (n, n, start, end, n)
                )
    lines.append(
        "static constexpr DirectoryEntry catalog[]={" + ",".join(rows or ["{}"]) + "};"
    )
    lines.append("static constexpr unsigned catalogCount=%d;" % len(rows))
    lines.append("}")
    return "\n".join(lines) + "\n"
