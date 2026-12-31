#!/usr/bin/env python3
"""Extract the prebuilt ESP8266 Wi-Fi images from an official Prusa .bbf release.

The ESP8266 RTOS SDK used by lib/esp-nic cannot be installed by utils/bootstrap.py on Windows.
The official .bbf of the same firmware version contains the very same images, so take them from
there and point the build at them with -DESP_NIC_PREBUILT_DIR:PATH=<output dir>.

Always use the .bbf of the version that is being built: the firmware and the Wi-Fi images share
a protocol and have to match.
"""
import argparse
import hashlib
import io
import struct
import sys
import tarfile
from pathlib import Path

from pack_fw import TLVType

# signature (64 B), SHA256 (32 B), header padded to 512 B in total; see pack_fw.py
SIGNATURE_AND_SHA_SIZE = 64 + 32
HEADER_SIZE = SIGNATURE_AND_SHA_SIZE + 480
IMAGES = ('uart_wifi.bin', 'bootloader.bin', 'partition-table.bin')
ESP_IMAGE_MAGIC = 0xE9


def read_tlv(data: bytes, offset: int) -> dict:
    entries = {}
    while offset + 5 <= len(data):
        entry_type, length = struct.unpack_from('<BI', data, offset)
        offset += 5
        if offset + length > len(data):
            raise ValueError('truncated TLV entry')
        entries[entry_type] = data[offset:offset + length]
        offset += length
    return entries


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bbf', type=Path)
    parser.add_argument('output_dir', type=Path)
    parser.add_argument('--expect-version',
                        default=(Path(__file__).resolve().parent.parent /
                                 'version.txt').read_text().strip())
    args = parser.parse_args()

    data = args.bbf.read_bytes()
    firmware_size, major, minor, patch = struct.unpack_from(
        '<IBBB', data, SIGNATURE_AND_SHA_SIZE)
    version = f'{major}.{minor}.{patch}'
    if version != args.expect_version:
        sys.exit(f'{args.bbf} is {version}, expected {args.expect_version}')

    entries = read_tlv(data, HEADER_SIZE + firmware_size)
    tarball = entries[TLVType.RESOURCES_TARBALL.value]
    digest = entries[TLVType.RESOURCES_TARBALL_DIGEST.value]
    if hashlib.sha256(tarball).digest() != digest:
        sys.exit('The resources digest does not match, the .bbf is damaged')

    args.output_dir.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(tarball)) as tar:
        members = {m.name.lstrip('./'): m for m in tar.getmembers()}
        for name in IMAGES:
            content = tar.extractfile(members[f'esp/{name}']).read()
            if name != 'partition-table.bin' and content[0] != ESP_IMAGE_MAGIC:
                sys.exit(f'{name} is not an ESP image')
            (args.output_dir / name).write_bytes(content)
            print(f'{name}: {len(content)} B, '
                  f'sha256 {hashlib.sha256(content).hexdigest()}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
