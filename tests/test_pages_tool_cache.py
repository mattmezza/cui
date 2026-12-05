#!/usr/bin/env python3
"""Offline Pages cache contracts; no tools installed and no browsers launched."""
import ast
import hashlib
import io
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
from textwrap import dedent
import unittest
from unittest.mock import patch
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import prepare_gallery_shaping as shaping

WORKFLOW = ROOT / '.github/workflows/pages.yml'
CACHE = 'actions/cache@0057852bfaa89a56745cba8c7296529d2fc39830'


def job(text, name):
    section = text.split('  '+name+':\n', 1)[1]
    return re.split(r'\n  [\w-]+:\n', section, maxsplit=1)[0]


def steps(section):
    return re.split(r'(?m)^      - ', section)[1:]


def named(section, name):
    return next(step for step in steps(section) if step.startswith('name: '+name+'\n'))


def overrides_managed_chromium(source):
    for node in ast.walk(ast.parse(source)):
        if not isinstance(node, ast.Call) or not isinstance(node.func, ast.Attribute):
            continue
        if node.func.attr != 'add_argument' or not any(
            isinstance(arg, ast.Constant) and arg.value == '--chromium' for arg in node.args
        ):
            continue
        for option in node.keywords:
            if option.arg == 'default' and (
                not isinstance(option.value, ast.Constant) or option.value.value is not None
            ):
                return True
    return False


def validate(text):
    errors = []
    build, browser = job(text, 'build'), job(text, 'browser-checks')
    default = job(text, 'build-default')
    for section in (build, default, browser):
        setup = next(step for step in steps(section) if step.startswith('uses: actions/setup-python@'))
        if "python-version: '3.12'\n          cache: pip\n          cache-dependency-path: .github/workflows/pages.yml" not in setup:
            errors.append('pip cache must follow pinned Python/workflow inputs')
        install = next(step for step in steps(section) if step.startswith('name: Install pinned '))
        if 'if:' in install or 'python -m pip install uv==0.10.8 ziglang==0.16.0' not in install:
            errors.append('pinned installation must always run')
    if 'timeout-minutes: 20' not in named(browser, 'Install pinned build and browser tools'):
        errors.append('browser tool installation must have a bounded timeout')
    browser_install = named(browser, 'Install pinned build and browser tools')
    for required in ('uv run --with playwright==1.58.0', 'playwright install --only-shell chromium',
                     'chromium.launch(headless=True,', 'playwright install-deps chromium'):
        if required not in browser_install:
            errors.append('incomplete pinned Chromium installation or launch: '+required)
    if 'cache-hit' in text or 'continue-on-error' in text:
        errors.append('cache must not bypass installation or checks')
    caches = [step for section in (build, browser) for step in steps(section) if 'uses: actions/cache@' in step]
    expected = {
        'Cache pinned regex toolchain archives': [
            'build/regex-toolchain/channel.toml', 'build/regex-toolchain/host.tar.xz',
            'build/regex-toolchain/wasi.tar.xz'],
        'Cache pinned shaping archives': ['build/gallery-shaping-archives/'+name for name in shaping.ARCHIVES],
        'Cache pinned browser Python dependencies': ['~/.cache/uv'],
        'Cache pinned Chromium headless shell downloads': ['~/.cache/ms-playwright'],
    }
    if len(caches) != len(expected) or any('uses: '+CACHE not in step for step in caches):
        errors.append('cache actions must use the reviewed immutable revision')
    for step in caches:
        name = step.splitlines()[0].removeprefix('name: ')
        paths = []
        for line in step.splitlines():
            if line.startswith('          path: ') and line.strip() != 'path: |':
                paths.append(line.split('path: ', 1)[1])
            elif line.startswith('            ') and not line.lstrip().startswith('pages-'):
                paths.append(line.strip())
        if paths != expected.get(name) or 'if:' in step:
            errors.append('cache paths must contain only the approved inputs: '+name)
        if '${{ runner.os }}-${{ runner.arch }}' not in step:
            errors.append('cache must isolate host OS and architecture')
        if name == 'Cache pinned regex toolchain archives':
            if "hashFiles('backends/regex/pin.json')" not in step or 'restore-keys:' in step:
                errors.append('Rust archive key must match checksum pins exactly')
        if name == 'Cache pinned shaping archives':
            if "hashFiles('scripts/prepare_gallery_shaping.py')" not in step or 'restore-keys:' in step:
                errors.append('shaping archive key must match checksum pins exactly')
        if name == 'Cache pinned Chromium headless shell downloads':
            if 'pages-chromium-shell-' not in step or 'playwright1.58.0' not in step or 'restore-keys:' in step:
                errors.append('Chromium cache must match the headless shell and Playwright version exactly')
        if name == 'Cache pinned browser Python dependencies':
            prefix = 'pages-uv-${{ runner.os }}-${{ runner.arch }}-py3.12-uv0.10.8-pw1.58.0-shard${{ matrix.shard }}-'
            if prefix+"${{ hashFiles('tests/**/*.py') }}" not in step or '            '+prefix+'\n' not in step:
                errors.append('uv cache must retain per-shard dependency keys and scoped fallback')
    prepare = named(build, 'Prepare checksum-verified private optional regex toolchain')
    if 'if:' in prepare or 'run: python scripts/prepare_regex_toolchain.py --cache build/regex-toolchain' not in prepare:
        errors.append('cached Rust inputs must always be checksum-verified and installed')
    prepare_shaping = named(build, 'Prepare verified shaping SDK and fonts')
    shared_build = named(build, 'Build actual CUI WebAssembly gallery')
    shaped_check = named(browser, 'Verify opt-in shaped text downloads and Canvas fallback')
    if ('if:' in prepare_shaping
            or 'python scripts/prepare_gallery_shaping.py --cache build/gallery-shaping-archives --output build/gallery-shaping'
            not in prepare_shaping
            or build.index(prepare_shaping) >= build.index(shared_build)
            or '--wasi-sdk build/gallery-shaping/sdk --shaped-fonts build/gallery-shaping/fonts' not in shared_build
            or '--optional-shaped-text' not in shared_build
            or 'tests/web/test_shaped_gallery.py --directory build/web --with-variants' not in shaped_check):
        errors.append('the publishable gallery must gate both renderers with verified inputs')
    for section, cache_name, consumer_name in (
        (build, 'Cache pinned regex toolchain archives', 'Prepare checksum-verified private optional regex toolchain'),
        (build, 'Cache pinned shaping archives', 'Prepare verified shaping SDK and fonts'),
        (browser, 'Cache pinned browser Python dependencies', 'Install pinned build and browser tools'),
        (browser, 'Cache pinned Chromium headless shell downloads', 'Install pinned build and browser tools'),
    ):
        if section.index('name: '+cache_name) > section.index('name: '+consumer_name):
            errors.append('cache restored after its consumer')
    for step in steps(browser):
        if 'matrix.shard ==' in step and not re.search(r'(?m)^        if: \$\{\{ matrix\.shard == [1-5] \}\}$', step):
            errors.append('browser check must use a defined shard: '+step.splitlines()[0])
    for required in ('shard: [1, 2, 3, 4, 5]', 'fail-fast: false', 'needs: [build, browser-checks]',
                     'contents: read', 'python tests/test_pages_tool_cache.py'):
        if required not in text:
            errors.append('missing existing gate or cache contract: '+required)
    for probe in ('spinner_contract_gallery', 'stepper_visual_gallery', 'hover_card_release', 'control_surface_shadow_gallery'):
        invocation = 'uv run tests/web/test_' + probe + '.py --directory build/web'
        if invocation not in browser:
            errors.append('gallery probe requires the shared built directory: '+probe)

    default_command = 'run: python scripts/build_web.py --output build/web-default'
    if '    needs:' in default or default_command not in default or 'build/web-default' in build:
        errors.append('the default gallery must be built independently of the publishable gallery')
    if '    needs: [build, build-default]' not in browser:
        errors.append('browser checks must wait for both gallery builds')

    upload = named(default, 'Share the default gallery with regex acceptance checks')
    download = named(browser, 'Download the default gallery for regex acceptance')
    for transfer in (upload, download):
        fields = {line.strip() for line in transfer.splitlines()}
        if not {'name: gallery-default-test-inputs', 'path: build/web-default'} <= fields:
            errors.append('default gallery artifact must use its own name and directory')
    if 'include-hidden-files: true' not in upload or 'if-no-files-found: error' not in upload:
        errors.append('default gallery artifact must include dotfiles and fail when absent')
    acceptance = named(browser, 'Optional and default gallery regex acceptance and IME')
    if (
        'if: ${{ matrix.shard == 1 }}' not in download
        or 'if: ${{ matrix.shard == 1 }}' not in acceptance
        or '--directory build/web --default-directory build/web-default\n' not in acceptance
        or browser.index(download) >= browser.index(acceptance)
    ):
        errors.append('only the regex acceptance shard must fetch the default gallery before testing both builds')
    return errors


BROWSER_STUB = """
python() { return 0; }
uv() {
  test "$1 $2 $3" = "run --with playwright==1.58.0" || return 99
  shift 3
  case "$1 $2" in
    "playwright install")
      echo install >> commands
      test "$3 $4" = "--only-shell chromium" && test "$install_failure" = 0
      ;;
    "playwright install-deps")
      echo install-deps >> commands
      test "$3" = chromium && test "$dependency_failure" = 0
      ;;
    "python -c")
      echo probe >> commands
      if test -e probed; then
        test "$retry_failure" = 0
      else
        touch probed
        test -z "$first_error" || { echo "$first_error" >&2; return 1; }
      fi
      ;;
    *) return 99 ;;
  esac
}
"""


class BrowserInstallTests(unittest.TestCase):
    def setUp(self):
        browser = job(WORKFLOW.read_text(), 'browser-checks')
        install = named(browser, 'Install pinned build and browser tools')
        self.script = BROWSER_STUB + dedent(install.split('run: |\n', 1)[1])

    def run_install(self, error='', install_failure='0', dependency_failure='0', retry_failure='0'):
        with tempfile.TemporaryDirectory() as directory:
            result = subprocess.run(
                ['bash', '-e', '-s', '--', error, install_failure, dependency_failure, retry_failure],
                input=('first_error=$1 install_failure=$2 dependency_failure=$3 retry_failure=$4\n'
                       + self.script),
                cwd=directory, text=True, capture_output=True, timeout=5,
            )
            commands = (Path(directory) / 'commands').read_text().splitlines()
        if error and install_failure == '0':
            self.assertIn(error, result.stdout)
        return result.returncode, commands

    def test_ready_runner_skips_system_package_install(self):
        self.assertEqual(self.run_install(), (0, ['install', 'probe']))

    def test_missing_libraries_install_dependencies_and_recheck(self):
        for error in ('Host system is missing dependencies to run browsers.',
                      'error while loading shared libraries: libexample.so'):
            with self.subTest(error=error):
                self.assertEqual(self.run_install(error),
                                 (0, ['install', 'probe', 'install-deps', 'probe']))

    def test_other_launch_failure_stops_without_installing_packages(self):
        error = 'Chromium launch timed out'
        self.assertEqual(self.run_install(error), (1, ['install', 'probe']))

    def test_failed_install_and_retry_fail_the_step(self):
        error = 'Host system is missing dependencies to run browsers.'
        self.assertEqual(self.run_install(install_failure='1'), (1, ['install']))
        self.assertEqual(self.run_install(error, dependency_failure='1'),
                         (1, ['install', 'probe', 'install-deps']))
        self.assertEqual(self.run_install(error, retry_failure='1'),
                         (1, ['install', 'probe', 'install-deps', 'probe']))


class ShapingInputTests(unittest.TestCase):
    def test_verify_then_extract_exact_sdk_and_fonts_offline(self):
        def write_tar(path, entries):
            with tarfile.open(path, 'w') as archive:
                for name, content in entries.items():
                    member = tarfile.TarInfo(name)
                    member.size = len(content)
                    archive.addfile(member, io.BytesIO(content))

        with tempfile.TemporaryDirectory() as directory:
            cache = Path(directory) / 'cache'
            cache.mkdir()
            write_tar(cache / 'wasi-sdk.tar.gz', {shaping.SDK + '/VERSION': b'34.0\n'})
            write_tar(cache / 'adwaita-fonts.tar.xz', {
                'adwaita-fonts-51.0/sans/AdwaitaSans-Regular.ttf': b'sans',
                'adwaita-fonts-51.0/sans/AdwaitaSans-Italic.ttf': b'sans italic',
                'adwaita-fonts-51.0/mono/AdwaitaMono-Regular.ttf': b'mono',
                'adwaita-fonts-51.0/mono/AdwaitaMono-Italic.ttf': b'mono italic',
                'adwaita-fonts-51.0/LICENSE': b'Adwaita notice',
            })
            with ZipFile(cache / 'noto-arabic.zip', 'w') as archive:
                archive.writestr('NotoSansArabic/hinted/ttf/NotoSansArabic-Regular.ttf', b'arabic')
                archive.writestr('OFL.txt', b'Noto notice')
            pins = {name: (url, hashlib.sha256((cache / name).read_bytes()).hexdigest())
                    for name, (url, _) in shaping.ARCHIVES.items()}
            output = Path(directory) / 'output'
            with patch.object(shaping, 'ARCHIVES', pins), patch.object(shaping, 'urlopen') as network:
                shaping.prepare(cache, output)
                self.assertEqual((output / 'sdk' / 'VERSION').read_text(), '34.0\n')
                self.assertEqual({font.stem: font.read_bytes() for font in (output / 'fonts').glob('*.ttf')},
                                 {'regular': b'sans', 'italic': b'sans italic', 'mono': b'mono',
                                  'mono-italic': b'mono italic', 'arabic': b'arabic'})
                for notice in ('Adwaita notice', 'Noto notice'):
                    self.assertIn(notice, (output / 'fonts' / 'LICENSE.txt').read_text())
                (cache / 'noto-arabic.zip').write_bytes(b'corrupt distribution')
                rejected = Path(directory) / 'rejected'
                with self.assertRaisesRegex(ValueError, 'archive checksum mismatch'):
                    shaping.prepare(cache, rejected)
                self.assertFalse(rejected.exists())
                network.assert_not_called()


class CacheTests(unittest.TestCase):
    def test_actual_workflow(self):
        self.assertEqual(validate(WORKFLOW.read_text()), [])

    def test_browser_probes_use_the_managed_headless_shell(self):
        probes = (ROOT / 'tests' / 'web').glob('test_*.py')
        overrides = sorted(path.name for path in probes
                           if overrides_managed_chromium(path.read_text(encoding='utf-8')))
        self.assertEqual(overrides, [])

    def test_rejects_host_specific_browser_defaults(self):
        self.assertTrue(overrides_managed_chromium(
            "parser.add_argument('--chromium', default=Path.home() / 'chromium')"))
        self.assertFalse(overrides_managed_chromium("parser.add_argument('--chromium')"))

    def test_rejects_broad_or_unpinned_caches(self):
        source = WORKFLOW.read_text()
        for before, after in (
            (CACHE, 'actions/cache@v4'),
            ('build/regex-toolchain/host.tar.xz', 'build/regex-toolchain'),
            ('path: ~/.cache/uv', 'path: ~/.cache'),
            ('playwright1.58.0', 'playwright-latest'),
            ('pages-chromium-shell-', 'pages-chromium-'),
            ("hashFiles('backends/regex/pin.json')", "hashFiles('README.md')"),
            ('-py3.12-uv0.10.8-pw1.58.0-shard${{ matrix.shard }}-', '-shared-'),
        ):
            with self.subTest(after=after):
                self.assertTrue(validate(source.replace(before, after)))

    def test_cache_hits_never_skip_checks_or_integrity(self):
        source = WORKFLOW.read_text()
        for before, after in (
            ('run: python scripts/prepare_regex_toolchain.py', "if: steps.cache.outputs.cache-hit != 'true'\n        run: python scripts/prepare_regex_toolchain.py"),
            ('python -m pip install uv==0.10.8', 'python -m pip install uv==latest'),
            ('uv run --with playwright==1.58.0', 'uv run --with playwright==latest'),
            ('chromium.launch(headless=True,', 'chromium.launch(headless=False,'),
            ('playwright install --only-shell chromium', 'playwright install chromium'),
            ('needs: [build, browser-checks]', 'needs: build'),
        ):
            with self.subTest(after=after):
                self.assertTrue(validate(source.replace(before, after)))

    def test_rejects_browser_checks_assigned_to_missing_shards(self):
        source = WORKFLOW.read_text().replace('matrix.shard == 5', 'matrix.shard == 6', 1)
        self.assertTrue(any('defined shard' in error for error in validate(source)))

    def test_default_gallery_runs_in_parallel_and_reaches_its_browser_check(self):
        source = WORKFLOW.read_text()
        for before, after in (
            ('  build-default:\n', '  build-default:\n    needs: build\n'),
            ('needs: [build, build-default]', 'needs: build'),
            ('name: gallery-default-test-inputs', 'name: gallery-test-inputs'),
            ('path: build/web-default', 'path: build/web'),
            ('Download the default gallery for regex acceptance\n        if: ${{ matrix.shard == 1 }}',
             'Download the default gallery for regex acceptance\n        if: ${{ matrix.shard == 2 }}'),
            ('--default-directory build/web-default', '--default-directory build/web'),
        ):
            with self.subTest(after=after):
                self.assertTrue(validate(source.replace(before, after, 1)))

    def test_gallery_probes_require_the_shared_artifact(self):
        source = WORKFLOW.read_text()
        for probe in ('spinner_contract_gallery', 'stepper_visual_gallery', 'hover_card_release', 'control_surface_shadow_gallery'):
            invocation = 'tests/web/test_' + probe + '.py --directory build/web'
            with self.subTest(probe=probe):
                self.assertTrue(validate(source.replace(invocation, invocation.split(' --directory')[0])))

    def test_stalled_installation_remains_a_bounded_failure(self):
        source = WORKFLOW.read_text()
        self.assertTrue(validate(source.replace('timeout-minutes: 20', '')))
        self.assertTrue(validate(source.replace('timeout-minutes: 20',
                                               'timeout-minutes: 20\n        continue-on-error: true')))

    def test_literal_shell_blocks_parse(self):
        lines = WORKFLOW.read_text().splitlines()
        for i, line in enumerate(lines):
            if line.strip() != 'run: |':
                continue
            indent = len(line)-len(line.lstrip())
            body = []
            for following in lines[i+1:]:
                if following.strip() and len(following)-len(following.lstrip()) <= indent:
                    break
                body.append(following[indent+2:])
            result = subprocess.run(['bash', '-n'], input='\n'.join(body), text=True, capture_output=True)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
