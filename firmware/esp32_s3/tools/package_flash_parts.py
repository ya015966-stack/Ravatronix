#!/usr/bin/env python3
"""Package ESP-IDF flash components separately so NVS is not overwritten."""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import zipfile


INSTRUCTIONS = """RAVATRONIX ESP32-S3-N16R8 — NVS-PRESERVING FLASH PARTS
ESP-IDF: v5.3.2
Target: ESP32-S3
Flash: 16 MB, DIO, 40 MHz

Write these three files at exactly these offsets:
0x0000  bootloader.bin
0x8000  partition-table.bin
0x10000 ravatronix_firmware.bin

The files are separate so the NVS partition (0x9000–0xEFFF),
PHY-init partition (0xF000–0xFFFF), and storage partition
(starting 0x510000) are not overwritten by 0xFF padding.

Do not use erase_flash or full-chip erase.
Confirm the target is ESP32-S3-N16R8 before writing.
Normal profile: OV3660 initial capture enabled; camera stress
loop disabled; audio disabled; cellular/A7670E disabled.

Equivalent esptool command:
python -m esptool --chip esp32s3 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_freq 40m --flash_size 16MB 0x0 bootloader.bin 0x8000 partition-table.bin 0x10000 ravatronix_firmware.bin
"""


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", type=Path, default=Path("build"))
    parser.add_argument(
        "--instructions-file",
        type=Path,
        help="Use build-specific instructions instead of the built-in default.",
    )
    args = parser.parse_args()
    build = args.build_dir

    sources = {
        "bootloader.bin": build / "bootloader" / "bootloader.bin",
        "partition-table.bin": build / "partition_table" / "partition-table.bin",
        "ravatronix_firmware.bin": build / "ravatronix_firmware.bin",
    }

    parts = build / "flash-parts"
    parts.mkdir(parents=True, exist_ok=True)

    for name, source in sources.items():
        if not source.is_file() or source.stat().st_size == 0:
            raise SystemExit(f"missing/empty flash component: {source}")
        (parts / name).write_bytes(source.read_bytes())

    instructions = INSTRUCTIONS
    if args.instructions_file is not None:
        if not args.instructions_file.is_file() or args.instructions_file.stat().st_size == 0:
            raise SystemExit(f"missing/empty flash instructions: {args.instructions_file}")
        instructions = args.instructions_file.read_text(encoding="utf-8")
    (parts / "FLASH-INSTRUCTIONS.txt").write_text(instructions, encoding="utf-8")

    checksums = []
    for name in (*sources.keys(), "FLASH-INSTRUCTIONS.txt"):
        item = parts / name
        checksums.append(f"{sha256(item)}  {item.name}")
    (parts / "SHA256SUMS.txt").write_text("\n".join(checksums) + "\n", encoding="utf-8")

    package = build / "Ravatronix-ESP32S3-N16R8-Flash-Parts.zip"
    with zipfile.ZipFile(package, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for item in sorted(parts.iterdir()):
            archive.write(item, arcname=item.name)

    print(f"FLASH_PARTS_PACKAGE={package}")
    print(f"FLASH_PARTS_SHA256={sha256(package)}")
    for name in sources:
        print(f"FLASH_PART_SIZE_{name}={(parts / name).stat().st_size}")


if __name__ == "__main__":
    main()
