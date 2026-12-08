"""Exercise incremental Makefile behavior with a tiny real C++ fixture."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('make') and shutil.which('g++'),
                     'Linux, GNU Make and g++ are required')
class BuildTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        shutil.copyfile(ROOT / 'Makefile', self.root / 'Makefile')
        (self.root / 'scripts').mkdir()
        shutil.copyfile(ROOT / 'scripts/reset_app_data.py', self.root / 'scripts/reset_app_data.py')
        self.write('src/value.hpp', 'int value();\n')
        self.write('src/main.cpp', '#include "value.hpp"\nint main() { return value(); }\n')
        self.write('src/scene.cpp', '#include "value.hpp"\nint value() { return 0; }\n')
        for name in ('ui_checks', 'detector_window_checks_linux', 'education_checks'):
            self.write(f'tests/{name}.cpp', '// Empty integration-test fixture.\n')
        self.make('build')

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)

    def make(self, *args):
        # Fake pkg-config success to avoid fetching raylib for this minimal app.
        result = subprocess.run(['make', '-j2', 'PKG_CONFIG=true', *args], cwd=self.root,
                                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout)
        return result.stdout

    def times(self):
        return {str(path.relative_to(self.root)): path.stat().st_mtime_ns
                for path in (self.root / 'build/obj').rglob('*.o')}

    def test_unchanged_build_does_no_work(self):
        before = self.times()
        executable = (self.root / 'LightLab2D').stat().st_mtime_ns
        output = self.make('build')
        self.assertEqual(before, self.times())
        self.assertEqual(executable, (self.root / 'LightLab2D').stat().st_mtime_ns)
        self.assertNotIn('g++', output)

    def test_source_edit_recompiles_only_that_object(self):
        before = self.times()
        self.write('src/scene.cpp', '#include "value.hpp"\nint value() { return 0; } // Changed\n')
        self.make('build')
        changed = [name for name, time in self.times().items() if before[name] != time]
        self.assertEqual(changed, ['build/obj/src/scene.o'])

    def test_header_edit_recompiles_dependents(self):
        before = self.times()
        self.write('src/value.hpp', 'int value(); // Changed declaration comment\n')
        self.make('build')
        changed = {name for name, time in self.times().items() if before[name] != time}
        self.assertEqual(changed, {'build/obj/src/scene.o', 'build/obj/src/main.o'})

    def test_flag_change_recompiles_objects(self):
        before = self.times()
        self.make('build', 'CXXFLAGS=-std=c++17 -O0 -DTEST_BUILD_FLAG=1')
        self.assertTrue(all(before[name] != time for name, time in self.times().items()))

    def test_link_flag_change_only_relinks(self):
        before = self.times()
        binary = (self.root / 'build/LightLab2D').stat().st_mtime_ns
        self.make('build', 'LDFLAGS=-Wl,--as-needed')
        self.assertEqual(before, self.times())
        self.assertNotEqual(binary, (self.root / 'build/LightLab2D').stat().st_mtime_ns)

    def test_clean_preserves_dependencies_and_reports(self):
        self.write('build/raylib/cache-marker', 'keep')
        self.write('build/test-results/report-marker', 'keep')
        self.make('clean')
        self.assertFalse((self.root / 'build/obj').exists())
        self.assertFalse((self.root / 'LightLab2D').exists())
        self.assertTrue((self.root / 'build/raylib/cache-marker').exists())
        self.assertTrue((self.root / 'build/test-results/report-marker').exists())

    def test_rebuild_resets_only_temporary_app_data_and_recompiles(self):
        data = self.root / 'test-data'
        self.write('test-data/LightLab2D/experiments.labbook', 'old notebook')
        self.write('test-data/other-app/keep', 'keep')
        self.write('build/raylib/cache-marker', 'keep')
        before = self.times()
        self.make('rebuild', f'XDG_DATA_HOME={data}', 'JOBS=2')
        self.assertFalse((data / 'LightLab2D').exists())
        self.assertTrue((data / 'other-app/keep').exists())
        self.assertTrue((self.root / 'build/raylib/cache-marker').exists())
        self.assertTrue(all(before[name] != timestamp for name, timestamp in self.times().items()))

    def test_tests_share_application_objects(self):
        before = self.times()
        self.write('tests/optics_tests.cpp', '#include "value.hpp"\nint main() { return value(); }\n')
        self.write('src/optics.cpp', '// Physics fixture.\n')
        self.write('tests/scene_library_tests.cpp', '#include "value.hpp"\nint main() { return value(); }\n')
        self.write('src/scene_library.cpp', '// Persistence fixture.\n')
        self.make('build/optics_tests', 'build/scene_library_tests')
        after = self.times()
        self.assertTrue(all(after[name] == timestamp for name, timestamp in before.items()))
        for name in ('optics_tests', 'scene_library_tests'):
            result = subprocess.run([str(self.root / 'build' / name)], timeout=5)
            self.assertEqual(result.returncode, 0)

    def test_full_reuses_objects_and_launches(self):
        before = self.times()
        output = self.make('full', 'JOBS=2')
        self.assertEqual(before, self.times())
        self.assertIn('./LightLab2D', output)
        self.assertNotIn('g++', output)


if __name__ == '__main__':
    unittest.main()
