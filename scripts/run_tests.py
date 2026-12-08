#!/usr/bin/env python3
"""Build and run Light Lab checks using only the Python standard library."""
import argparse
import datetime
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
REPORTS = ('ui-checks.txt', 'detector-window-checks.txt', 'education-checks.txt')


def run_command(name, command, directory, timeout):
    """Keep full output on disk; terminate the process tree on timeout."""
    directory.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    result = dict(name=name, command=[str(part) for part in command], status='failed',
                  message='', log=str(directory / 'output.log'))
    with open(result['log'], 'w', encoding='utf-8') as log:
        try:
            process = subprocess.Popen(command, cwd=directory, stdout=log, stderr=subprocess.STDOUT,
                                       start_new_session=os.name != 'nt')
            try:
                result['returncode'] = process.wait(timeout=timeout)
                result['status'] = 'passed' if process.returncode == 0 else 'failed'
                if process.returncode:
                    result['message'] = f'Process exited with code {process.returncode}'
            except subprocess.TimeoutExpired:
                if os.name == 'nt':
                    subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'],
                                   stdout=log, stderr=subprocess.STDOUT, check=False)
                else:
                    os.killpg(process.pid, signal.SIGKILL)
                process.wait()
                result['message'] = f'Timed out after {timeout:g} seconds'
        except OSError as error:
            result['message'] = str(error)
    result['seconds'] = round(time.monotonic() - started, 3)
    return result


def validate_gui(result, directory):
    """A zero exit alone is insufficient: every graphical group must run."""
    failures = []
    for name in REPORTS:
        path = directory / name
        if not path.exists():
            failures.append(f'Missing report: {name}')
            continue
        lines = path.read_text(encoding='utf-8', errors='replace').splitlines()
        if not any(line.startswith('PASS ') for line in lines):
            failures.append(f'No passing checks in {name}')
        failures.extend(f'{name}: {line}' for line in lines if line.startswith('FAIL'))
    if failures:
        result['status'] = 'failed'
        result['message'] = '\n'.join(filter(None, [result['message'], *failures]))
    return result


def write_reports(directory, results):
    passed = all(item['status'] == 'passed' for item in results)
    (directory / 'summary.json').write_text(json.dumps(
        {'passed': passed, 'results': results}, indent=2) + '\n', encoding='utf-8')
    suite = ET.Element('testsuite', name='LightLab2D', tests=str(len(results)),
                       failures=str(sum(item['status'] != 'passed' for item in results)),
                       time=str(round(sum(item['seconds'] for item in results), 3)))
    for item in results:
        case = ET.SubElement(suite, 'testcase', name=item['name'], time=str(item['seconds']))
        if item['status'] != 'passed':
            ET.SubElement(case, 'failure', message=item['message']).text = item['message']
        ET.SubElement(case, 'system-out').text = f"Log: {item['log']}"
    ET.ElementTree(suite).write(directory / 'junit.xml', encoding='utf-8', xml_declaration=True)
    return passed


def gui_command(binary, headless):
    command = [str(binary), '--smoke-test']
    if sys.platform.startswith('linux') and (headless or not os.environ.get('DISPLAY')):
        xvfb = shutil.which('xvfb-run')
        if not xvfb:
            raise RuntimeError('Graphical tests need an X11 display or xvfb-run. '
                               'Install xvfb and xauth, or run --suite core without a display.')
        return [xvfb, '-a', '-s', '-screen 0 1280x800x24', *command]
    if headless and not sys.platform.startswith('linux'):
        raise RuntimeError('--headless is supported on Linux only; Windows needs a desktop session.')
    return command


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--suite', choices=('all', 'core', 'gui'), default='all')
    parser.add_argument('--no-build', action='store_true', help='use existing build/ executables')
    parser.add_argument('--headless', action='store_true', help='use Xvfb on Linux, even with DISPLAY set')
    parser.add_argument('--timeout', type=float, default=180, help='seconds per test process (default: 180)')
    parser.add_argument('--build-timeout', type=float, default=900)
    args = parser.parse_args(argv)
    if args.timeout <= 0 or args.build_timeout <= 0:
        parser.error('timeouts must be positive')
    if not (os.name == 'nt' or sys.platform.startswith('linux')):
        parser.error('the application currently supports Linux and Windows')
    reports = ROOT / 'build' / 'test-results'
    reports.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S-')
    output = Path(tempfile.mkdtemp(prefix=stamp, dir=reports))
    results = []
    extension = '.exe' if os.name == 'nt' else ''

    def record(result):
        results.append(result)
        print(f"{result['status'].upper():6} {result['name']} ({result['seconds']:.2f}s)", flush=True)
        if result['message']:
            print(result['message'], flush=True)

    if not args.no_build:
        if os.name == 'nt':
            command = ['powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
                       str(ROOT / 'build.ps1'), '-Test', '-BuildOnly', '-NoPublish']
        else:
            targets = []
            if args.suite != 'gui':
                targets += ['build/optics_tests', 'build/scene_library_tests']
            if args.suite != 'core':
                targets += ['build/LightLab2D']
            command = ['make', '-C', str(ROOT), *targets]
        record(run_command('build', command, output / 'build', args.build_timeout))
    if not results or results[-1]['status'] == 'passed':
        if args.suite != 'gui':
            for name in ('optics_tests', 'scene_library_tests'):
                record(run_command(name, [str(ROOT / 'build' / (name + extension))],
                                   output / name, args.timeout))
        if args.suite != 'core':
            directory = output / 'gui'
            try:
                command = gui_command(ROOT / 'build' / ('LightLab2D' + extension), args.headless)
                record(validate_gui(run_command('gui', command, directory, args.timeout), directory))
            except RuntimeError as error:
                record(dict(name='gui', status='failed', message=str(error), seconds=0, log=''))
    passed = write_reports(output, results)
    print(f"\n{'PASS' if passed else 'FAIL'} — reports: {output}")
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
