"""Compile the actual keyboard controller and V2 codec against host I/O."""

from pathlib import Path
import tempfile
import subprocess
import shutil

root = Path(__file__).resolve().parents[2]
board = root / "boards/t9_keyboard"
crypto = root / ".pio/libdeps/miohere_t9_keyboard/Crypto"
core = root / "firmware/issuance"
tests = root / "tests/handheld"
with tempfile.TemporaryDirectory() as folder:
    out = Path(folder)
    for file in ["Handheld.cpp", "RadioActions.inc", "LocalStore.h"]:
        shutil.copyfile(board / "source" / file, out / file)
    for file in [
        "AreaReceiver.h",
        "InternalFileSystem.h",
        "MyMesh.h",
        "Panel.h",
        "T9Catalog.h",
        "target.h",
        "SHA256.h",
    ]:
        (out / file).write_text('#include "controller_host.h"\n', encoding="utf8")
    includes = [
        out,
        tests,
        board,
        root / "firmware/common",
        root / "firmware/handheld",
        core / "include",
        crypto,
    ]
    sources = [
        tests / "controller.cpp",
        root / "firmware/handheld/Avatars.cpp",
        root / "firmware/handheld/Input.cpp",
        core / "src/security/private_tag_protocol.cpp",
        core / "src/security/sha256_hmac.cpp",
    ]
    sources.extend(
        crypto / (name + ".cpp")
        for name in [
            "AuthenticatedCipher",
            "Cipher",
            "ChaCha",
            "ChaChaPoly",
            "Poly1305",
            "Crypto",
        ]
    )
    exe = out / "controller.exe"
    subprocess.run(
        [
            "clang++",
            "-std=c++17",
            "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
            "-D_CRT_SECURE_NO_WARNINGS",
            *["-I" + str(i) for i in includes],
            *map(str, sources),
            "-o",
            str(exe),
        ],
        cwd=out,
        check=True,
    )
    subprocess.run([str(exe)], cwd=out, check=True, timeout=20)
