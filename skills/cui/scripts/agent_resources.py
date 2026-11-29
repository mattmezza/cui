"""Standard-library exporter shared by the website and the distributable CUI skill."""
import hashlib
import json
from pathlib import Path
import re

FUNCTION = re.compile(r'^(?:[A-Za-z_]\w*[ \t*\r\n]+)+(cui_[A-Za-z0-9_]+)\s*\([^;{}]*\)\s*[;{]', re.M)
ALIASES = {
    'Select': 'dropdown searchable combobox autocomplete picker options selection',
    'DropdownButton': 'split button actions menu',
    'Input': 'textbox textfield single line edit',
    'Textarea': 'multiline textbox text editor',
    'Dialog': 'modal popup overlay',
    'VirtualList': 'virtualized large list recycling',
    'DataTable': 'grid spreadsheet rows columns sorting',
    'Sidebar': 'navigation side panel',
    'Theme': 'colors appearance dark light styling',
}


def public_api(root):
    """Index function declarations; complete headers remain authority for types/macros."""
    symbols = []
    for header in sorted((root / 'include/cui').glob('*.h'), key=lambda p: p.as_posix()):
        clean = re.sub(r'/\*.*?\*/|//[^\n]*', '', header.read_text(encoding='utf-8'), flags=re.S)
        for match in FUNCTION.finditer(clean):
            symbols.append({'name': match[1], 'declaration': re.sub(r'\s+', ' ', match[0].rstrip().removesuffix('{').rstrip().removesuffix(';') + ';').strip(),
                            'header': header.relative_to(root).as_posix()})
    return symbols


def source_files(root):
    """Consumer docs and examples, excluding checkpoint reports and upstream references."""
    paths = {root / 'README.md', root / 'LICENSE', root / 'docs/component-usage.json',
             root / 'docs/gpui-parity.json', root / 'docs/binding-coverage.json'}
    historical = {'NIGHTLY_REPORT', 'swarm-status', 'ROADMAP', 'DECISIONS',
                  'MAINTAINER_ACTIONS', 'upstream-baseline'}
    paths.update(p for p in (root / 'docs').glob('*.md') if p.stem not in historical)
    paths.update((root / 'include/cui').glob('*.h'))
    for directory in ('examples', 'bindings', 'backends'):
        paths.update((root / directory).rglob('README.md'))
    # Runnable examples and language API definitions, not binary assets or test reports.
    for directory in ('examples', 'bindings'):
        for p in (root / directory).rglob('*'):
            parts = p.relative_to(root).parts
            if (p.is_file() and not any(x in {'build', 'target', 'node_modules', '__pycache__'} for x in parts)
                    and p.suffix in {'.c', '.h', '.py', '.js', '.cjs', '.ts', '.go', '.rs', '.toml'}
                    and ('examples' in parts or p.name in {'index.d.ts', '__init__.py', 'lib.rs'})):
                paths.add(p)
    # Narrow typed module exports; do not include arbitrary binding internals.
    paths.update(root / path for path in ('bindings/python/cui_bridge/icons.py',
                 'bindings/python/cui_bridge/shadows.py',
                 'bindings/python/cui_bridge/slider_model.py',
                 'bindings/python/cui_bridge/time_field_localized.py',
                 'bindings/python/cui_bridge/skeleton_presentation.py',
                 'bindings/python/cui_bridge/pagination_options.py',
                 'bindings/python/cui_bridge/rating_options.py',
                 'bindings/python/cui_bridge/disclosure.py',
                 'bindings/python/cui_bridge/attachment_options.py',
                 'bindings/python/cui_bridge/dialog_composition.py',
                 'bindings/python/cui_bridge/button_group.py',
                 'bindings/python/cui_bridge/button_paint.py',
                 'bindings/python/cui_bridge/notification_card_style.py',
                 'bindings/go/cui/notification_card_style.go',
                 'bindings/rust/src/notification_card_style.rs',
                 'bindings/node/button-groups.cjs',
                 'bindings/node/button-paint.cjs',
                 'bindings/node/dialog-composition.cjs',
                 'bindings/go/cui/dialog.go', 'bindings/rust/src/dialog.rs',
                 'bindings/go/cui/command_callbacks.go', 'bindings/go/cui/interaction_notifications.go',
                 'bindings/rust/src/command_notifications.rs',
                 'bindings/go/cui/tree_callbacks.go', 'bindings/rust/src/tree_notifications.rs',
                 'bindings/go/cui/combobox_callbacks.go', 'bindings/rust/src/combobox_notifications.rs',
                 'bindings/go/cui/picker_callbacks.go', 'bindings/rust/src/picker_callbacks.rs',
                 'bindings/go/cui/boolean_callbacks.go', 'bindings/rust/src/boolean_callbacks.rs',
                 'bindings/node/attachment-options.cjs',
                 'bindings/go/cui/attachment.go', 'bindings/rust/src/attachment.rs',
                 'bindings/node/shadows.cjs', 'bindings/node/slider-model.cjs',
                 'bindings/node/skeleton-presentation.cjs', 'bindings/node/icon-resources.cjs',
                 'bindings/node/pagination-options.cjs', 'bindings/node/rating-options.cjs',
                 'bindings/node/icon-badge.cjs', 'bindings/node/disclosure.cjs',
                 'bindings/node/time-field-localized.cjs', 'bindings/node/time_field_localized_internal.h', 'bindings/rust/src/shadows.rs', 'bindings/rust/src/slider_model.rs',
                 'bindings/go/cui/time_localized.go', 'bindings/go/cui/time_localized_ffi.h',
                 'bindings/go/cui/skeleton_presentation.go', 'bindings/go/cui/pagination.go',
                 'bindings/go/cui/rating.go', 'bindings/go/cui/disclosure.go',
                 'bindings/go/cui/icon_resources.go', 'bindings/go/cui/button_group.go',
                 'bindings/go/cui/button_paint.go',
                 'bindings/go/cui/notification_slots.go',
                 'bindings/rust/src/notification_slots.rs',
                 'bindings/rust/src/button_group.rs',
                 'bindings/rust/src/button_paint.rs',
                 'bindings/go/cui/icon_presentation.go', 'bindings/go/cui/badge_configured.go',
                 'bindings/rust/src/time_localized.rs', 'bindings/rust/src/skeleton_presentation.rs',
                 'bindings/rust/src/pagination_options.rs', 'bindings/rust/src/icon_resources/rating.rs',
                 'bindings/rust/src/virtual_list.rs', 'bindings/rust/src/disclosure.rs',
                 'bindings/rust/src/icon_resources.rs',
                 'bindings/rust/src/icon_resources/presentation.rs', 'bindings/rust/src/icon_resources/badge.rs',
                 'bindings/go/cui/part_shadows.go', 'bindings/go/cui/slider_model.go', 'bindings/rust/src/part_shadows.rs'))
    paths.add(root / 'bindings/rust/build.rs')
    for path in ('web/gallery.c', 'web/gallery.js', 'web/attachment_slots_example.h',
                 'cmake/sources.json', 'CMakeLists.txt',
                 'scripts/build_web.py', 'scripts/native_bundle.py', 'scripts/test_local.py',
                 'third_party/dependencies.json'):
        paths.add(root / path)
    return sorted((p for p in paths if p.is_file()), key=lambda p: p.as_posix())


def collect(root):
    root = Path(root).resolve()
    documents = {p.relative_to(root).as_posix(): p.read_text(encoding='utf-8') for p in source_files(root)}
    hashes = {p: hashlib.sha256(text.encode()).hexdigest() for p, text in documents.items()}
    fingerprint = hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()
    usage = json.loads(documents['docs/component-usage.json'])
    manifest = json.loads(documents['docs/gpui-parity.json'])['components']
    if len(manifest) != 78 or [x['name'] for x in manifest] != [x['name'] for x in usage['components']]:
        raise ValueError('Usage metadata must cover all 78 manifest entries in order')
    components = []
    api = public_api(root)
    names = {s['name'] for s in api}
    for entry, status in zip(usage['components'], manifest):
        for path in [entry['public_header'], *entry['docs']]:
            if path not in documents:
                raise ValueError('Missing component resource: ' + path)
        for symbol in entry['api_symbols']:
            if symbol not in names:
                raise ValueError('Missing public function: ' + symbol)
        components.append({**status, **entry, 'aliases': ALIASES.get(entry['name'], '')})
    return {'schema': 1, 'source_digest': fingerprint, 'source_hashes': hashes,
            'lifecycle': usage['lifecycle'], 'components': components,
            'symbols': api, 'documents': documents}
