"""Build the T9 board overlay on the pinned upstream Companion sources."""

import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tarfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[1]
REVISION = "81dbae592ffad40b4212bc0b37e82b38da08f4bc"
ARCHIVE_SHA256 = "99d015a39abd4abe6046641ea5fcae754c7f096212384ac18a9f57d7bd40f97d"
ARCHIVE_URL = f"https://codeload.github.com/meshcore-dev/MeshCore/zip/{REVISION}"
FRAMEWORK_REVISION = "d541301665b40959682252911e57b11df3ee651a"
FRAMEWORK_BUILD_SHA256 = "68c29e4c02f6c545cff013e5e9b4316e8c8b0a0a277f79699a2135caa3fc8175"
FRAMEWORK_BUILD_PATHS = {"boards.txt", "cores", "libraries", "package.json", "platform.txt"}
FRAMEWORK_SUBMODULES = {"Adafruit_TinyUSB_Arduino", "Adafruit_nRFCrypto"}


def fetch(archive, url, digest=None):
    if not archive.exists():
        temp = archive.with_suffix(archive.suffix + ".partial")
        print(f"Fetching {url}", flush=True)
        with urllib.request.urlopen(url, timeout=90) as response, temp.open("wb") as output:
            shutil.copyfileobj(response, output)
        if digest and hashlib.sha256(temp.read_bytes()).hexdigest() != digest:
            raise SystemExit(f"Downloaded archive SHA-256 does not match the pin: {url}")
        temp.replace(archive)
    if digest and hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Archive SHA-256 does not match the pin: {archive}")


def dependency(cache, repository, ref, suffix, digest=None):
    name = repository.rsplit("/", 1)[-1]
    archive = cache / f"{name}-{ref}.{suffix}"
    url_kind = "tar.gz" if suffix == "tgz" else "zip"
    source = cache / f"{name}-{ref}"
    fetch(archive, f"https://codeload.github.com/{repository}/{url_kind}/{ref}", digest)
    if suffix == "tgz":
        with tarfile.open(archive) as pinned:
            pinned.extractall(cache, filter="data")
    else:
        with zipfile.ZipFile(archive) as pinned:
            pinned.extractall(cache)
    return source


def framework_build_digest(source):
    digest = hashlib.sha256()
    for path in sorted(source.rglob("*"), key=lambda p: p.relative_to(source).as_posix()):
        relative = path.relative_to(source)
        if (relative.parts[0] in FRAMEWORK_BUILD_PATHS
                and not FRAMEWORK_SUBMODULES.intersection(relative.parts) and path.is_file()):
            digest.update(relative.as_posix().encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def framework_source(cache):
    source = cache / f"Adafruit_nRF52_Arduino-{FRAMEWORK_REVISION}"
    if framework_build_digest(source) != FRAMEWORK_BUILD_SHA256:
        url = f"https://codeload.github.com/meshcore-dev/Adafruit_nRF52_Arduino/tar.gz/{FRAMEWORK_REVISION}"
        print(f"Fetching framework build sources from {url}", flush=True)
        with urllib.request.urlopen(url, timeout=90) as response, tarfile.open(fileobj=response, mode="r|gz") as pinned:
            for item in pinned:
                # PlatformIO supplies host tools; the T9 supplies its own variant.
                # Git archives are ordered, with all required paths before tools/.
                parts = item.name.split("/")
                if parts[1:2] == ["tools"]:
                    break
                if parts[0] == source.name and parts[1:2] and parts[1] in FRAMEWORK_BUILD_PATHS:
                    pinned.extract(item, cache, filter="data")
    if framework_build_digest(source) != FRAMEWORK_BUILD_SHA256:
        raise SystemExit(f"Framework build source SHA-256 does not match the pin: {source}")
    return source


def prepare_dependencies(build):
    cache = build / "deps"
    cache.mkdir(exist_ok=True)
    framework = framework_source(cache)
    # Source archives omit Git submodules; use the exact pins from the framework tree.
    for library, commit, digest in (
        ("Adafruit_TinyUSB_Arduino", "7b30ff9e144c1364fcf5db0a491d5dbd3a3660ce",
         "06343767966c5caa66cbe3e621c46c84573130161dd4369278d5b4669bbec819"),
        ("Adafruit_nRFCrypto", "2be11062ac56cf75a9a8b8ed087ad495421403f4",
         "fb45ae8d1f2ee8e156cc20c0a112524e2f44d852bc73652a9885d0eaac215216"),
    ):
        path = dependency(cache, f"adafruit/{library}", commit, "zip", digest)
        shutil.copytree(path, framework / "libraries" / library, dirs_exist_ok=True)
    dependency(cache, "jgromes/RadioLib", "6d8934836678d8894e3d556550475b37dce3e2b6", "tgz",
               "f282d20332432989dfc790e7e958f46bdd7b61a6bc7afe32d996ba65afe22fb7")
    dependency(cache, "oltaco/CustomLFS", "0.2.3", "zip",
               "3bdcee687f1a256dc09afa550eb634feb8c679ca1f58a71238c79b5f3d34fde8")


def verify_uf2(image, application, family_id, app_start, app_limit):
    """Check the programmed byte range against the independently packed DFU image."""
    if not image or len(image) % 512:
        raise ValueError("UF2 must contain complete 512-byte blocks.")
    block_count = len(image) // 512
    address = app_start
    payload = bytearray()
    for index in range(block_count):
        block = image[index * 512:(index + 1) * 512]
        first, second, flags, target, size, number, total, family = struct.unpack_from(
            "<8I", block
        )
        if (first, second, struct.unpack_from("<I", block, 508)[0]) != (
            0x0A324655, 0x9E5D5157, 0x0AB16F30
        ):
            raise ValueError(f"Invalid UF2 magic in block {index}.")
        if (flags != 0x2000 or family != family_id or number != index
                or total != block_count or size != 256 or target != address
                or target + size > app_limit):
            raise ValueError(f"Invalid application UF2 layout in block {index}.")
        payload.extend(block[32:32 + size])
        address += size
    padding = payload[len(application):]
    if (not application or payload[:len(application)] != application
            or len(padding) >= 256 or any(byte != 0xFF for byte in padding)):
        raise ValueError("UF2 bytes differ from the built DFU application.")


def package_uf2(source, output, name, family, app_start, app_limit):
    image = output / name
    temporary = image.with_suffix(".uf2.tmp")
    subprocess.run([
        sys.executable, str(source / "bin/uf2conv/uf2conv.py"),
        "-f", hex(family), "-c", str(output / "firmware.hex"),
        "-o", str(temporary),
    ], check=True)
    with zipfile.ZipFile(output / "firmware.zip") as dfu:
        verify_uf2(temporary.read_bytes(), dfu.read("firmware.bin"),
                   family, app_start, app_limit)
    temporary.replace(image)
    print(f"Verified application UF2: {image}", flush=True)


def prepare_sources():
    build = ROOT / ".build"
    build.mkdir(exist_ok=True)
    source = build / f"MeshCore-{REVISION}"
    archive = build / f"MeshCore-{REVISION}.zip"
    fetch(archive, ARCHIVE_URL, ARCHIVE_SHA256)

    with zipfile.ZipFile(archive) as pinned:
        pinned.extractall(build)
    prepare_dependencies(build)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepare", action="store_true", help="Only stage pinned sources.")
    parser.add_argument("-e", "--environment", help="PlatformIO environment to build.")
    args = parser.parse_args()
    prepare_sources()
    if args.prepare:
        print("Pinned sources ready. Build from the project root with pio run.", flush=True)
        return 0
    pio = shutil.which("pio") or shutil.which("platformio")
    if not pio:
        raise SystemExit("PlatformIO Core (pio) must be on PATH.")
    command = [pio, "run", "-d", str(ROOT)]
    if args.environment:
        command.extend(["-e", args.environment])
    return subprocess.call(command)


if __name__ == "__main__":
    raise SystemExit(main())
