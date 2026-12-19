import hashlib
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS_DIR))

from package_flash_parts import IMAGE_FILES, package_flash_parts


class PackageFlashPartsTests(unittest.TestCase):
    def make_build(self, root: Path) -> Path:
        (root / "bootloader").mkdir()
        (root / "partition_table").mkdir()
        (root / "bootloader/bootloader.bin").write_bytes(b"bootloader-image")
        (root / "partition_table/partition-table.bin").write_bytes(b"partition-table")
        (root / "ravatronix_firmware.bin").write_bytes(b"application-image")
        (root / "FLASH-INSTRUCTIONS.txt").write_text(
            "Write images at documented offsets.\n", encoding="utf-8"
        )
        return root

    def test_creates_flash_parts_checksums_and_zip(self):
        with tempfile.TemporaryDirectory() as temp:
            build = self.make_build(Path(temp))
            archive = package_flash_parts(build)
            parts = build / "flash-parts"
            self.assertTrue(archive.is_file())
            self.assertEqual(
                {p.name for p in parts.iterdir()},
                {"bootloader.bin", "partition-table.bin", "ravatronix_firmware.bin",
                 "FLASH-INSTRUCTIONS.txt", "SHA256SUMS.txt"},
            )
            checksums = (parts / "SHA256SUMS.txt").read_text(encoding="utf-8")
            for name in ("FLASH-INSTRUCTIONS.txt", *IMAGE_FILES.keys()):
                expected = hashlib.sha256((parts / name).read_bytes()).hexdigest()
                self.assertIn(f"{expected}  {name}", checksums)
            with zipfile.ZipFile(archive) as zf:
                self.assertEqual(set(zf.namelist()), set(p.name for p in parts.iterdir()))
                self.assertEqual(zf.read("ravatronix_firmware.bin"), b"application-image")

    def test_fails_when_required_image_is_missing(self):
        with tempfile.TemporaryDirectory() as temp:
            build = self.make_build(Path(temp))
            (build / "bootloader/bootloader.bin").unlink()
            with self.assertRaises(FileNotFoundError):
                package_flash_parts(build)

    def test_fails_when_instructions_are_missing(self):
        with tempfile.TemporaryDirectory() as temp:
            build = self.make_build(Path(temp))
            (build / "FLASH-INSTRUCTIONS.txt").unlink()
            with self.assertRaises(FileNotFoundError):
                package_flash_parts(build)


if __name__ == "__main__":
    unittest.main()
