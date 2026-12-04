#!/usr/bin/env python3
"""Carry the currently published gallery bundle into the next Pages deploy."""
import argparse
import hashlib
import json
from pathlib import Path
from urllib.parse import urljoin
from urllib.request import urlopen

from verify_developer_site import gallery_bundle


MAX_BUNDLE_BYTES = 64 * 1024 * 1024
MAX_RECEIPT_BYTES = 4 * 1024 * 1024


def retain(out, fetch):
    published = json.loads(fetch('build-info.json', MAX_RECEIPT_BYTES))
    if 'gallery_assets_sha256' not in published:
        return None
    prefix, digests = gallery_bundle(published['gallery_assets_sha256'])
    current = json.loads((out / 'build-info.json').read_bytes())
    current_prefix, _ = gallery_bundle(current['gallery_assets_sha256'])
    if prefix == current_prefix:
        return None
    remaining = MAX_BUNDLE_BYTES
    for name, digest in digests.items():
        path = prefix + name
        data = fetch(path, remaining)
        remaining -= len(data)
        if remaining < 0:
            raise ValueError('Previous gallery bundle exceeds the retention byte limit')
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError('Previous gallery asset differs from its published checksum: ' + path)
        destination = out / path
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(data)
    return prefix


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, required=True)
    parser.add_argument('--url', required=True)
    args = parser.parse_args()
    base = args.url.rstrip('/') + '/'

    def fetch(path, limit):
        with urlopen(urljoin(base, path), timeout=20) as response:
            data = response.read(limit + 1)
        if len(data) > limit:
            raise ValueError('Previous gallery exceeded the retention byte limit at ' + path)
        return data

    prefix = retain(args.directory, fetch)
    if prefix:
        print('Retained previous gallery runtime at ' + prefix)
    else:
        print('The previous publication has no different runtime bundle to retain.')


if __name__ == '__main__':
    main()
