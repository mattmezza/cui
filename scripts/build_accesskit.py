#!/usr/bin/env python3
"""Build pinned optional AccessKit into a private cache; never install globally."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import tomllib
import urllib.request

ROOT = Path(__file__).resolve().parents[1]


def write_changed(path, data):
    if not path.exists() or path.read_bytes() != data:
        with tempfile.TemporaryDirectory(dir=path.parent) as temp:
            staged = Path(temp) / path.name
            staged.write_bytes(data)
            staged.replace(path)


def verified_patch(extension, filename, key):
    patch = (ROOT / 'backends/accesskit' / filename).read_bytes()
    if hashlib.sha256(patch).hexdigest() != extension[key]:
        raise RuntimeError('CUI AccessKit extension checksum mismatch: ' + filename)
    return patch


def prepare_override(cache, packages, crate, relative_path, patches, edit):
    """Apply a source-only Cargo path override with the locked dependency graph."""
    name, version = crate.rsplit('-', 1)
    package = packages.get(name)
    if not package or package['version'] != version:
        raise RuntimeError('Pinned AccessKit crate version differs: ' + crate)
    patch_hash = hashlib.sha256(b'\0'.join(patches)).hexdigest()

    archive = cache / f'{crate}.crate'
    if not archive.exists():
        cached = next((cache / 'cargo/registry/cache').glob(f'*/{crate}.crate'), None)
        if cached:
            data = cached.read_bytes()
        else:
            url = f'https://static.crates.io/crates/{name}/{crate}.crate'
            with urllib.request.urlopen(url, timeout=60) as response:
                data = response.read()
        if hashlib.sha256(data).hexdigest() != package['checksum']:
            raise RuntimeError('AT-SPI crate checksum mismatch')
        write_changed(archive, data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != package['checksum']:
        raise RuntimeError('Cached AT-SPI crate checksum mismatch')

    parent = cache / 'overrides' / patch_hash
    parent.mkdir(parents=True, exist_ok=True)
    override = parent / crate
    with tarfile.open(archive) as source:
        source_path = f'{crate}/{relative_path}'
        original = source.extractfile(source_path).read()
        patched = edit(original, *patches)
        if not override.exists():
            with tempfile.TemporaryDirectory(dir=parent) as temp:
                source.extractall(temp, filter='data')
                (Path(temp) / source_path).write_bytes(patched)
                try:
                    (Path(temp) / crate).rename(override)
                except OSError:
                    if not override.is_dir():
                        raise
        for member in source.getmembers():
            if member.isfile():
                actual = (parent / member.name).read_bytes()
                expected = patched if member.name == source_path else source.extractfile(member).read()
                if actual != expected:
                    raise RuntimeError('Cached AccessKit crate source differs: ' + member.name)
    return override


def patch_atspi_node(original, states, ranges, relations):
    anchor = (b'        if state.is_read_only_supported() && state.is_read_only_or_disabled() {\n'
              b'            atspi_state.insert(State::ReadOnly);\n'
              b'        } else {\n'
              b'            atspi_state.insert(State::Enabled | State::Sensitive);\n'
              b'        }\n')
    if original.count(anchor) != 1:
        raise RuntimeError('AT-SPI state extension has no unique replacement point')
    relation_anchor = b'            let mut relations = HashMap::new();\n'
    if original.count(relation_anchor) != 1:
        raise RuntimeError('AT-SPI relations extension has no unique insertion point')
    patched = original.replace(anchor, states).replace(relation_anchor, relation_anchor + relations)
    return patched + b'\n' + ranges


def patch_editable_interface(original, patch):
    anchor = b'#[interface(name = "org.a11y.atspi.EditableText")]\n'
    if original.count(anchor) != 1:
        raise RuntimeError('AT-SPI EditableText extension has no unique replacement point')
    return original.split(anchor, 1)[0] + patch


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cache', type=Path, default=Path.home() / '.cache/cui-accesskit')
    args = p.parse_args()
    pin = json.loads((ROOT / 'third_party/accesskit/pin.json').read_text())
    cache = args.cache.resolve()
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache / (pin['commit'] + '.tar.gz')
    if not archive.exists():
        data = urllib.request.urlopen(pin['archive_url'], timeout=60).read()
        if hashlib.sha256(data).hexdigest() != pin['archive_sha256']:
            raise RuntimeError('AccessKit archive checksum mismatch')
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != pin['archive_sha256']:
        raise RuntimeError('Cached AccessKit archive checksum mismatch')
    source = cache / ('accesskit-c-' + pin['commit'])
    if not source.exists():
        with tarfile.open(archive) as package:
            package.extractall(cache, filter='data')
    lock = source / 'Cargo.lock'
    if hashlib.sha256(lock.read_bytes()).hexdigest() != pin['cargo_lock_sha256']:
        raise RuntimeError('AccessKit Cargo.lock checksum mismatch')
    # Verify every archived source file, not only the archive sitting beside it.
    # The one declared entry-point extension is the only permitted cache change.
    with tarfile.open(archive) as package:
        prefix = 'accesskit-c-' + pin['commit'] + '/'
        for member in package.getmembers():
            if not member.isfile():
                continue
            relative = member.name.removeprefix(prefix)
            expected = package.extractfile(member).read()
            actual = (source / relative).read_bytes()
            allowed = (expected, expected + b'\nmod cui_lifetime;\n') if relative == 'src/lib.rs' else (expected,)
            if actual not in allowed:
                raise RuntimeError('Cached AccessKit source differs: ' + relative)
    # Refresh the pristine entry point from the verified archive before applying
    # our one-module ownership extension. Never silently accept cache source drift.
    with tarfile.open(archive) as package:
        original = package.extractfile('accesskit-c-' + pin['commit'] + '/src/lib.rs').read()
    shim = (ROOT / 'backends/accesskit/cui_lifetime.rs').read_bytes()
    extension = json.loads((ROOT / 'backends/accesskit/extension.json').read_text())
    if hashlib.sha256(shim).hexdigest() != extension['shim_sha256']:
        raise RuntimeError('CUI ownership shim checksum mismatch')
    write_changed(source / 'src/lib.rs', original + b'\nmod cui_lifetime;\n')
    write_changed(source / 'src/cui_lifetime.rs', shim)
    packages = {item['name']: item for item in tomllib.loads(lock.read_text())['package']}
    states = verified_patch(extension, 'atspi_states.rs', 'atspi_state_patch_sha256')
    ranges = verified_patch(extension, 'atspi_text_ranges.rs', 'atspi_text_ranges_sha256')
    editable = verified_patch(extension, 'atspi_editable_text.rs', 'atspi_editable_text_sha256')
    relations = verified_patch(extension, 'atspi_relations.rs', 'atspi_relations_sha256')
    overrides = [
        prepare_override(cache, packages, extension['atspi_common'], 'src/node.rs',
                         (states, ranges, relations), patch_atspi_node),
        prepare_override(cache, packages, extension['accesskit_unix'],
                         'src/atspi/interfaces/editable_text.rs', (editable,), patch_editable_interface),
    ]
    env = dict(os.environ)
    env['CARGO_HOME'] = str(cache / 'cargo')
    subprocess.run(['cargo', '--config', 'paths=' + json.dumps([str(path) for path in overrides]),
                    'build', '--release', '--locked', '--manifest-path',
                    str(source / 'Cargo.toml'), '--target-dir', str(cache / 'target')],
                   env=env, check=True)
    library = cache / 'target/release/libaccesskit.a'
    with library.open('rb') as binary:
        receipt = {**extension, 'library_sha256': hashlib.file_digest(binary, 'sha256').hexdigest()}
    write_changed(cache / 'cui-extension.json', (json.dumps(receipt, indent=2) + '\n').encode())
    print(json.dumps({'header': str(source / 'include/accesskit.h'),
                      'static_library': str(library)}))


if __name__ == '__main__':
    main()
