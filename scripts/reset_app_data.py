#!/usr/bin/env python3
"""Reset Light Lab's saved scenes, notebook, and session for make rebuild."""
import os
from pathlib import Path
import shutil
import sys


def app_data_directory(environ, windows=False):
    if windows:
        base = environ.get('LOCALAPPDATA')
        if not base or not Path(base).is_absolute():
            raise ValueError('LOCALAPPDATA must be an absolute path; app data was not reset.')
        return Path(base) / 'LightLab2D'
    base = environ.get('XDG_DATA_HOME')
    if base and Path(base).is_absolute():
        return Path(base) / 'LightLab2D'
    home_directory = environ.get('HOME')
    if not home_directory or not Path(home_directory).is_absolute():
        raise ValueError('HOME must be an absolute path; app data was not reset.')
    return Path(home_directory) / '.local' / 'share' / 'LightLab2D'


def reset_app_data(directory):
    # Never follow a redirected app directory into another folder.
    if directory.name != 'LightLab2D' or not directory.is_absolute():
        raise ValueError('Refusing to reset a path other than the LightLab2D data directory.')
    if directory.is_symlink():
        raise ValueError('Refusing to reset a symlinked LightLab2D data directory.')
    if directory.exists():
        shutil.rmtree(directory)
        print(f'Reset saved scenes, notebook and session: {directory}')
    else:
        print(f'No saved app data to reset: {directory}')


def main():
    try:
        reset_app_data(app_data_directory(os.environ, windows=os.name == 'nt'))
    except (OSError, ValueError) as error:
        print(f'App data reset failed: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
