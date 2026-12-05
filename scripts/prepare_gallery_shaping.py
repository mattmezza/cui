#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare the checksum-pinned Linux x86-64 SDK and fonts used by Pages."""
import argparse
import hashlib
from pathlib import Path
import shutil
import tarfile
import tempfile
from urllib.request import urlopen
from zipfile import ZipFile


SDK = 'wasi-sdk-34.0-x86_64-linux'
ARCHIVES = {
    'wasi-sdk.tar.gz': (
        f'https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-34/{SDK}.tar.gz',
        'b761e3a0721dbae9c09a0059e5fdb2bf917d1b4a8a7b430fb3b5aafb0984b2c4',
    ),
    'adwaita-fonts.tar.xz': (
        'https://download.gnome.org/sources/adwaita-fonts/51/adwaita-fonts-51.0.tar.xz',
        'fa104ae2c1b96580d322f563ffe8b2dfca5296b0eca4971efd2d8011405123d2',
    ),
    'noto-arabic.zip': (
        'https://github.com/notofonts/arabic/releases/download/NotoSansArabic-v2.013/NotoSansArabic-v2.013.zip',
        '1301aceaea84c501cf2e6dcfb3182e2328c8eae5725817fcb239672bda7154f1',
    ),
}


def verify_archive(path, digest):
    with path.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != digest:
            raise ValueError(f'Shaped gallery archive checksum mismatch: {path}')


def pinned_archive(cache, name, url, digest):
    path = cache / name
    if path.exists():
        verify_archive(path, digest)
        return path
    with tempfile.NamedTemporaryFile(dir=cache, delete=False) as download:
        staging = Path(download.name)
        try:
            with urlopen(url, timeout=60) as stream:
                shutil.copyfileobj(stream, download)
            download.close()
            verify_archive(staging, digest)
            staging.replace(path)
        finally:
            staging.unlink(missing_ok=True)
    return path


def prepare(cache, output):
    cache.mkdir(parents=True, exist_ok=True)
    archives = {name: pinned_archive(cache, name, *spec) for name, spec in ARCHIVES.items()}
    output.mkdir(parents=True)
    with tarfile.open(archives['wasi-sdk.tar.gz']) as archive:
        archive.extractall(output, filter='data')
    (output / SDK).rename(output / 'sdk')
    fonts = output / 'fonts'
    fonts.mkdir()
    with tarfile.open(archives['adwaita-fonts.tar.xz']) as archive:
        for subdir, family, regular, italic in (
            ('sans', 'AdwaitaSans', 'regular', 'italic'),
            ('mono', 'AdwaitaMono', 'mono', 'mono-italic'),
        ):
            for style, name in [('Regular', regular), ('Italic', italic)]:
                member = f'adwaita-fonts-51.0/{subdir}/{family}-{style}.ttf'
                with archive.extractfile(member) as source:
                    (fonts / f'{name}.ttf').write_bytes(source.read())
        with archive.extractfile('adwaita-fonts-51.0/LICENSE') as source:
            adwaita_notice = source.read()
    with ZipFile(archives['noto-arabic.zip']) as archive:
        (fonts / 'arabic.ttf').write_bytes(archive.read('NotoSansArabic/hinted/ttf/NotoSansArabic-Regular.ttf'))
        noto_notice = archive.read('OFL.txt')
    (fonts / 'LICENSE.txt').write_bytes(
        b'Adwaita Fonts 51.0\n\n' + adwaita_notice +
        b'\n\nNoto Sans Arabic 2.013\n\n' + noto_notice)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cache', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True, help='New directory for the verified SDK and fonts')
    args = parser.parse_args()
    prepare(args.cache, args.output)


if __name__ == '__main__':
    main()
