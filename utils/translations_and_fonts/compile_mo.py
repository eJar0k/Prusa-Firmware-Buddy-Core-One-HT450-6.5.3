#!/usr/bin/env python3
"""Compile a .po into a .mo, dropping msgids absent from the firmware binary."""

import argparse
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import polib

MO_MAGIC = 0x950412de
MO_HEADER = struct.Struct('<7I')


def hash_string(key: bytes) -> int:
    """hashpjw, the same as gettext_hash_table::hash_string() in the firmware"""
    value = 0
    for byte in key:
        value = ((value << 4) + byte) & 0xffffffff
        high = value & 0xf0000000
        if high:
            value ^= high >> 24
            value ^= high
    return value


def next_prime(value: int) -> int:
    value |= 1
    while any(value % divisor == 0
              for divisor in range(3,
                                   int(value**0.5) + 1, 2)):
        value += 2
    return value


def build_hash_table(keys: list) -> list:
    """Open addressing with double hashing, stores index + 1, 0 is an empty slot"""
    size = max(next_prime(len(keys) * 4 // 3), 3)
    table = [0] * size
    for index, key in enumerate(keys):
        value = hash_string(key)
        slot = value % size
        step = 1 + value % (size - 2)
        while table[slot]:
            slot = (slot + step) % size
        table[slot] = index + 1
    return table


def build_mo(catalog: dict) -> bytes:
    """Same layout as GNU msgfmt writes, including the hash table the firmware needs"""
    keys = sorted(catalog)
    hash_table = build_hash_table(keys)
    originals_offset = MO_HEADER.size
    translations_offset = originals_offset + 8 * len(keys)
    hash_offset = translations_offset + 8 * len(keys)
    strings_offset = hash_offset + 4 * len(hash_table)

    descriptors = []
    strings = bytearray()
    for text in keys + [catalog[key] for key in keys]:
        descriptors += [len(text), strings_offset + len(strings)]
        strings += text + b'\0'

    numbers = descriptors + hash_table
    return MO_HEADER.pack(MO_MAGIC, 0, len(keys), originals_offset,
                          translations_offset, len(hash_table),
                          hash_offset) + struct.pack(f'<{len(numbers)}I',
                                                     *numbers) + strings


def read_catalog(pofile: polib.POFile) -> dict:
    catalog = {}
    for entry in [pofile.metadata_as_entry()] + pofile.translated_entries():
        if entry.msgid_plural or entry.msgctxt:
            raise NotImplementedError(
                f'Plurals and contexts need msgfmt: {entry.msgid}')
        catalog[entry.msgid.encode()] = entry.msgstr.encode()
    # msgfmt drops this field as well
    catalog[b''] = b''.join(
        line for line in catalog[b''].splitlines(keepends=True)
        if not line.startswith(b'POT-Creation-Date:'))
    return catalog


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', required=True, type=Path, help='input .po')
    parser.add_argument('--output',
                        required=True,
                        type=Path,
                        help='output .mo')
    parser.add_argument('--binary',
                        type=Path,
                        help='binary gating which strings are kept')
    args = parser.parse_args()

    pofile = polib.pofile(str(args.input))
    if args.binary:
        blob = args.binary.read_bytes()
        pofile[:] = [e for e in pofile if e.msgid.encode() in blob]

    # polib doesn't build a hash table so we cannot use its save_as_mofile here.
    if not shutil.which('msgfmt'):
        args.output.write_bytes(build_mo(read_catalog(pofile)))
        return

    # Windows cannot open a NamedTemporaryFile twice, a file in a directory works everywhere.
    with tempfile.TemporaryDirectory() as tmp:
        filtered = Path(tmp) / args.input.name
        pofile.save(str(filtered))
        subprocess.run(
            ['msgfmt', str(filtered), '-o',
             str(args.output)], check=True)


if __name__ == '__main__':
    main()
