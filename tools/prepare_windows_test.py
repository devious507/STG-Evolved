#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Assemble a Windows-only, non-release test folder from the existing build."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


PACKAGE = re.compile(r'^\s*set\(([^\s()]+)_PACKAGE_FOLDER_RELEASE\s+"([^"\r\n]+)"\s*\)\s*$', re.I | re.M)
DLL = re.compile(r'^\s*([A-Za-z0-9_.-]+\.dll)\s*$', re.I | re.M)
API_SET = re.compile(r'^(api-ms-win-|ext-ms-win-)', re.I)


def package_roots(metadata):
    result = {}
    for path in sorted(metadata.glob('*-release-x86_64-data.cmake')):
        for name, folder in PACKAGE.findall(path.read_text(encoding='utf-8')):
            key = name.lower()
            candidate = Path(folder)
            if not candidate.is_absolute() or not candidate.is_dir():
                raise ValueError(f'Invalid Conan package directory for {name}: {folder}')
            if key in result and result[key] != candidate:
                raise ValueError(f'Conflicting Conan package directories for {name}')
            result[key] = candidate
    if 'net-snmp' not in result:
        raise ValueError('No Net-SNMP package directory found in Conan metadata')
    return result


def copy_unique(source, destination):
    existing = next((p for p in destination.parent.iterdir()
                     if p.name.lower() == destination.name.lower()), None)
    if existing:
        if hashlib.sha256(existing.read_bytes()).digest() != hashlib.sha256(source.read_bytes()).digest():
            raise ValueError(f'Conflicting DLL name: {source.name}')
        return
    shutil.copy2(source, destination)


def imported_dlls(output):
    return {name.lower() for name in DLL.findall(output)}


def scan_dependencies(folder, dumpbin, system_dir):
    binaries = [p for p in folder.rglob('*') if p.is_file() and p.suffix.lower() in ('.exe', '.dll')]
    packaged = {p.name.lower(): p for p in folder.iterdir() if p.is_file()}
    missing = set()
    for binary in binaries:
        result = subprocess.run([str(dumpbin), '/nologo', '/dependents', str(binary)],
                                capture_output=True, text=True, errors='replace', check=True)
        dependencies = imported_dlls(result.stdout)
        if binary.suffix.lower() == '.exe' and not dependencies:
            raise ValueError(f'Could not read imported DLLs for {binary.name}')
        for dll in dependencies:
            if API_SET.match(dll) or dll in packaged:
                continue
            if (binary.parent / dll).is_file() or (system_dir / dll).is_file():
                continue
            missing.add(f'{binary.relative_to(folder)}: {dll}')
    if missing:
        raise ValueError('Unresolved imported DLLs:\n' + '\n'.join(sorted(missing)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', required=True, type=Path, help='CMake build directory')
    parser.add_argument('--conan', required=True, type=Path, help='Conan generator directory')
    parser.add_argument('--qt', required=True, type=Path, help='Qt msvc2022_64 directory')
    parser.add_argument('--output', required=True, type=Path, help='new destination directory')
    args = parser.parse_args()
    if sys.platform != 'win32':
        parser.error('This packaging helper must run on Windows')
    executable = args.build / 'stg_evolved.exe'
    deployqt = args.qt / 'bin' / 'windeployqt.exe'
    dumpbin = shutil.which('dumpbin.exe')
    if not executable.is_file() or not deployqt.is_file() or not dumpbin:
        parser.error('Missing executable, windeployqt.exe, or dumpbin.exe; use the x64 Native Tools prompt')
    roots = package_roots(args.conan)
    net_bin = roots['net-snmp'] / 'bin'
    if not any(p.name.lower() == 'netsnmp.dll' for p in net_bin.glob('*.dll')):
        parser.error('The Conan Net-SNMP package does not contain bin/netsnmp.dll')
    if args.output.exists():
        parser.error(f'Destination already exists; choose a new path: {args.output}')
    args.output.mkdir(parents=True)
    shutil.copy2(executable, args.output / executable.name)
    for name, root in roots.items():
        for dll in sorted((root / 'bin').glob('*.dll')):
            copy_unique(dll, args.output / dll.name)
        licenses = root / 'licenses'
        if licenses.is_dir():
            shutil.copytree(licenses, args.output / 'licenses' / name)
    license_file = Path(__file__).resolve().parents[1] / 'LICENSE'
    if not license_file.is_file():
        raise ValueError('Project LICENSE not found')
    (args.output / 'licenses').mkdir(exist_ok=True)
    shutil.copy2(license_file, args.output / 'licenses' / 'STG-Evolved-LICENSE.txt')

    before = {p.name.lower(): hashlib.sha256(p.read_bytes()).digest()
              for p in args.output.glob('*.dll')}
    subprocess.run([str(deployqt), '--release', '--no-compiler-runtime',
                    str(args.output / executable.name)], check=True)
    for name, digest in before.items():
        candidates = [p for p in args.output.glob('*.dll') if p.name.lower() == name]
        if len(candidates) != 1 or hashlib.sha256(candidates[0].read_bytes()).digest() != digest:
            raise ValueError(f'Qt deployment changed a Conan DLL: {name}')
    if not (args.output / 'platforms' / 'qwindows.dll').is_file():
        raise ValueError('Qt Windows platform plugin was not deployed')
    system_root = os.environ.get('SystemRoot')
    if not system_root:
        raise ValueError('SystemRoot is not set')
    scan_dependencies(args.output, dumpbin, Path(system_root) / 'System32')

    (args.output / 'README-test.txt').write_text(
        'STG Evolved Windows feasibility test; not a release.\n'
        'Copy this entire folder to the target and run stg_evolved.exe.\n'
        'The target may need the Microsoft Visual C++ x64 Redistributable.\n'
        'This helper checks imported DLLs, not all dynamically loaded dependencies.\n'
        'Source and GPL license: https://github.com/devious507/STG-Evolved\n'
        'Qt license and source information: https://doc.qt.io/qt-6/licensing.html\n'
        'Net-SNMP source: https://www.net-snmp.org/download.html\n'
        'OpenSSL source: https://www.openssl.org/source/\n'
        'Conan package license files are included under licenses when provided.\n',
        encoding='utf-8')
    print(f'Test folder prepared: {args.output}')
    print('Verify the window and SNMP polling on the target; this is not a release package.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f'Packaging failed: {exc}', file=sys.stderr)
        sys.exit(1)
