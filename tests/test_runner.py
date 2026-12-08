"""Runner regression tests; no compiler, display, or third-party packages needed."""
import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

spec = importlib.util.spec_from_file_location('run_tests', Path(__file__).resolve().parents[1] / 'scripts/run_tests.py')
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)


class RunnerTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)

    def run_python(self, code, timeout=5):
        return runner.run_command('example', [sys.executable, '-c', code], self.directory, timeout)

    def test_success_and_log(self):
        result = self.run_python("print('hello')")
        self.assertEqual(result['status'], 'passed')
        self.assertIn('hello', Path(result['log']).read_text())

    def test_nonzero_exit(self):
        result = self.run_python('raise SystemExit(7)')
        self.assertEqual(result['status'], 'failed')
        self.assertEqual(result['returncode'], 7)

    def test_timeout(self):
        result = self.run_python('import time; time.sleep(20)', timeout=.1)
        self.assertEqual(result['status'], 'failed')
        self.assertIn('Timed out', result['message'])

    def test_missing_executable(self):
        result = runner.run_command('missing', [str(self.directory / 'missing')], self.directory, 1)
        self.assertEqual(result['status'], 'failed')
        self.assertTrue(result['message'])

    def test_zero_exit_with_missing_gui_reports_fails(self):
        result = runner.validate_gui(self.run_python('pass'), self.directory)
        self.assertEqual(result['status'], 'failed')
        self.assertIn('Missing report', result['message'])

    def test_gui_reports_detect_failures(self):
        for name in runner.REPORTS:
            (self.directory / name).write_text('PASS example\n')
        result = runner.validate_gui(self.run_python('pass'), self.directory)
        self.assertEqual(result['status'], 'passed')
        (self.directory / runner.REPORTS[0]).write_text('PASS example\nFAIL regression\n')
        self.assertEqual(runner.validate_gui(result, self.directory)['status'], 'failed')

    def test_json_and_junit_include_failures(self):
        results = [self.run_python('pass'), self.run_python('raise SystemExit(2)')]
        self.assertFalse(runner.write_reports(self.directory, results))
        suite = ET.parse(self.directory / 'junit.xml').getroot()
        self.assertEqual(suite.get('tests'), '2')
        self.assertEqual(suite.get('failures'), '1')
        self.assertTrue((self.directory / 'summary.json').exists())


if __name__ == '__main__':
    unittest.main()
