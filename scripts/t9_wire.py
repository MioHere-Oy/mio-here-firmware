"""Bound master transfers in the pinned Adafruit Wire copy for keyboard T9."""

from pathlib import Path
import re


def bounded_master(source):
    pattern = r"while\((!_p_twim->EVENTS_[A-Z]+(?: && !_p_twim->EVENTS_ERROR)?)\);"
    for signature, failure in (
        (
            "uint8_t TwoWire::requestFrom(uint8_t address, size_t quantity, bool stopBit)",
            0,
        ),
        ("uint8_t TwoWire::endTransmission(bool stopBit)", 4),
    ):
        start = source.index(signature + "\n{") + len(signature) + 2
        end = source.index("\n}", start)
        body = source[start:end]
        # A single deadline covers START, payload, STOP or SUSPEND. On timeout
        # disable EasyDMA before returning and reset stale completion flags.
        guard = """
  const uint32_t transferStart = micros();
  auto timedOut = [&]() {
    if (uint32_t(micros() - transferStart) < 15000u) return false;
    end();
    _p_twim->EVENTS_ERROR = 0;
    _p_twim->ERRORSRC = _p_twim->ERRORSRC;
    _p_twim->EVENTS_STOPPED = _p_twim->EVENTS_SUSPENDED = 0;
    _p_twim->EVENTS_RXSTARTED = _p_twim->EVENTS_TXSTARTED = 0;
    _p_twim->EVENTS_LASTRX = _p_twim->EVENTS_LASTTX = 0;
    begin();
    return true;
  };
"""
        body, count = re.subn(
            pattern, rf"while(\1) {{ if (timedOut()) return {failure}; }}", body
        )
        if count != 4:
            raise ValueError("Unexpected nRF52 Wire master waits")
        source = source[:start] + guard + body + source[end:]
    return source


def install(env, root):
    framework = root / Path(env.subst(env.GetProjectOption("custom_pairing_framework")))
    original = framework / "libraries/Wire/Wire_nRF52.cpp"
    source = original.read_text(encoding="utf-8")
    output = root / ".build/miohere-pairing/miohere_t9_keyboard/Wire_nRF52.cpp"
    patched = bounded_master(source)
    if not output.exists() or output.read_text(encoding="utf-8") != patched:
        output.write_text(patched, encoding="utf-8")

    def middleware(buildenv, node):
        path = Path(node.srcnode().get_abspath())
        if path.name != original.name or path.resolve() == output.resolve():
            return node
        if path.read_text(encoding="utf-8") != source:
            raise ValueError("Installed Wire differs from pinned source")
        print("Keyboard T9: bounded Wire master transfers")
        return buildenv.File(str(output))

    env.AddBuildMiddleware(middleware)
