"""Offline structural screen only; never authorizes installation or writes flash."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

SLOT_SIZE = 0x1E0000
APP_DESC_MAGIC = 0xABCD5432


class InvalidImage(ValueError):
    pass


def inspect_image(data, *, reference_slot=False):
    if not 24 <= len(data) <= SLOT_SIZE:
        raise InvalidImage("outside OTA slot size limit")
    if data[0] != 0xE9 or not 1 <= data[1] <= 16:
        raise InvalidImage("invalid ESP image header or segment count")
    if struct.unpack_from("<H", data, 12)[0] != 0:
        raise InvalidImage("not classic ESP32 chip ID")
    if data[2] > 3 or data[3] >> 4 != 2:
        raise InvalidImage("unexpected flash mode or flash size (4 MiB required by this screen)")
    if data[23] != 1:
        raise InvalidImage("SHA-256 image footer required by this conservative screen")
    pos, checksum = 24, 0xEF
    for index in range(data[1]):
        if pos + 8 > len(data):
            raise InvalidImage("truncated segment header")
        addr, size = struct.unpack_from("<II", data, pos)
        pos += 8
        if size % 4 or size > len(data) - pos:
            raise InvalidImage("invalid or truncated segment size")
        if index == 0 and (size < 256 or struct.unpack_from("<I", data, pos)[0] != APP_DESC_MAGIC):
            raise InvalidImage("missing ESP-IDF app descriptor; not a recognized application-only image")
        for byte in data[pos:pos + size]:
            checksum ^= byte
        pos += size
    end = (pos + 16) // 16 * 16
    if end + 32 > len(data):
        raise InvalidImage("truncated checksum/hash footer")
    if any(data[pos:end - 1]) or data[end - 1] != checksum:
        raise InvalidImage("invalid padding or segment checksum")
    if data[end:end + 32] != hashlib.sha256(data[:end]).digest():
        raise InvalidImage("invalid embedded SHA-256")
    image_end = end + 32
    if reference_slot:
        if any(b != 0xFF for b in data[image_end:]):
            raise InvalidImage("unexpected non-erased reference slot tail")
    elif image_end != len(data):
        raise InvalidImage("trailing data: unsupported signed/padded/merged image; review, never strip")
    return {
        "structural_screen": "pass",
        "installation_authorized": False,
        "image_bytes": image_end,
        "slot_bytes": SLOT_SIZE,
        "remaining_bytes": SLOT_SIZE - image_end,
        "entry_point": hex(struct.unpack_from("<I", data, 4)[0]),
        "segment_count": data[1],
        "flash_mode_code": data[2],
        "flash_frequency_code": data[3] & 15,
        "minimum_chip_revision_legacy": data[14],
        "minimum_chip_revision_full": struct.unpack_from("<H", data, 15)[0],
        "maximum_chip_revision_full": struct.unpack_from("<H", data, 17)[0],
        "md5": hashlib.md5(data[:image_end], usedforsecurity=False).hexdigest(),
        "sha256": hashlib.sha256(data[:image_end]).hexdigest(),
        "unverified": ["bootloader compatibility", "physical chip revision and eFuses",
                       "secure boot and signing policy", "rollback and restore",
                       "appliance safety and GPIO behavior", "runtime OTA acceptance"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    args = parser.parse_args()
    try:
        if args.file.stat().st_size > SLOT_SIZE:
            raise InvalidImage("file exceeds expected maximum size")
        data = args.file.read_bytes()
        result = inspect_image(data)
    except (InvalidImage, OSError) as exc:
        print(json.dumps({"structural_screen": "fail", "installation_authorized": False,
                          "reason": str(exc)}), file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
