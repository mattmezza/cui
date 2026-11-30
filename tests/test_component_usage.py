#!/usr/bin/env python3
"""Headless contract checks for per-component website documentation."""
import json
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def repository_key(path, root=ROOT):
    return path.relative_to(root).as_posix()


def public_header_closure(headers, entry):
    """Only declarations reachable through the documented public include."""
    seen = set()
    text = []
    pending = [entry]
    while pending:
        path = pending.pop()
        if path in seen or path not in headers:
            continue
        seen.add(path)
        source = headers[path]
        text.append(source)
        for include in re.findall(r'^\s*#\s*include\s*"([^"]+)"', source, re.M):
            local = str(pathlib.PurePosixPath(path).parent / include)
            pending.append(local if local in headers else 'include/' + include)
    return '\n'.join(text)


class ComponentUsageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = json.loads((ROOT / 'docs/gpui-parity.json').read_text(encoding='utf-8'))['components']
        cls.data = json.loads((ROOT / 'docs/component-usage.json').read_text(encoding='utf-8'))
        cls.entries = cls.data['components']
        cls.headers = {repository_key(p): p.read_text(encoding='utf-8') for p in (ROOT / 'include/cui').glob('*.h')}
        cls.all_headers = '\n'.join(cls.headers.values())

    def assert_public_regex(self, text, pattern):
        # Keep failed include-authority checks useful without dumping whole headers.
        self.assertIsNotNone(re.search(pattern, text),
                             f'Missing public declaration matching {pattern!r}; '
                             'inspect the documented public include closure.')

    def test_callback_visibility_follows_public_includes(self):
        headers = {'include/cui/top.h': '#include "nested.h"',
                   'include/cui/nested.h': '#include "cui/top.h"\ntypedef bool (*visible)(void);',
                   'include/cui/unrelated.h': 'typedef bool (*hidden)(void);'}
        closure = public_header_closure(headers, 'include/cui/top.h')
        self.assertIn('(*visible)', closure)
        self.assertNotIn('(*hidden)', closure)

    def test_repository_keys_are_portable(self):
        for kind, root in [(pathlib.PureWindowsPath, 'C:/work/cui'),
                           (pathlib.PurePosixPath, '/work/cui')]:
            base = kind(root)
            self.assertEqual(repository_key(base / 'include/cui/cui.h', base),
                             'include/cui/cui.h')

    def test_exact_manifest_coverage_and_headers(self):
        self.assertEqual(len(self.entries), 78)
        self.assertEqual([x['name'] for x in self.entries], [x['name'] for x in self.manifest])
        for entry, manifest in zip(self.entries, self.manifest):
            self.assertEqual(entry['public_header'], manifest['public_header'])
            self.assertIn(entry['public_header'], self.headers)

    def test_public_api_types_callbacks_and_references(self):
        for entry in self.entries:
            with self.subTest(component=entry['name']):
                header = public_header_closure(self.headers, entry['public_header'])
                for extra in entry.get('additional_public_headers', []):
                    self.assertIn(extra, self.headers)
                    header += '\n' + public_header_closure(self.headers, extra)
                self.assertTrue(entry['api_symbols'])
                for api in entry['api_symbols']:
                    self.assert_public_regex(header, r'\b' + re.escape(api) + r'\s*\(')
                for typename in entry['state_types']:
                    # Public records may also be typedef aliases of a shared type.
                    name = re.escape(typename)
                    declaration = r'(?:}\s*|\bstruct\s+)' + name + r'\b'
                    alias = r'\btypedef\s+\w+\s+' + name + r'\s*;'
                    self.assert_public_regex(self.all_headers, declaration + '|' + alias)
                callback_header = header
                for handler in entry.get('handler_types', []):
                    self.assert_public_regex(callback_header, r'}\s*' + re.escape(handler) + r'\b')
                for extra in entry.get('additional_public_headers', []):
                    self.assertIn(extra, self.headers)
                    header += '\n' + public_header_closure(self.headers, extra)
                for callback in entry['callback_symbols']:
                    self.assert_public_regex(callback_header, r'\b' + re.escape(callback) + r'\b')
                    if callback.startswith('cui_'):
                        self.assert_public_regex(callback_header, r'\(\*' + re.escape(callback) + r'\)')
                    else:
                        self.assert_public_regex(callback_header, r'\(\*' + re.escape(callback) + r'\)')
                for doc in entry['docs']:
                    self.assertTrue((ROOT / doc).is_file(), doc)
                # Every C identifier cited in prose must exist in a public header.
                for symbol in re.findall(r'\bcui_[a-z0-9_]+\b', ' '.join(entry[k] for k in ['state_ownership','interaction','usage'])):
                    self.assert_public_regex(self.all_headers, r'\b' + re.escape(symbol) + r'\b')
                for field in ['state_ownership', 'interaction', 'usage', 'scope']:
                    self.assertGreater(len(entry[field]), 20)

    def test_immediate_engine_and_model_only_boundaries(self):
        for entry in self.entries:
            self.assertIn(entry['composition'], ['immediate frame submission', 'application model + frame composition'])
        index = {x['name']: x for x in self.entries}
        for name in ['Dock', 'VirtualList', 'Editor', 'Plot']:
            self.assertTrue(index[name]['scope'].startswith('styled frame adapter'))
            self.assertEqual(index[name]['composition'], 'application model + frame composition')
        self.assertIn('host adapter', index['Clipboard']['scope'])
        self.assertIn('not an application widget tree', self.data['lifecycle'])

    def test_guide_covers_metadata_and_lifetimes(self):
        guide = (ROOT / 'docs/COMPONENT_USAGE.md').read_text(encoding='utf-8')
        sections = dict(re.findall(r'^## ([^\n]+)\n(.*?)(?=\n## |\Z)', guide, re.M | re.S))
        for entry in self.entries:
            name = entry['name']
            self.assertIn(name, sections)
            for field in ['state_ownership','interaction','usage']:
                self.assertTrue(entry[field] in sections[name],
                                f'{name}.{field} is missing from its section in COMPONENT_USAGE.md; '
                                'synchronize the guide with component-usage.json.')
        for phrase in ['synchronously', 'cui_end_frame', 'copying', 'paint-only', 'save_document(app)', 'persist_preferences(app)']:
            self.assertIn(phrase, guide)


if __name__ == '__main__':
    unittest.main()
