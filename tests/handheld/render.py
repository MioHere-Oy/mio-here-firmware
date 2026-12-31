"""Render the firmware's real 128x64 U8g2 framebuffer without hardware."""

from pathlib import Path
from PIL import Image
import subprocess
import re

root = Path(__file__).resolve().parents[2]
src = root / ".pio/libdeps/miohere_t9_keyboard/U8g2/src"
out = root / ".build/panel-render"
out.mkdir(parents=True, exist_ok=True)
fonts = (src / "clib/u8g2_fonts.c").read_bytes()
font = re.search(rb'const uint8_t u8g2_font_6x10_tf\[2000\].*?";\r?\n', fonts, re.S)
compact = re.search(rb'const uint8_t u8g2_font_5x8_tf\[\d+\].*?";\r?\n', fonts, re.S)
assert font and compact
(out / "font.c").write_bytes(b'#include "u8g2.h"\n' + font.group() + compact.group())
units = "u8g2_setup u8g2_buffer u8g2_bitmap u8g2_box u8g2_circle u8g2_font u8g2_hvline u8g2_ll_hvline u8g2_intersection u8g2_kerning u8x8_8x8 u8x8_display u8x8_setup u8x8_string u8x8_cad u8x8_capture u8x8_gpio u8x8_byte u8x8_u16toa".split()
units = [src / "clib" / (u + ".c") for u in units] + [out / "font.c"]
subprocess.run(
    ["clang", "-I", str(src / "clib"), "-c", *map(str, units)], cwd=out, check=True
)
exe = out / "render.exe"
subprocess.run(
    [
        "clang++",
        "-std=c++17",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
        "-I",
        str(src),
        "-I",
        str(root / "firmware/handheld"),
        "-I",
        str(root / "firmware/common"),
        "-I",
        str(root / "firmware/issuance/include"),
        str(root / "tests/handheld/render.cpp"),
        str(root / "firmware/handheld/Avatars.cpp"),
        *[u.stem + ".o" for u in units],
        "-o",
        str(exe),
    ],
    cwd=out,
    check=True,
)
subprocess.run([str(exe)], cwd=out, check=True)


samples = "home node chat mixed compose heat frog long routing conflict schedule traffic".split()


def render_gallery(samples, filename):
    height = 74 * ((len(samples) + 1) // 2)
    gallery = Image.new("RGB", (276, height), "#464948")
    for i, name in enumerate(samples):
        pixels = (out / (name + ".raw")).read_bytes()
        assert len(pixels) == 1024 and any(pixels)
        x0 = 6 + 136 * (i % 2)
        y0 = 5 + 74 * (i // 2)
        for y in range(64):
            for x in range(128):
                on = pixels[x + 128 * (y // 8)] & (1 << (y % 8))
                gallery.putpixel(
                    (x0 + x, y0 + y), (238, 255, 250) if on else (10, 13, 15)
                )
    gallery.resize((1104, 4 * height), Image.Resampling.NEAREST).save(out / filename)


render_gallery(samples, "gallery.png")
render_gallery([f"menu{i}{lang}" for i in range(4) for lang in range(2)], "menu.png")
