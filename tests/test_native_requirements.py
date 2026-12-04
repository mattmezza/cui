"""Native requests must fail explicitly when adapters cannot be built."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class NativeRequirements(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = tempfile.TemporaryDirectory(prefix='cui-native-requirements-')
        cls.addClassCleanup(directory.cleanup)
        cls.build_root = Path(directory.name)

    def configure(self, *options, darwin=False):
        # Keep compiler discovery for each target, but reset the CUI options
        # before every case so a preceding configuration cannot affect it.
        directory = self.build_root / ('darwin' if darwin else 'host')
        target = ('-DCMAKE_SYSTEM_NAME=Darwin',
                  '-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY') if darwin else ()
        return subprocess.run(
            ['cmake', '-S', str(ROOT), '-B', str(directory), '-U', 'CUI_*', *target,
             '-DCUI_BUILD_NATIVE=OFF', '-DCUI_BUILD_CPP_EXAMPLE=OFF', *options],
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def test_required_native_fails_without_adapters(self):
        result = self.configure('-DCUI_REQUIRE_NATIVE=ON')
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn('CUI_REQUIRE_NATIVE requires', result.stdout)

    def test_requested_starter_fails_without_adapters(self):
        result = self.configure('-DCUI_BUILD_NATIVE_STARTER=ON')
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn('CUI_BUILD_NATIVE_STARTER requires', result.stdout)

    def test_headless_macos_forces_dummy_and_disables_cross_execution(self):
        result = self.configure('-DCUI_HEADLESS_NATIVE_TESTS=ON', darwin=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        tests = (self.build_root / 'darwin' / 'CTestTestfile.cmake').read_text()
        self.assertIn('SDL_VIDEODRIVER=dummy', tests)
        self.assertIn('SDL_RENDER_DRIVER=software', tests)
        self.assertIn('DISABLED "TRUE"', tests)

    def test_headless_macos_rejects_gpu_tests(self):
        result = self.configure('-DCUI_HEADLESS_NATIVE_TESTS=ON', '-DCUI_GPU_TESTS=ON',
                                darwin=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn('Headless native checks cannot enable GPU', result.stdout)

    def test_portable_build_remains_available(self):
        result = self.configure()
        self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == '__main__':
    unittest.main()
