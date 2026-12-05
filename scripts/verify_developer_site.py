#!/usr/bin/env python3
"""Check the published gallery shell, WASM, docs and native downloads against one revision."""
import argparse
import hashlib
import io
import json
import re
import tarfile
import time
from urllib.parse import urljoin
from urllib.request import urlopen


DATA = {'catalog.json', 'docs.json', 'themes.json', 'api-index.json', 'icons.json'}
FONTS = {'assets/fonts/geist.woff2', 'assets/fonts/geist-mono.woff2'}
# Older published bundles predate the on-demand typography demo font.
DEMO_FONTS = {'assets/fonts/noto-sans-variable.woff2'}
SHAPED_FONTS = frozenset(f'assets/fonts/shaped-{name}.ttf'
                         for name in ('regular', 'mono', 'arabic'))
SHAPED_ITALICS = frozenset(f'assets/fonts/shaped-{name}.ttf' for name in ('italic', 'mono-italic'))
SHAPED_MODULE = 'gallery-shaped.wasm'
SHELL = {'gallery.css', 'gallery.js'}
RUNTIME = SHELL | DATA | FONTS | {'gallery.wasm', 'secure_input.js'}


def gallery_bundle(digests):
    if not isinstance(digests, dict) or not 1 <= len(digests) <= 128:
        raise ValueError('Missing or invalid gallery bundle inventory')
    versions, names = set(), {}
    for path, digest in digests.items():
        match = re.fullmatch(r'gallery-assets/([0-9a-f]{16})/(.+)', path)
        if not match or not isinstance(digest, str) or not re.fullmatch(r'[0-9a-f]{64}', digest):
            raise ValueError('Invalid gallery bundle path or checksum: ' + path)
        version, name = match.groups()
        if name not in RUNTIME | DEMO_FONTS | SHAPED_FONTS | SHAPED_ITALICS | {SHAPED_MODULE} and not re.fullmatch(r'modules/(?:[a-zA-Z0-9_-]+/)*[a-zA-Z0-9_-]+\.js', name):
            raise ValueError('Invalid file in gallery bundle: ' + path)
        versions.add(version)
        names[name] = digest
    fingerprint = hashlib.sha256(json.dumps(names, sort_keys=True).encode('utf-8')).hexdigest()[:16]
    if versions != {fingerprint} or not RUNTIME <= names.keys():
        raise ValueError('Gallery bundle is incomplete or its path does not match its inventory')
    if (SHAPED_FONTS | SHAPED_ITALICS | {SHAPED_MODULE}) & names.keys() and not SHAPED_FONTS <= names.keys():
        raise ValueError('Gallery bundle must include all three shaped fonts')
    return f'gallery-assets/{fingerprint}/', names


def verify_gallery_bundle(fetch, home, info):
    prefix, digests = gallery_bundle(info.get('gallery_assets_sha256'))
    options = info.get('build_options', {})
    optional = SHAPED_MODULE in digests
    standalone = not optional and SHAPED_FONTS <= digests.keys()
    if (options.get('CUI_GALLERY_SHAPED_TEXT', False) is not standalone or
            options.get('CUI_GALLERY_SHAPED_TEXT_OPTIONAL', False) is not optional):
        raise ValueError('Shaped fonts disagree with the gallery build profile')
    if info.get('shell_assets_sha256') != {prefix + name: digests[name] for name in SHELL}:
        raise ValueError('Missing or inconsistent gallery shell checksums')
    if info.get('gallery_data_sha256') != {prefix + name: digests[name] for name in DATA}:
        raise ValueError('Missing or inconsistent gallery data checksums')
    if info.get('gallery_wasm_sha256') != digests['gallery.wasm']:
        raise ValueError('Missing or inconsistent gallery WASM checksum')
    for name in SHELL | FONTS | {'api-index.json'}:
        if f'"./{prefix}{name}"' not in home:
            raise ValueError('Published home points to a different gallery asset: ' + name)
    assets = {}
    for name, digest in digests.items():
        path = prefix + name
        asset = fetch(path)
        if hashlib.sha256(asset).hexdigest() != digest:
            raise ValueError('Published gallery asset differs from build metadata: ' + path)
        assets[name] = asset
    for name in DEMO_FONTS:
        if (f"url('./{name}')".encode('ascii') in assets['gallery.css']) != (name in assets):
            raise ValueError('Gallery typography stylesheet and asset inventory disagree: ' + name)
    script = assets['gallery.js']
    if optional or b'const optionalShapedText=' in script:
        expected = 'const optionalShapedText=' + json.dumps(optional) + ';'
        if expected.encode('ascii') not in script:
            raise ValueError('Optional shaped module disagrees with the gallery runtime')
    optional_fonts = sorted(SHAPED_ITALICS & digests.keys())
    if optional_fonts or b'const shapedItalicAssets=' in script:
        expected = 'const shapedItalicAssets=' + json.dumps(optional_fonts) + ';'
        if expected.encode('ascii') not in script:
            raise ValueError('Shaped italic assets disagree with the gallery runtime')
    if b'new URL(name, import.meta.url)' not in script:
        raise ValueError('Gallery assets must resolve relative to the gallery entry script')
    for name in DATA | {'gallery.wasm'} | ({SHAPED_MODULE} if optional else set()):
        if f"fetch(galleryAsset('{name}')".encode('ascii') not in script:
            raise ValueError('Published gallery uses a different runtime path for ' + name)
    return assets


def verify(base, revision):
    def fetch(path):
        with urlopen(urljoin(base, path), timeout=20) as response:
            return response.read()

    info = json.loads(fetch('build-info.json'))
    if info['source_revision'] != revision:
        raise ValueError('Published revision has not reached this endpoint yet')
    home = fetch('').decode()
    gallery_data = verify_gallery_bundle(fetch, home, info)
    catalog = json.loads(gallery_data['catalog.json'])
    if len(catalog['components']) != 78:
        raise ValueError('Published component catalog lost entries')
    api = json.loads(gallery_data['api-index.json'])
    names = {symbol['name'] for symbol in api['symbols']}
    if api['source_revision'] != revision or not {'cui_first_diagnostic', 'cui_text_ellipsis', 'cui_icon_query'} <= names:
        raise ValueError('Published API index does not match the developer APIs')
    archive = fetch('downloads/cui-native.tar.gz')
    digest = hashlib.sha256(archive).hexdigest()
    if digest != info['downloads']['downloads/cui-native.tar.gz']['sha256']:
        raise ValueError('Native archive differs from build metadata')
    if fetch('downloads/cui-native.tar.gz.sha256').decode().split()[0] != digest:
        raise ValueError('Native archive checksum file differs')
    with tarfile.open(fileobj=io.BytesIO(archive), mode='r:gz') as bundle:
        for name in ('cui.h', 'cui_icon.h', 'cui_text_overflow.h'):
            header = fetch('headers/' + name)
            expected = info['headers_sha256']['include/cui/' + name]
            if hashlib.sha256(header).hexdigest() != expected:
                raise ValueError('Published public header differs: ' + name)
            member = bundle.extractfile('cui-native/vendor/include/cui/' + name)
            if member is None or member.read() != header:
                raise ValueError('Native archive and public header differ: ' + name)
    for slug in ('layout_guide', 'debugging', 'native-app-starter'):
        page = fetch('docs/' + slug + '/').decode()
        if 'rel="alternate" type="text/markdown"' not in page:
            raise ValueError('Missing Markdown discovery on ' + slug)
    for task in ('native-app', 'layout', 'debugging'):
        if not fetch('tasks/' + task + '.md').startswith(b'# CUI'):
            raise ValueError('Missing focused reading set: ' + task)
    print(f'Verified published gallery shell and WASM, developer docs, 78 entries, API headers and native archive at {revision}.', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--url', default='https://matteo.merola.co/cui/')
    parser.add_argument('--revision', required=True)
    parser.add_argument('--attempts', type=int, default=6)
    parser.add_argument('--retry-delay', type=int, default=5)
    args = parser.parse_args()
    for attempt in range(args.attempts):
        try:
            verify(args.url.rstrip('/') + '/', args.revision)
            return
        except (OSError, ValueError, KeyError, tarfile.TarError) as error:
            if attempt + 1 == args.attempts:
                raise SystemExit(str(error)) from error
            print(f'Publication check {attempt + 1}: {error}; retrying.', flush=True)
            time.sleep(args.retry_delay)


if __name__ == '__main__':
    main()
