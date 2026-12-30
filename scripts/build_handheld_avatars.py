"""Compile the pinned App catalog and OFL Noto Emoji into OLED glyphs."""

from collections import Counter
import argparse
import hashlib
import json
from pathlib import Path
import freetype
import uharfbuzz as hb

ROOT = Path(__file__).resolve().parents[1]
FONT_SHA = "de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551"


def table(source, name):
    rows = source.split("const " + name + " = <String>[\n")[1].split("];")[0]
    return [
        json.loads(line.strip().rstrip(",").replace(r"\$", "$"))
        for line in rows.splitlines()
    ]


def numbers(name, values, kind="uint8_t"):
    yield f"static constexpr {kind} {name}[] = {{"
    for i in range(0, len(values), 24):
        yield ",".join(map(str, values[i : i + 24])) + ","
    yield "};"


def strings(name, rows, stride):
    data = bytearray()
    index = []
    for i, row in enumerate(rows):
        if b"\0" in row:
            raise ValueError("Embedded NUL in catalog")
        if i % stride == 0:
            index.append(len(data))
        data.extend(row)
        data.append(0)
    if len(data) > 65535:
        raise ValueError("Catalog offsets no longer fit in 16 bits")
    yield from numbers(name, data)
    yield from numbers(name + "Index", index, "uint16_t")


def compress(names):
    # Reserve zero for record boundaries. Tokens always reference earlier
    # symbols. Limit nesting to the fixed decoder stack on the device.
    raw = [s.encode() for s in names]
    if any(not s or len(s) >= 64 for s in raw):
        raise ValueError("Name exceeds OLED decoder capacity")
    alphabet = sorted(set(b"".join(raw)))
    if not 0 < len(alphabet) < 255:
        raise ValueError("Unexpected name alphabet")
    lookup = {b: i + 1 for i, b in enumerate(alphabet)}
    rows = [bytes(lookup[b] for b in row) for row in raw]
    pairs = []
    depth = [0] * (len(alphabet) + 1)
    while len(depth) < 256:
        counts = Counter(pair for row in rows for pair in zip(row, row[1:]))
        candidate = next(
            (
                pair
                for pair, n in counts.most_common()
                if n > 2 and max(depth[x] for x in pair) < 15
            ),
            None,
        )
        if candidate is None:
            break
        code = bytes([len(depth)])
        rows = [row.replace(bytes(candidate), code) for row in rows]
        depth.append(1 + max(depth[x] for x in candidate))
        pairs.extend(candidate)
    yield from numbers("nameAlphabet", [0] + alphabet)
    yield from numbers("namePairs", pairs)
    yield from strings("packedNames", rows, 8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("catalog", type=Path)
    parser.add_argument(
        "--reference", type=Path, help="Write unpacked host regression vector"
    )
    args = parser.parse_args()
    data = args.font.read_bytes()
    if hashlib.sha256(data).hexdigest() != FONT_SHA:
        raise ValueError("Unexpected Noto Emoji font")
    source = args.catalog.read_text(encoding="utf8")
    icons, en, fi, groups = [
        table(source, n)
        for n in (
            "nodeAvatars",
            "nodeAvatarNamesEn",
            "nodeAvatarNamesFi",
            "nodeAvatarGroups",
        )
    ]
    if not len(icons) == len(en) == len(fi) == len(groups) == 1850:
        raise ValueError("Avatar catalog size changed")
    font = hb.Font(hb.Face(data))
    face = freetype.Face(str(args.font))
    rows = []
    reference = bytearray()
    for index, icon in enumerate(icons):
        buf = hb.Buffer()
        buf.add_str(icon or "#")
        buf.guess_segment_properties()
        hb.shape(font, buf)
        ids = [g.codepoint for g in buf.glyph_infos if g.codepoint and g.codepoint != 3]
        if len(ids) != 1:
            raise ValueError((index, icon, ids))
        for px in range(30, 8, -1):
            face.set_pixel_sizes(0, px)
            face.load_glyph(
                ids[0], freetype.FT_LOAD_RENDER | freetype.FT_LOAD_NO_HINTING
            )
            bitmap = face.glyph.bitmap
            if max(bitmap.width, bitmap.rows) <= 16:
                break
        bits = bytearray(32)
        pixels = bitmap.buffer
        for y in range(bitmap.rows):
            for x in range(bitmap.width):
                if pixels[y * bitmap.pitch + x] >= 92:
                    col = x + (16 - bitmap.width) // 2
                    row = y + (16 - bitmap.rows) // 2
                    bits[row * 2 + col // 8] |= 1 << (col % 8)
        if not any(bits):
            raise ValueError(("blank glyph", index))
        reference.extend(bits)
        for value in (en[index], fi[index], icon):
            reference.extend(value.encode("utf8") + bytes([0]))
        rows.append("{" + ",".join(map(str, bits)) + "},")
    output = ROOT / "firmware/handheld/AvatarData.inc"
    unique = dict.fromkeys(rows)
    bank = {row: i for i, row in enumerate(unique)}
    lines = [
        "// Generated by scripts/build_handheld_avatars.py. Google LLC, OFL 1.1.",
        "// Names and IDs from the MioHere App catalog, Unicode License V3.",
        "static constexpr uint8_t pictures[][32] = {",
        *unique,
        "};",
    ]
    lines.extend(numbers("pictureIndex", [bank[row] for row in rows], "uint16_t"))
    lines.extend(compress(en + fi))
    lines.extend(strings("tokens", [s.encode() for s in icons], 1))
    ordered = sorted(range(1, len(icons)), key=lambda i: icons[i].encode())
    lines.append(
        "static const uint16_t ordered[] = {" + ",".join(map(str, ordered)) + "};"
    )
    starts = [i for i, g in enumerate(groups) if not i or groups[i - 1] != g]
    lines.append(
        "static const uint16_t groups[] = {" + ",".join(map(str, starts)) + "};"
    )
    if args.reference:
        args.reference.write_bytes(reference)
        print("Unpacked catalog SHA-256", hashlib.sha256(reference).hexdigest())
    output.write_text("\n".join(lines) + "\n", encoding="utf8")
    print(len(rows), "entries,", len(starts), "group boundaries")


if __name__ == "__main__":
    main()
