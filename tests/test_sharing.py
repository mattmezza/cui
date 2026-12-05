#!/usr/bin/env python3
"""Verify every crawler-visible share page, image, canonical, scope and sitemap."""
from html.parser import HTMLParser
import hashlib
import json
import os
import shutil
from pathlib import Path
import sys
import tempfile
import unittest
from urllib.parse import urlsplit
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = Path(os.environ.get('CUI_WEB_TEST_DIRECTORY', str(ROOT/'build/web')))
sys.path.insert(0, str(ROOT / 'scripts'))
import build_sharing as SHARING
from build_web import write_gallery_bundle
from retain_gallery_assets import retain
from verify_developer_site import (
    SHAPED_FONTS, SHAPED_ITALICS, SHAPED_MODULE, gallery_bundle, verify_gallery_bundle,
)


class Head(HTMLParser):
    def __init__(self):
        super().__init__()
        self.metadata = {}
        self.canonical = []
        self.fallback = False
    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'meta':
            key = attrs.get('property', attrs.get('name'))
            if key:
                if key in self.metadata:
                    raise AssertionError('Duplicate metadata '+key)
                self.metadata[key] = attrs.get('content')
        if tag == 'link' and attrs.get('rel') == 'canonical':
            self.canonical.append(attrs['href'])
        if tag == 'noscript':
            self.fallback = True


class SharingTests(unittest.TestCase):
    def test_regex_build_includes_its_runtime_notices(self):
        info = json.loads((OUTPUT / 'build-info.json').read_text(encoding='utf-8'))
        enabled = info['build_options']['CUI_GALLERY_REGEX']
        licenses = (OUTPUT / 'LICENSE.txt').read_text(encoding='utf-8')
        self.assertEqual('Optional regex provider and Rust runtime' in licenses, enabled)
        if enabled:
            for notice in (ROOT / 'backends/regex/licenses').iterdir():
                self.assertIn(notice.name, licenses)
                self.assertIn(notice.read_text(encoding='utf-8'), licenses)

    def test_gallery_runtime_uses_one_versioned_path(self):
        info = json.loads((OUTPUT / 'build-info.json').read_text())
        home = (OUTPUT / 'index.html').read_text()
        prefix, names = gallery_bundle(info['gallery_assets_sha256'])

        def fetch(path):
            # Model a CDN that keys only on the request path and has stale aliases cached.
            path = urlsplit(path).path
            self.assertTrue(path.startswith(prefix), path)
            return (OUTPUT / path).read_bytes()

        assets = verify_gallery_bundle(fetch, home, info)
        self.assertTrue(assets['gallery.wasm'].startswith(b'\x00asm'))
        self.assertEqual(json.loads(assets['api-index.json'])['source_revision'],
                         info['source_revision'])
        self.assertEqual(assets['catalog.json'], (OUTPUT / 'catalog.json').read_bytes())
        self.assertIn('modules/cui_usage.js', names)
        demo_font = 'assets/fonts/noto-sans-variable.woff2'
        self.assertIn(demo_font, names)
        self.assertNotIn(f'"./{prefix}{demo_font}"', home)
        shaped_assets = sorted((SHAPED_FONTS | SHAPED_ITALICS | {SHAPED_MODULE}) & names.keys())
        for bad in ('gallery.wasm', 'api-index.json', 'secure_input.js', 'assets/fonts/geist.woff2',
                    demo_font, *shaped_assets):
            with self.subTest(asset=bad), self.assertRaisesRegex(ValueError, 'asset differs'):
                verify_gallery_bundle(lambda path: b'old' if path == prefix + bad else fetch(path),
                                      home, info)
        with self.assertRaisesRegex(ValueError, 'Shaped fonts disagree'):
            wrong_options = dict(info['build_options'])
            wrong_options['CUI_GALLERY_SHAPED_TEXT_OPTIONAL'] = SHAPED_MODULE not in names
            wrong_profile = dict(info, build_options=wrong_options)
            verify_gallery_bundle(fetch, home, wrong_profile)
        with self.assertRaisesRegex(ValueError, 'home points to a different gallery asset'):
            verify_gallery_bundle(fetch, home.replace(prefix, './'), info)

    def test_previous_bundle_is_retained_under_its_original_paths(self):
        template = (ROOT / 'web/index.html').read_text()
        info = json.loads((OUTPUT / 'build-info.json').read_text())
        old_prefix, names = gallery_bundle(info['gallery_assets_sha256'])
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory)
            for name in names:
                destination = out / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(OUTPUT / name, destination)
            (out / 'themes.json').write_bytes((out / 'themes.json').read_bytes() + b'\n')
            extras = sorted((SHAPED_FONTS | SHAPED_ITALICS | {SHAPED_MODULE}) & names.keys())
            new_prefix, hashes = write_gallery_bundle(out, template, (OUTPUT / 'gallery.js').read_text(), extras)
            self.assertNotEqual(old_prefix, new_prefix)
            if SHAPED_FONTS <= names.keys():
                broken_prefix, broken = write_gallery_bundle(
                    out, template, (OUTPUT / 'gallery.js').read_text(), sorted(SHAPED_FONTS)[:2])
                with self.assertRaisesRegex(ValueError, 'include all three shaped fonts'):
                    gallery_bundle({broken_prefix + name: digest for name, digest in broken.items()})
            if SHAPED_MODULE in names:
                broken_prefix, broken = write_gallery_bundle(
                    out, template, (OUTPUT / 'gallery.js').read_text(), [SHAPED_MODULE])
                with self.assertRaisesRegex(ValueError, 'include all three shaped fonts'):
                    gallery_bundle({broken_prefix + name: digest for name, digest in broken.items()})
            (out / 'build-info.json').write_text(json.dumps({
                'gallery_assets_sha256': {new_prefix + name: digest for name, digest in hashes.items()}
            }))

            def fetch(path, limit):
                data = (OUTPUT / path).read_bytes()
                self.assertLessEqual(len(data), limit)
                return data

            self.assertEqual(retain(out, fetch), old_prefix)
            previous_home = (OUTPUT / 'index.html').read_text()
            verify_gallery_bundle(lambda path: (out / path).read_bytes(), previous_home, info)
            self.assertNotEqual((out / old_prefix / 'themes.json').read_bytes(),
                                (out / new_prefix / 'themes.json').read_bytes())
            with self.assertRaisesRegex(ValueError, 'published checksum'):
                retain(out, lambda path, limit: b'old' if path.endswith('gallery.wasm') else fetch(path, limit))
            self.assertIsNone(retain(out, lambda *_: b'{}'))
            with self.assertRaisesRegex(ValueError, 'Invalid file'):
                invalid = {old_prefix + '../index.html': '0' * 64}
                retain(out, lambda *_: json.dumps({'gallery_assets_sha256': invalid}).encode())

    def test_home_answers_and_machine_readable_identity(self):
        markup = (OUTPUT / 'index.html').read_text()
        import re
        schema = json.loads(re.search(r'<script type="application/ld\+json">(.*?)</script>', markup).group(1))
        self.assertEqual(schema['@type'], 'WebPage')
        self.assertEqual(schema['mainEntity']['@type'], 'SoftwareSourceCode')
        self.assertEqual(schema['mainEntity']['programmingLanguage'], 'C11')
        self.assertEqual(schema['mainEntity']['codeRepository'], 'https://github.com/mattmezza/cui')
        fallback = markup.split('<noscript><main>', 1)[1]
        for answer in ['Why choose CUI?', 'Build your first native app', 'SDL3 3.2',
                       'tar -xzf cui-native.tar.gz', 'does not claim complete parity', 'llms.txt',
                       'id="static-index"', './components/button/', './docs/composed_apps/']:
            self.assertIn(answer, fallback)

    def test_complete_pages_and_metadata(self):
        output = OUTPUT
        routes = json.loads((output / 'routes.json').read_text())
        documents = json.loads((output / 'docs.json').read_text())
        shell = json.loads((output / 'build-info.json').read_text())['shell_assets_sha256']
        self.assertEqual({Path(path).name for path in shell}, {'gallery.css', 'gallery.js'})
        for url, digest in shell.items():
            self.assertEqual(hashlib.sha256((output / url).read_bytes()).hexdigest(), digest)
        extensions=json.loads((output/'catalog.json').read_text()).get('extensions',[])
        self.assertEqual(len(routes), 80+len(documents)+len(extensions))
        self.assertEqual(len({r['url'] for r in routes}), len(routes))
        self.assertEqual(sum(r['path'].startswith('components/') for r in routes), 78+len(extensions))
        for route in routes:
            markup = (output / route['path'] / 'index.html').read_text()
            self.assertNotIn('__CUI_VERSION__', markup)
            for url in shell:
                self.assertIn(f'"./{url}"', markup)
            head = Head()
            head.feed(markup)
            self.assertEqual(head.canonical, [route['url']])
            for key in ['og:title','og:type','og:image','og:url','og:description','og:image:alt','twitter:card']:
                self.assertTrue(head.metadata[key], (route['path'], key))
            self.assertEqual(head.metadata['og:title'], route['title'])
            self.assertEqual(head.metadata['og:url'], route['url'])
            self.assertEqual(head.metadata['og:image:width'], '1200')
            self.assertEqual(head.metadata['og:image:height'], '630')
            self.assertEqual(head.metadata['twitter:card'], 'summary_large_image')
            self.assertTrue(urlsplit(head.metadata['og:image']).scheme == 'https')
            self.assertTrue(head.fallback)
            if route['path']:
                self.assertIn('<base href="../../">', markup)
                self.assertIn('./#static-index', markup)
                self.assertNotIn('id="static-index"', markup)
            if route['path'].startswith('docs/'):
                self.assertIn('rel="alternate" type="text/markdown"', markup)
            if route['path'].startswith('components/'):
                self.assertIn('coverage remains in progress', markup)
        image = (output / 'assets/cui-social.png').read_bytes()
        self.assertEqual(image[:8], b'\x89PNG\r\n\x1a\n')
        sitemap = ET.parse(output / 'sitemap.xml')
        urls = [node.text for node in sitemap.findall('.//{*}loc')]
        self.assertEqual(set(urls), {r['url'] for r in routes})
        self.assertEqual(len(urls), len(routes))

    def test_rebuild_is_deterministic(self):
        output = OUTPUT
        before = (output / 'components/checkbox/index.html').read_bytes()
        routes = SHARING.build(output)
        self.assertEqual(before, (output / 'components/checkbox/index.html').read_bytes())
        self.assertEqual((output/'index.html').read_text().count('application/ld+json'), 1)
        self.assertEqual(len(routes), len(json.loads((output / 'routes.json').read_text())))

    def test_literal_regex_backslashes_survive_metadata(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            (output / 'assets').mkdir()
            shutil.copyfile(OUTPUT / 'catalog.json', output / 'catalog.json')
            shutil.copyfile(OUTPUT / 'index.html', output / 'index.html')
            shutil.copyfile(ROOT / 'web/assets/cui-social.png', output / 'assets/cui-social.png')
            title = r'Regex \p{L} <docs>'
            description = r'Match \p{L} and \1 literally & safely.'
            documents = [{'slug': 'regex-probe', 'title': title,
                          'html': r'<p>Match \p{L} and \1 literally &amp; safely.</p>'}]
            (output / 'docs.json').write_text(json.dumps(documents))
            SHARING.build(output)
            head = Head()
            head.feed((output / 'docs/regex-probe/index.html').read_text())
            self.assertEqual(head.metadata['og:title'], title + ' · CUI')
            self.assertEqual(head.metadata['og:description'], description)
            self.assertEqual(head.metadata['description'], description)
            import re
            markup = (output / 'docs/regex-probe/index.html').read_text()
            schema = json.loads(re.search(r'<script type="application/ld\+json">(.*?)</script>', markup).group(1))
            self.assertEqual(schema['name'], title + ' · CUI')
            self.assertEqual(schema['description'], description)

    def test_extension_routes_and_version_and_rejection(self):
        with tempfile.TemporaryDirectory() as directory:
            output=Path(directory)
            (output/'assets').mkdir()
            shutil.copyfile(ROOT/'web/assets/cui-social.png',output/'assets/cui-social.png')
            template=(ROOT/'web/index.html').read_text().replace('__CUI_VERSION__','fixture-version')
            (output/'index.html').write_text(template)
            (output/'docs.json').write_text('[]')
            baseline=json.loads((ROOT/'docs/gpui-parity.json').read_text())
            baseline['extensions']=[{'name':'Video','limitations':['Silent extension outside baseline.']}]
            (output/'catalog.json').write_text(json.dumps(baseline))
            SHARING.build(output)
            for path in ['components/video/index.html','components/button/index.html','index.html']:
                markup=(output/path).read_text()
                self.assertIn('fixture-version',markup)
                self.assertNotIn('__CUI_VERSION__',markup)
                head=Head();head.feed(markup)
                self.assertEqual(len(head.canonical),1)
            before=(output/'index.html').read_text()
            SHARING.build(output)
            self.assertEqual(before,(output/'index.html').read_text())
            self.assertIn('components/video/',(output/'sitemap.xml').read_text())
            for extensions in [[{'name':'Button'}],[{'name':'Video'},{'name':'video'}],[{'name':''}],{}]:
                baseline['extensions']=extensions
                (output/'catalog.json').write_text(json.dumps(baseline))
                with self.assertRaises(ValueError): SHARING.build(output)
            baseline['components'].pop()
            baseline['extensions']=[]
            (output/'catalog.json').write_text(json.dumps(baseline))
            with self.assertRaises(ValueError): SHARING.build(output)

    def test_invalid_origins_are_rejected_before_writes(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            for site in ['http://example.com/', '/cui/', 'https://example.com/cui', 'https://example.com/?q=x', 'https://example.com/#x']:
                with self.assertRaises(ValueError):
                    SHARING.build(output, site)
            self.assertEqual(list(output.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
