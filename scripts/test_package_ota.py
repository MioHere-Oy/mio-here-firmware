"""Keep OTA metadata tied to the actual compiled application."""
import unittest
from package_ota import application_version


class ApplicationVersionTests(unittest.TestCase):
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
