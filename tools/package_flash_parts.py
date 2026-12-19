#!/usr/bin/env python3
"""Package the three ESP32-S3 flash images with instructions and SHA256 checksums."""
from __future__ import annotations

import argparse
import hashlib
import shutil
import zipfile
from pathlib import Path

IMAGE_FILES = {
    "bootloader.bin": Path("bootloader/bootloader.bin"),
    "partition-table.bin": Path("partition_table/partition-table.bin"),
    "ravatronix_firmware.bin": Path("ravatronix_firmware.bin"),
}
INSTRUCTIONS_NAME = "FLASH-INSTRUCTIONS.txt"
ZIP_NAME = "Ravatronix-ESP32S3-N16R8-Flash-Parts.zip"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def package_flash_parts(build_dir: Path) -> Path:
    build_dir = build_dir.resolve()
    missing = [str(build_dir / relative) for relative in IMAGE_FILES.values()
               if not (build_dir / relative).is_file() or (build_dir / relative).stat().st_size == 0]
    if missing:
        raise FileNotFoundError("Required non-empty firmware image(s) missing: " + ", ".join(missing))

    instructions_source = build_dir / INSTRUCTIONS_NAME
    if not instructions_source.is_file() or instructions_source.stat().st_size == 0:
        raise FileNotFoundError(f"Required instructions file missing or empty: {instructions_source}")

    output_dir = build_dir / "flash-parts"
    if output_dir.exists():
        shutil.rmtree(output_dir)
    output_dir.mkdir(parents=True)

    for output_name, source_relative in IMAGE_FILES.items():
        shutil.copy2(build_dir / source_relative, output_dir / output_name)
    shutil.copy2(instructions_source, output_dir / INSTRUCTIONS_NAME)

    checksum_file = output_dir / "SHA256SUMS.txt"
    with checksum_file.open("w", encoding="utf-8", newline="\n") as stream:
        for name in (INSTRUCTIONS_NAME, *IMAGE_FILES.keys()):
            target = output_dir / name
            stream.write(f"{sha256(target)}  {name}\n")

    archive = build_dir / ZIP_NAME
    if archive.exists():
        archive.unlink()
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for name in (INSTRUCTIONS_NAME, *IMAGE_FILES.keys(), "SHA256SUMS.txt"):
            zf.write(output_dir / name, arcname=name)

    return archive


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True, type=Path)
    args = parser.parse_args()
    archive = package_flash_parts(args.build_dir)
    print(f"Created {archive} ({archive.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
