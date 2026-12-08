"""Verify rebuild data resets using temporary folders only."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('reset_app_data', Path(__file__).resolve().parents[1] / 'scripts/reset_app_data.py')
reset = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reset)


class ResetTests(unittest.TestCase):
    def test_linux_paths(self):
        self.assertEqual(reset.app_data_directory({'HOME': '/example/user'}),
                         Path('/example/user/.local/share/LightLab2D'))
        self.assertEqual(reset.app_data_directory({'HOME': '/example/user', 'XDG_DATA_HOME': 'relative'}),
                         Path('/example/user/.local/share/LightLab2D'))
        self.assertEqual(reset.app_data_directory({'XDG_DATA_HOME': '/example/data'}),
                         Path('/example/data/LightLab2D'))

    def test_windows_uses_local_not_roaming_appdata(self):
        base = str(Path(tempfile.gettempdir()).resolve() / 'local')
        self.assertEqual(reset.app_data_directory({'LOCALAPPDATA': base, 'APPDATA': 'roaming'}, windows=True),
                         Path(base) / 'LightLab2D')
        with self.assertRaises(ValueError):
            reset.app_data_directory({'APPDATA': base}, windows=True)

    def test_missing_home_is_rejected(self):
        with self.assertRaises(ValueError):
            reset.app_data_directory({})

    def test_only_app_folder_is_removed(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary).resolve()
            app = base / 'LightLab2D'
            (app / 'scenes').mkdir(parents=True)
            (app / 'scenes/example.lightscene').write_text('scene')
            (app / 'experiments.labbook').write_text('notebook')
            sibling = base / 'other-app'
            sibling.mkdir()
            reset.reset_app_data(app)
            self.assertFalse(app.exists())
            self.assertTrue(sibling.exists())
            reset.reset_app_data(app)  # Already reset is fine.
            with self.assertRaises(ValueError):
                reset.reset_app_data(base)

    def test_symlink_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary).resolve()
            target = base / 'keep'
            target.mkdir()
            app = base / 'LightLab2D'
            try:
                app.symlink_to(target, target_is_directory=True)
            except OSError:
                self.skipTest('symlinks unavailable')
            with self.assertRaises(ValueError):
                reset.reset_app_data(app)
            self.assertTrue(target.exists())
