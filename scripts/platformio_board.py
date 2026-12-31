"""Stage local board sources before PlatformIO scans MeshCore's sources."""

from pathlib import Path
import filecmp
import shutil
import runpy
import os

Import("env")

project_root = Path(env.subst("$PROJECT_DIR"))
if os.environ.get('MIOHERE_PAIRING_TRACE') == '1':
    env.Append(CPPDEFINES=['MIOHERE_PAIRING_TRACE'])
issued_profile = env.subst("$PIOENV") in ("miohere-card", "miohere_t9_keyboard")
if issued_profile and env.GetProjectOption("custom_factory_receipt", "0") != "1":
    raise ValueError("Card and keyboard T9 must retain V1 issuance receipts")
if env.GetProjectOption("custom_factory_receipt", "0") == "1":
    if not issued_profile:
        raise ValueError("Unsupported factory receipt board")
    env.Append(CPPDEFINES=["MIOHERE_FACTORY_RECEIPT_V1"])
upstream = Path(env.subst("$PROJECT_SRC_DIR")).parent
if not upstream.is_absolute():
    upstream = project_root / upstream
runpy.run_path(str(project_root / 'scripts/interest_profile.py'))['apply_profile'](upstream)
runpy.run_path(str(project_root / 'scripts/private_tag_profile.py'))['apply_profile'](upstream)
runpy.run_path(str(project_root / 'scripts/direct_profile.py'))['apply_profile'](upstream)
runpy.run_path(str(project_root / 'scripts/business_profile.py'))['apply_profile'](upstream)
runpy.run_path(str(project_root / 'scripts/event_delivery_profile.py'))['apply_profile'](upstream)
runpy.run_path(str(project_root / 'scripts/pairing_profile.py'))['install'](env, project_root, upstream)
env.Append(CPPPATH=[str(project_root/'firmware/issuance/include'),
                   str(project_root/'firmware/issuance/include/ihere/security/tweetnacl'),
                   str(project_root/'.pio/libdeps'/env.subst('$PIOENV')/'Crypto')])
env.Append(CXXFLAGS=['-std=gnu++17'])
env.BuildSources('$BUILD_DIR/miohere-issuance', str(project_root/'firmware/issuance/src'))
env.BuildSources('$BUILD_DIR/miohere-issuance-arduino', str(project_root/'firmware/issuance/arduino'))

board_source = env.GetProjectOption("custom_board_source")
if board_source:
    source = Path(env.subst("$PROJECT_DIR")) / board_source
    if not source.is_dir():
        raise ValueError(f"Missing board source directory: {source}")
    variant = Path(env.subst("$PROJECT_SRC_DIR")).parent / "variants" / source.parent.name
    for path in source.rglob("*"):
        if not path.is_file():
            continue
        target = variant / path.relative_to(source)
        if not target.is_file() or not filecmp.cmp(path, target, shallow=False):
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
