import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools.raw_test_fixture import raw_fixture


class RawFixtureTests(unittest.TestCase):
    def test_external_fixture_is_referenced_without_copy(self):
        with tempfile.TemporaryDirectory() as directory:
            external = Path(directory) / "external"
            external.mkdir()
            photo = external / "photo.ARW"
            photo.write_bytes(b"fixture")
            absent_local = Path(directory) / "absent-local"
            with patch.dict(os.environ, {"DFEE_TEST_RAW_DIR": str(external)}):
                self.assertEqual(raw_fixture(absent_local), photo.resolve())
            self.assertFalse(absent_local.exists())
            self.assertEqual(photo.read_bytes(), b"fixture")

    def test_missing_fixture_has_actionable_error(self):
        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, {}, clear=True):
            with self.assertRaisesRegex(FileNotFoundError, "DFEE_TEST_RAW_DIR"):
                raw_fixture(Path(directory))


if __name__ == "__main__":
    unittest.main()
