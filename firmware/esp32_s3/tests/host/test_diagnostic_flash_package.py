import hashlib
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / "tools" / "package_flash_parts.py"


class DiagnosticFlashPackageTests(unittest.TestCase):
    def make_build(self, root: Path) -> tuple[Path, Path]:
        (root / "bootloader").mkdir()
        (root / "partition_table").mkdir()
        (root / "bootloader" / "bootloader.bin").write_bytes(b"bootloader")
        (root / "partition_table" / "partition-table.bin").write_bytes(b"partition")
        (root / "ravatronix_firmware.bin").write_bytes(b"application")
        instructions = root / "FINAL-FLASH-INSTRUCTIONS.txt"
        instructions.write_text("AT DIAGNOSTIC PROFILE — preserve NVS.\n", encoding="utf-8")
        return root, instructions

    def test_zip_contains_final_instructions_and_matching_checksums(self):
        with tempfile.TemporaryDirectory() as temp:
            build, instructions = self.make_build(Path(temp))
            subprocess.run(
                [sys.executable, str(SCRIPT), "--build-dir", str(build),
                 "--instructions-file", str(instructions)],
                check=True, capture_output=True, text=True,
            )
            parts = build / "flash-parts"
            archive = build / "Ravatronix-ESP32S3-N16R8-Flash-Parts.zip"
            self.assertTrue(archive.is_file())
            with zipfile.ZipFile(archive) as zf:
                zipped_instructions = zf.read("FLASH-INSTRUCTIONS.txt").decode("utf-8")
                zipped_checksums = zf.read("SHA256SUMS.txt").decode("utf-8")
            self.assertEqual(zipped_instructions, instructions.read_text(encoding="utf-8"))
            self.assertEqual(zipped_checksums, (parts / "SHA256SUMS.txt").read_text(encoding="utf-8"))
            self.assertNotIn("SHA256SUMS.txt", zipped_checksums)
            self.assertEqual(len(zipped_checksums.strip().splitlines()), 4)
            for name in ("FLASH-INSTRUCTIONS.txt", "bootloader.bin",
                         "partition-table.bin", "ravatronix_firmware.bin"):
                expected = hashlib.sha256((parts / name).read_bytes()).hexdigest()
                self.assertIn(f"{expected}  {name}", zipped_checksums)

    def test_rejects_missing_instructions_file(self):
        with tempfile.TemporaryDirectory() as temp:
            build, instructions = self.make_build(Path(temp))
            instructions.unlink()
            result = subprocess.run(
                [sys.executable, str(SCRIPT), "--build-dir", str(build),
                 "--instructions-file", str(instructions)],
                capture_output=True, text=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("missing/empty flash instructions", result.stderr)


if __name__ == "__main__":
    unittest.main()
