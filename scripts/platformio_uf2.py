"""Publish the board's application-only UF2 after PlatformIO packages its DFU."""

from pathlib import Path
import runpy
import os
import re
import subprocess

Import("env")

root = Path(env.subst("$PROJECT_DIR"))
package_uf2 = runpy.run_path(str(root / "scripts/build_firmware.py"))["package_uf2"]
ota = runpy.run_path(str(root / "scripts/package_ota.py"))
package_ota = ota["package_ota"]


def publish_uf2(source, target, env):
    project = Path(env.subst("$PROJECT_DIR"))
    upstream = Path(env.subst("$PROJECT_SRC_DIR")).parent
    if not upstream.is_absolute():
        upstream = project / upstream
    # Fail packaging if the framework library bypassed the build middleware.
    # A successful compile alone did not catch an installed framework copy.
    tools = Path(env.PioPlatform().get_package_dir("toolchain-gccarmnoneeabi")) / "bin"
    suffix = ".exe" if os.name == "nt" else ""
    elf = str(Path(env.subst("$BUILD_DIR")).resolve() / "firmware.elf")
    symbols = subprocess.check_output([str(tools / ("arm-none-eabi-nm" + suffix)), "-C", elf], text=True)
    assembly = subprocess.check_output([str(tools / ("arm-none-eabi-objdump" + suffix)), "-d", "-C", elf], text=True)
    if (" T miohere_ble_pairing_allowed" not in symbols or
            not re.search(r"\bbl(?:\.w)?\s+[0-9a-f]+\s+<miohere_ble_pairing_allowed>", assembly)):
        raise ValueError("Pairing request gate is not linked/called; refusing firmware packaging")
    print("Verified linked pairing request gate and call site")
    handler = re.search(r"(?ms)^[0-9a-f]+ <MyMesh::onChannelDataRecv[^\n]+>:\n(.*?)(?=^[0-9a-f]+ <|\Z)", assembly)
    if (" T miohere_companion_accepting" not in symbols or not handler or
            not re.search(r"\bbl(?:\.w)?\s+[0-9a-f]+\s+<miohere_companion_accepting>",handler.group(1))):
        raise ValueError("Foreground receive gate is not linked/called; refusing firmware packaging")
    print("Verified linked foreground receive gate in radio data handler")

    if env.GetProjectOption("custom_emit_uf2", "true").lower() == "false":
        package_ota(Path(env.subst("$BUILD_DIR")).resolve(), env.subst("$PIOENV"))
        return
    ota["check_uf2_target"](Path(env.subst("$BUILD_DIR")).resolve(),
                            env.subst("$PIOENV"), env.GetProjectOption("custom_uf2_name"))
    package_uf2(
        upstream,
        Path(env.subst("$BUILD_DIR")).resolve(),
        env.GetProjectOption("custom_uf2_name"),
        int(env.GetProjectOption("custom_uf2_family"), 0),
        int(env.GetProjectOption("custom_uf2_app_start"), 0),
        int(env.GetProjectOption("custom_uf2_app_limit"), 0),
    )
    package_ota(Path(env.subst("$BUILD_DIR")).resolve(), env.subst("$PIOENV"))


output = env.Command(
    "$BUILD_DIR/" + ("miohere-miohere_card-ota.zip" if env.GetProjectOption("custom_emit_uf2", "true").lower() == "false" else env.GetProjectOption("custom_uf2_name")),
    ["$BUILD_DIR/${PROGNAME}.hex", "$BUILD_DIR/${PROGNAME}.zip"],
    publish_uf2,
)
env.Depends("buildprog", output)
# Always regenerate metadata from this build's DFU ZIP, including when the
# existing UF2 is already up to date.
env.AlwaysBuild(output)
