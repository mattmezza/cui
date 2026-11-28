#!/usr/bin/env python3
"""Offline Linux Go/Rust notification contracts through private Xvfb CTest.

Requires existing CMake/C11, Go, Cargo and xvfb-run. No downloads, SDK generation,
production changes or publication. The supplied shared bridge must implement V1
and value payloads. Static Rust tests use their paired SDK; older-library and
injected-provider tests are dynamic only.
"""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
VALUE_MODES = ('edges', 'capacity', 'size', 'unavailable', 'missing', 'limit', 'zero', 'repeat', 'tag', 'kind', 'utf8', 'nul', 'flags')
MODES = ('edges', 'capacity', 'limit', 'zero', 'repeat', 'size', 'unavailable')


def quote(value):
    return '"' + str(value).replace('\\', '\\\\').replace('"', '\\"').replace(';', '\\;').replace('$', '\\$') + '"'


def run(command, cwd, env):
    print('+ ' + ' '.join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), cwd=cwd, env=env, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-root', type=Path, default=ROOT)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--library', type=Path, required=True)
    parser.add_argument('--older-library', type=Path, help='Optional genuine pre-V1 bridge')
    parser.add_argument('--value-older-library', type=Path, help='Actual initial-V1 bridge without value exports')
    parser.add_argument('--interaction-partial-library', type=Path,
                        help='Actual bridge with the three base value categories only')
    args = parser.parse_args()
    if not sys.platform.startswith('linux'):
        parser.error('This isolated runner validates Linux only')
    source = args.source_root.resolve(strict=True)
    build = args.build_dir.resolve()
    if build == source or source in build.parents:
        parser.error('--build-dir must be outside the source checkout')
    library = args.library.resolve(strict=True)
    if library.name != 'libcui_bridge.so':
        parser.error('--library must be named libcui_bridge.so for Rust linking')
    older = args.older_library.resolve(strict=True) if args.older_library else None
    if older and older.name != 'libcui_bridge.so':
        parser.error('--older-library must be named libcui_bridge.so')
    value_older = args.value_older_library.resolve(strict=True) if args.value_older_library else None
    if value_older and value_older.name != 'libcui_bridge.so':
        parser.error('--value-older-library must be named libcui_bridge.so')
    partial = args.interaction_partial_library.absolute() if args.interaction_partial_library else None
    if partial and (not partial.is_file() or partial.name != 'libcui_bridge.so'):
        parser.error('--interaction-partial-library must point to a file named libcui_bridge.so')
    build.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    for key in ('DISPLAY', 'WAYLAND_DISPLAY', 'MIR_SOCKET', 'SDL_VIDEODRIVER',
                'XDG_RUNTIME_DIR', 'CUI_TEST_VIRTUAL_DISPLAY', 'CUI_BRIDGE_LIBRARY',
                'CUI_BRIDGE_LIB_DIR', 'LD_PRELOAD', 'LD_LIBRARY_PATH', 'GOFLAGS',
                'RUSTFLAGS', 'CARGO_ENCODED_RUSTFLAGS', 'CUI_NOTIFICATION_FIXTURE',
                'CUI_NOTIFICATION_UNAVAILABLE', 'CUI_VALUE_REAL', 'CUI_VALUE_OLD', 'CUI_VALUE_FIXTURE',
                'CUI_EXPECT_PARTIAL_INTERACTIONS'):
        env.pop(key, None)
    env.update({'CGO_ENABLED': '1', 'GOPROXY': 'off', 'GOSUMDB': 'off',
                'GOTOOLCHAIN': 'local', 'GOWORK': 'off', 'GO111MODULE': 'on',
                'CARGO_NET_OFFLINE': 'true', 'GOCACHE': str(build / 'go-cache'),
                'GOMODCACHE': str(build / 'go-modules')})
    stage = Path(tempfile.mkdtemp(prefix='staged-', dir=build))
    # Preserve staged inputs and CTest logs for inspection, including failed runs.
    for language in ('go', 'rust'):
        dest = stage / language
        shutil.copytree(source / 'bindings' / language, dest,
                        ignore=shutil.ignore_patterns('target', 'build', '__pycache__', '.git'))
        for name in ('include/cui/cui_bridge.h', 'src/bridge/cui_bridge.c'):
            if (dest / 'sdk/source' / name).read_bytes() != (source / name).read_bytes():
                raise RuntimeError(f'{language} SDK {name} is stale; integrator must regenerate it')
    print('Source revision: ' + subprocess.check_output(
        ['git', 'rev-parse', 'HEAD'], cwd=source, text=True).strip(), flush=True)
    print('Shared bridge SHA256: ' + hashlib.sha256(library.read_bytes()).hexdigest(), flush=True)
    fixture = build / 'libcui_notification_fixture.so'
    run([env.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
         '-fPIC', '-shared', '-I' + str(source / 'include'),
         source / 'bindings/tests/notification_v1_fixture.c', '-Wl,--no-as-needed',
         library, '-Wl,-rpath,' + str(library.parent), '-o', fixture], source, env)
    tests = []

    def add(name, command, extra=None):
        command = ['cmake', '-E', 'env', 'CUI_TEST_VIRTUAL_DISPLAY=0',
                   *[key + '=' + str(value) for key, value in (extra or {}).items()], *command]
        tests.append('add_test(NAME ' + quote(name) + ' COMMAND ' +
                     ' '.join(map(quote, command)) + ')\nset_tests_properties(' +
                     quote(name) + ' PROPERTIES TIMEOUT 300)')

    go = ['cmake', '-E', 'chdir', stage / 'go', 'go', 'test']
    rust = ['cargo', 'test', '--offline', '--manifest-path', stage / 'rust/Cargo.toml']
    # Full existing portable tests also prove legacy behavior; native lifecycle
    # tests are explicitly disabled, since these contracts need no visible UI.
    add('go_static_legacy_and_v1', go + ['./cui', '-count=1'], {'CUI_VALUE_REAL': '1'})
    add('rust_static_legacy_and_v1', rust + ['--', '--test-threads=1'],
        {'CARGO_TARGET_DIR': build / 'rust-static' / stage.name, 'CUI_VALUE_REAL': '1'})
    dynamic = {'CUI_BRIDGE_LIB_DIR': library.parent, 'CARGO_TARGET_DIR': build / 'rust-dynamic'}
    add('go_dynamic_legacy_and_v1', go + ['-tags', 'cui_dynamic', './cui', '-count=1'],
        {'CUI_BRIDGE_LIBRARY': library, 'CUI_VALUE_REAL': '1'})
    add('rust_dynamic_legacy_and_v1', rust + ['--', '--test-threads=1'], {**dynamic, 'CUI_VALUE_REAL': '1'})
    add('go_interaction_example',
        ['cmake', '-E', 'chdir', stage / 'go', 'go', 'run', '-tags', 'cui_dynamic',
         './examples/interaction_notifications'], {'CUI_BRIDGE_LIBRARY': library})
    add('rust_interaction_example',
        ['cargo', 'run', '--offline', '--manifest-path', stage / 'rust/Cargo.toml',
         '--example', 'interaction_notifications'], dynamic)
    for mode in MODES:
        add('go_protocol_' + mode,
            go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestNotificationV1ProtocolFixture$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': fixture, 'CUI_NOTIFICATION_FIXTURE': mode})
        add('rust_protocol_' + mode,
            rust + ['--test', 'notifications_v1', 'injected_protocol', '--', '--exact'],
            {**dynamic, 'LD_PRELOAD': fixture, 'CUI_NOTIFICATION_FIXTURE': mode})
    if older:
        add('go_older_library', go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestNotificationV1Unavailable$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': older, 'CUI_NOTIFICATION_UNAVAILABLE': '1'})
        add('rust_older_library', rust + ['--test', 'notifications_v1', 'unavailable_old_library', '--', '--exact'],
            {'CUI_BRIDGE_LIB_DIR': older.parent, 'CARGO_TARGET_DIR': build / 'rust-old', 'CUI_NOTIFICATION_UNAVAILABLE': '1'})
    value_fixture = build / 'libcui_go_value_fixture.so'
    value_missing_fixture = build / 'libcui_go_value_missing_fixture.so'
    value_dependency = value_older or library
    value_source = source / 'bindings/go/cui/testdata/value_notifications_provider.c'
    for output, definitions in ((value_fixture, []), (value_missing_fixture, ['-DCUI_VALUE_FIXTURE_MISSING'])):
        if definitions and not value_older:
            continue
        run([env.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
             '-fPIC', '-shared', '-I' + str(source / 'include'), *definitions,
             value_source, '-Wl,--no-as-needed', value_dependency,
             '-Wl,-rpath,' + str(value_dependency.parent), '-o', output], source, env)
    # Rust owns a distinct provider: compiling the Go fixture would silently
    # validate the wrong protocol implementation. All interposition stays dynamic.
    rust_value_fixture = build / 'libcui_rust_value_fixture.so'
    rust_value_missing_fixture = build / 'libcui_rust_value_missing_fixture.so'
    rust_value_source = source / 'bindings/rust/tests/fixtures/value_notifications_provider.c'
    for output, definitions in ((rust_value_fixture, []),
                                (rust_value_missing_fixture, ['-DCUI_VALUE_FIXTURE_MISSING'])):
        if definitions and not value_older:
            continue
        run([env.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
             '-fPIC', '-shared', '-I' + str(source / 'include'), *definitions,
             rust_value_source, '-Wl,--no-as-needed', value_dependency,
             '-Wl,-rpath,' + str(value_dependency.parent), '-o', output], source, env)
    # With an initial-V1 dependency, Rust must link that same bridge too: a
    # current bridge could otherwise satisfy the intentionally missing export.
    rust_value_dynamic = {**dynamic, 'CUI_BRIDGE_LIB_DIR': value_dependency.parent,
                          'CARGO_TARGET_DIR': build / 'rust-value-protocol'}
    for mode in VALUE_MODES:
        if mode == 'missing' and not value_older:
            continue
        provider = value_missing_fixture if mode == 'missing' else value_fixture
        add('go_value_protocol_' + mode,
            go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestValueNotificationV1Protocol$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': provider, 'CUI_VALUE_FIXTURE': mode})
        rust_provider = rust_value_missing_fixture if mode == 'missing' else rust_value_fixture
        add('rust_value_protocol_' + mode,
            rust + ['--test', 'value_notifications_v1', 'synthetic_protocol', '--', '--exact'],
            {**rust_value_dynamic, 'LD_PRELOAD': rust_provider, 'CUI_VALUE_FIXTURE': mode})
    for mode in ('unavailable', 'no-v1'):
        add('go_interactions_' + mode,
            go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestInteractionNotificationV1Negotiation$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': value_fixture, 'CUI_VALUE_FIXTURE': mode})
        add('rust_interactions_' + mode,
            rust + ['--test', 'value_notifications_v1', 'interaction_notification_negotiation', '--', '--exact'],
            {**rust_value_dynamic, 'LD_PRELOAD': rust_value_fixture, 'CUI_VALUE_FIXTURE': mode})
    # These component fixtures describe the same V1 bytes for all runtimes.
    component_fixture = build / 'libcui_component_value_fixture.so'
    run([env.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
         '-fPIC', '-shared', '-I' + str(source / 'include'),
         source / 'bindings/node/test/value-notifications-provider.c', '-Wl,--no-as-needed',
         library, '-Wl,-rpath,' + str(library.parent), '-o', component_fixture], source, env)
    for mode in ('picker-subset', 'picker-bad-date', 'picker-bad-time', 'picker-bad-color',
                 'picker-unadvertised'):
        add('go_' + mode,
            go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestPickerNotificationV1Protocol$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': component_fixture, 'CUI_VALUE_FIXTURE': mode})
        add('rust_' + mode,
            rust + ['--test', 'value_notifications_v1', 'picker_notification_protocol', '--', '--exact'],
            {**dynamic, 'LD_PRELOAD': component_fixture, 'CUI_VALUE_FIXTURE': mode})
    add('go_command_invalid_index',
        go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestCommandNotificationV1Protocol$', '-count=1'],
        {'CUI_BRIDGE_LIBRARY': component_fixture, 'CUI_VALUE_FIXTURE': 'command-bad-index'})
    add('rust_command_invalid_index',
        rust + ['--test', 'value_notifications_v1', 'command_notification_protocol', '--', '--exact'],
        {**dynamic, 'LD_PRELOAD': component_fixture, 'CUI_VALUE_FIXTURE': 'command-bad-index'})
    add('go_tree_invalid_expansion',
        go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestTreeNotificationV1Protocol$', '-count=1'],
        {'CUI_BRIDGE_LIBRARY': component_fixture, 'CUI_VALUE_FIXTURE': 'tree-bad-expansion'})
    add('rust_tree_invalid_expansion',
        rust + ['--test', 'value_notifications_v1', 'tree_notification_protocol', '--', '--exact'],
        {**dynamic, 'LD_PRELOAD': component_fixture, 'CUI_VALUE_FIXTURE': 'tree-bad-expansion'})
    add('go_tree_activation_invalid_owner',
        go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestTreeActivationV1Protocol$', '-count=1'],
        {'CUI_BRIDGE_LIBRARY': component_fixture, 'CUI_VALUE_FIXTURE': 'tree-activation-bad-owner'})
    add('rust_tree_activation_invalid_owner',
        rust + ['--test', 'value_notifications_v1', 'tree_activation_protocol', '--', '--exact'],
        {**dynamic, 'LD_PRELOAD': component_fixture, 'CUI_VALUE_FIXTURE': 'tree-activation-bad-owner'})
    if partial:
        add('go_interactions_partial_provider',
            go + ['-tags', 'cui_dynamic', './cui', '-run',
                  '^Test(InteractionNotificationV1MixedFIFO|PickerInteractionV1|CommandInteractionV1|TreeInteractionV1|TreeRowActivationV1)$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': partial, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
        add('rust_interactions_partial_provider',
            rust + ['--test', 'value_notifications_v1', 'real_interaction_notification_v1_mixed_fifo', '--', '--exact'],
            {**dynamic, 'LD_LIBRARY_PATH': partial.parent, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
        add('rust_picker_interactions_partial_provider',
            rust + ['--test', 'value_notifications_v1', 'real_picker_interactions', '--', '--exact'],
            {**dynamic, 'LD_LIBRARY_PATH': partial.parent, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
        add('rust_command_interactions_partial_provider',
            rust + ['--test', 'value_notifications_v1', 'real_command_interactions', '--', '--exact'],
            {**dynamic, 'LD_LIBRARY_PATH': partial.parent, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
        add('rust_tree_interactions_partial_provider',
            rust + ['--test', 'value_notifications_v1', 'real_tree_interactions', '--', '--exact'],
            {**dynamic, 'LD_LIBRARY_PATH': partial.parent, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
        add('rust_tree_activation_partial_provider',
            rust + ['--test', 'value_notifications_v1', 'real_tree_row_activation', '--', '--exact'],
            {**dynamic, 'LD_LIBRARY_PATH': partial.parent, 'CUI_EXPECT_PARTIAL_INTERACTIONS': '1'})
    if value_older:
        add('go_value_older_library',
            go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestValueNotificationV1TextFIFO$', '-count=1'],
            {'CUI_BRIDGE_LIBRARY': value_older, 'CUI_VALUE_OLD': '1'})
        for mode, provider in (('unavailable', value_fixture), ('missing', value_missing_fixture)):
            add('go_value_no_drain_' + mode,
                go + ['-tags', 'cui_dynamic', './cui', '-run', '^TestValueNotificationV1TextFIFO$', '-count=1'],
                {'CUI_BRIDGE_LIBRARY': provider, 'CUI_VALUE_FIXTURE': mode, 'CUI_VALUE_OLD': '1'})
        rust_value_old = {'CUI_BRIDGE_LIB_DIR': value_older.parent,
                          'CARGO_TARGET_DIR': build / 'rust-value-old', 'CUI_VALUE_OLD': '1'}
        rust_no_drain = rust + ['--test', 'value_notifications_v1',
                               'real_text_fifo_or_older_library_no_drain', '--', '--exact']
        add('rust_value_older_library', rust_no_drain, rust_value_old)
        for mode, provider in (('unavailable', rust_value_fixture), ('missing', rust_value_missing_fixture)):
            add('rust_value_no_drain_' + mode, rust_no_drain,
                {**rust_value_old, 'LD_PRELOAD': provider, 'CUI_VALUE_FIXTURE': mode})
    else:
        print('Go/Rust value older-library, missing-export and no-drain compatibility cases deferred: supply --value-older-library', flush=True)
    harness = build / 'harness'
    harness.mkdir(exist_ok=True)
    (harness / 'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.20)\n'
        'project(NotificationBindings NONE)\nenable_testing()\n' + '\n'.join(tests) + '\n')
    run(['cmake', '-S', harness, '-B', build / 'ctest'], source, env)
    run([sys.executable, source / 'scripts/test_local.py', '--build-dir', build / 'ctest'], source, env)
    return 0


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(str(error), file=sys.stderr)
        raise SystemExit(1)
