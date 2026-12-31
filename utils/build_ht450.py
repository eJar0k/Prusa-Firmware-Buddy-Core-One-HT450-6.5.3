#!/usr/bin/env python3
"""Build the HT450 firmware for the CORE One. Works on Windows without the ESP SDKs.

    python utils/build_ht450.py --revision 1

Version scheme: +<upstream version><port revision>.HT450, for example 9.2.0+920001.HT450
"""
import argparse
import os
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
version = (root / 'version.txt').read_text().strip()
stem = version.replace('.', '')
venv_bin = root / '.venv' / ('Scripts' if os.name == 'nt' else 'bin')
default_esp_dir = root / '.dependencies' / f'esp8266-nic-prebuilt-{version}'


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--revision', type=int, default=1)
    parser.add_argument('--bootloader', default='yes', help='yes, no or both')
    parser.add_argument('--build-dir',
                        type=Path,
                        default=root / f'build-{version}')
    parser.add_argument('--esp-dir', type=Path, default=default_esp_dir)
    args = parser.parse_args()

    if not (args.esp_dir / 'uart_wifi.bin').exists():
        sys.exit(
            f'No Wi-Fi images in {args.esp_dir}.\n'
            f'Download the official {version} .bbf for the CORE One and run:\n'
            f'  python utils/extract_esp_nic.py <file.bbf> {args.esp_dir}')

    env = dict(
        os.environ,
        # nnvg and others are looked up in PATH
        PATH=os.pathsep.join([str(venv_bin), os.environ['PATH']]),
        # the generators read UTF-8 files using the default encoding
        PYTHONUTF8='1')
    bootloader = 'yes,no' if args.bootloader == 'both' else args.bootloader
    return subprocess.run([
        str(venv_bin / 'python'),
        str(root / 'utils' / 'build.py'),
        '--preset', 'coreone',
        '--build-type', 'release',
        '--bootloader', bootloader,
        '--skip-bootstrap',
        '--build-dir', str(args.build_dir),
        '--version-suffix', f'+{stem}{args.revision:03}.HT450',
        # .bbf stores the build number in 16 bits, the whole suffix does not fit
        f'-DBUILD_NUMBER:STRING={stem}0',
        f'-DESP_NIC_PREBUILT_DIR:PATH={args.esp_dir.resolve().as_posix()}',
    ], env=env).returncode


if __name__ == '__main__':
    sys.exit(main())
