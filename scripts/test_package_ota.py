"""Keep OTA metadata tied to the actual compiled application."""
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
from package_ota import BOARDS, application_version, check_keyboard_target, check_uf2_target, check_receipt_target


FIELDS = (b'maintenance.identify.json maintenance.status.json maintenance.receipt.json '
          b'"manifest_hash" "payload_hash" STORAGE_MISMATCH READBACK_FAILED')
CARD = b'MioHere Card\x00,"board":"miohere_card","receipt_schema":1'
KEYBOARD = b',"board":"miohere_t9","variant":"keyboard","receipt_schema":1'


class ApplicationVersionTests(unittest.TestCase):
    def test_only_current_product_targets(self):
        self.assertEqual(set(BOARDS), {"miohere-card", "miohere_t9_keyboard"})

    def test_public_receipt_profiles(self):
        check_receipt_target(b"legacy", "miohere_t9")
        for board, tag in (("miohere_card", CARD), ("miohere_t9_keyboard", KEYBOARD)):
            check_receipt_target(FIELDS + tag, board)
            for invalid in (FIELDS, FIELDS + CARD + KEYBOARD, tag,
                            FIELDS.replace(b"payload_hash", b"") + tag):
                with self.assertRaises(ValueError):
                    check_receipt_target(invalid, board)
            with self.assertRaises(ValueError):
                check_receipt_target(FIELDS + tag, "miohere_t9")

    def test_keyboard_target_is_not_inferred_from_t9_family(self):
        keyboard = b"MioHere T9\x00MioHere T9 Keyboard\x00"
        check_keyboard_target(keyboard, "miohere_t9_keyboard")
        for other in ("miohere_card", "miohere_t9", "lilygo_t_echo"):
            with self.assertRaises(ValueError):
                check_keyboard_target(keyboard, other)
        for raw in (b"MioHere T9\x00", b"MioHere Card\x00", keyboard[:-1],
                    keyboard + b"MioHere Card\x00"):
            with self.assertRaises(ValueError):
                check_keyboard_target(raw, "miohere_t9_keyboard")

    def test_uf2_publish_requires_matching_name_and_image(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            with ZipFile(root / "firmware.zip", "w") as dfu:
                dfu.writestr("firmware.bin", b"MioHere T9 Keyboard\x00" + FIELDS + KEYBOARD)
            check_uf2_target(root, "miohere_t9_keyboard", "firmware-t9-keyboard.uf2")
            for env, name in [("miohere_t9_keyboard", "firmware-t9.uf2"),
                              ("miohere_t9_companion_ble", "firmware-t9.uf2"),
                              ("miohere-card", "firmware-card.uf2")]:
                with self.subTest(env=env), self.assertRaises(ValueError):
                    check_uf2_target(root, env, name)

    def test_compiled_version_is_authoritative(self):
        self.assertEqual(application_version(b"\x00MioHere-0.10.0\x00other data"), "MioHere-0.10.0")

    def test_repeated_identical_version_is_unambiguous(self):
        self.assertEqual(application_version(b"MioHere-0.10.0\x00" * 2), "MioHere-0.10.0")

    def test_missing_truncated_and_conflicting_versions_are_rejected(self):
        for binary in (b"", b"MioHere-0.10.0", b"MioHere-0.10.0-beta\x00",
                       b"MioHere-0.9.1\x00MioHere-0.10.0\x00"):
            with self.subTest(binary=binary), self.assertRaises(ValueError):
                application_version(binary)


if __name__ == "__main__":
    unittest.main()
