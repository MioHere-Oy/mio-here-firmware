"""Keyboard host acceptance. No flashing, live services, or release operations."""

import argparse
import configparser
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

tests = Path(__file__).resolve().parent
root = tests.parents[1]
build = root / ".pio/build"
targets = ("miohere-card", "miohere_t9_companion_ble", "miohere_t9_keyboard")
config = configparser.ConfigParser(interpolation=None)
config.read(root / "platformio.ini")
mesh = root / config["sources"]["meshcore"]
littlefs = (
    root / config["sources"]["framework"] / "libraries/Adafruit_LittleFS/src/littlefs"
)
security = root / "firmware/issuance"
ui = root / "firmware/handheld"
sha = security / "src/security/sha256_hmac.cpp"
nacl = security / "include/ihere/security/tweetnacl"
compiler_flags = [
    "-std=c++17",
    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
    "-D_CRT_SECURE_NO_WARNINGS",
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", type=Path, default=root.parent / "mio-here-app")
    parser.add_argument("--flutter", default="flutter")
    parser.add_argument("--baseline", required=True, type=Path)
    parser.add_argument("--epoch", required=True, type=int)
    args = parser.parse_args()
    app = args.app.resolve(strict=True)
    baseline = args.baseline.resolve(strict=True)
    if baseline.is_relative_to(build.resolve()):
        raise ValueError("Keep the independent baseline outside .pio/build")
    with zipfile.ZipFile(baseline) as archive:
        reference = archive.read("firmware.bin")
    if b"MioHere Card\0" not in reference:
        raise ValueError("Expected an independent Card firmware ZIP")
    flutter = shutil.which(args.flutter)
    if not flutter or not (app / "lib/protocol/handheld_map.dart").is_file():
        raise ValueError("Specify --flutter and a keyboard-aware --app checkout")
    env = dict(os.environ, SOURCE_DATE_EPOCH=str(args.epoch))
    for key in (
        "MIOHERE_REPORT_TEST_CA",
        "MIOHERE_REPORT_TEST_URL",
        "MIOHERE_SERVICE_CONFIG_FILE",
        "MIOHERE_FIRMWARE_BUILD_ROOT",
        "PYTHONOPTIMIZE",
    ):
        env.pop(key, None)
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    report = {"hardware_verified": False, "epoch": args.epoch, "stages": []}
    results = Path(tempfile.mkdtemp(prefix="keyboard-check-", dir=root / ".build"))
    print("Local evidence:", results, flush=True)

    def run(name, *command, cwd=root):
        log = results / (name + ".log")
        print(name, flush=True)
        with log.open("wb") as output:
            proc = subprocess.run(
                list(map(str, command)),
                cwd=cwd,
                env=env,
                stdout=output,
                stderr=subprocess.STDOUT,
            )
        text = log.read_text(encoding="utf8", errors="replace")
        if proc.returncode:
            print(text[-2200:])
            raise RuntimeError(f"Failed {name}. See {log}")
        report["stages"].append(name)
        return text

    def script(name, *params):
        run(name, sys.executable, tests / (name + ".py"), *params)

    for repo, folder in (("firmware", root), ("app", app)):
        report[repo] = run(
            repo + "-revision", "git", "rev-parse", "HEAD", cwd=folder
        ).strip()
        report[repo + "_dirty"] = bool(
            run(repo + "-status", "git", "status", "--porcelain", cwd=folder).strip()
        )
    run("three-targets", "pio", "run", *[arg for t in targets for arg in ("-e", t)])
    script("card_isolation", baseline)
    report["applications"] = {}
    for target in targets:
        with zipfile.ZipFile(build / target / "firmware.zip") as archive:
            binary = archive.read("firmware.bin")
        if (target == targets[0] and binary != reference) or (
            (b"MioHere T9 Keyboard\0" in binary) != (target == targets[2])
        ):
            raise RuntimeError("Target isolation failed")
        report["applications"][target] = {
            "bytes": len(binary),
            "sha256": hashlib.sha256(binary).hexdigest(),
        }
    run("packager", sys.executable, root / "scripts/test_package_ota.py")
    run("core", sys.executable, root / "tests/run_issuance_core_tests.py")
    script("controller")
    script("direct_dispatch", mesh)
    script("wire_timeout")
    script("render")
    with tempfile.TemporaryDirectory(dir=root / ".build") as folder:
        work = Path(folder)
        script("directory", app / "scripts/subscription_material.py", work)

        def c_object(src):
            obj = work / (src.stem + ".o")
            run(
                "cc-" + src.stem,
                "clang",
                "-D_CRT_SECURE_NO_WARNINGS",
                "-I",
                nacl,
                "-c",
                src,
                "-o",
                obj,
            )
            return obj

        def compile_test(name, *sources, extra=()):
            exe = work / (name + ".exe")
            inc = [
                work,
                ui,
                root / "firmware/common",
                security / "include",
                nacl,
                littlefs,
                *extra,
            ]
            run(
                "compile-" + name,
                "clang++",
                *compiler_flags,
                *["-I" + str(p) for p in inc],
                tests / (name + ".cpp"),
                *sources,
                "-o",
                exe,
            )
            return exe

        for name in (
            "input",
            "avatars",
            "business",
            "clock",
            "status",
            "area",
            "directory",
            "storage",
        ):
            source = (
                [ui / "Input.cpp", ui / "Avatars.cpp"]
                if name in ("input", "avatars")
                else [sha]
                if name == "storage"
                else []
            )
            run("run-" + name, compile_test(name, *source))
        run(
            "littlefs",
            compile_test(
                "checked_file",
                c_object(littlefs / "lfs.c"),
                c_object(littlefs / "lfs_util.c"),
            ),
        )
        run("report", compile_test("report"), work / "report.bin")
        grant = compile_test(
            "grant", sha, c_object(security / "src/security/tweetnacl/tweetnacl.c")
        )
        decoder = compile_test("map", sha)
        run("map-boundaries", decoder)
        tmap = app / "third_party/tmap"
        extractor = compile_test(
            "tmap_fixture",
            *[
                tmap / "src" / s
                for s in ("reader.cpp", "search.cpp", "unified_reader.cpp")
            ],
            extra=[tmap / "include", tmap / "src"],
        )
        source = app / "assets/maps/helsinki.tmap"
        expected = json.loads(
            source.with_name("helsinki.SOURCE.json").read_text(encoding="utf8")
        )["tmap_sha256"]
        with source.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != expected:
                raise ValueError("Helsinki fixture mismatch. Check Git LFS.")
        run("analyze", flutter, "analyze", "--no-pub", "lib", cwd=app)
        for zoom in (12, 14):
            tile = work / str(zoom)
            tile.mkdir()
            run(f"extract-{zoom}", extractor, source, int(zoom == 14), cwd=tile)
            cmd = [
                flutter,
                "test",
                "--no-pub",
                "-r",
                "expanded",
                "--dart-define=T9_HELSINKI_FIXTURE=" + tile.as_posix(),
                "--dart-define=DETAIL=" + str(zoom == 14).lower(),
            ]
            if zoom == 12:
                cmd.extend(
                    [
                        "--dart-define=T9_OTA_BUILD_ROOT=" + build.as_posix(),
                        "--dart-define=T9_REPORT_VECTOR="
                        + (work / "report.bin").as_posix(),
                        "--dart-define=T9_PUBLIC_TEST_VECTOR="
                        + (work / "grant.bin").as_posix(),
                    ]
                )
            else:
                cmd.append("test/handheld_map_test.dart")
            log = run(f"flutter-{zoom}", *cmd, cwd=app)
            if zoom == 12:
                report["flutter_summary"] = log.strip().splitlines()[-1]
                report["skipped"] = re.findall(r"(?m)^\s*Skip: (.+)$", log)
                run("grant", grant, work / "grant.bin")
            run(f"map-{zoom}", decoder, tile / "map.bin")
    (results / "host-pass.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf8"
    )
    print(report["flutter_summary"])
    print("Host checks passed. Physical acceptance pending.")


if __name__ == "__main__":
    main()
