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
MSVC_RUNTIME = re.compile(r'^(?:vcruntime140(?:_\w+)?|msvcp140(?:_\w+)?|concrt140|vccorlib140)\.dll$', re.I)
OMITTED_GRAPHICS_DLLS = {'dxcompiler.dll', 'dxil.dll', 'd3dcompiler_47.dll'}
QT_NOTICE_FILES = (
    'README.txt', 'LLVMPIPE-NOTICE.txt', 'LLVM-NOTICE.txt',
    'QT-DEPENDENCY-NOTICES.txt', 'QT-FILE-NOTICES.txt',
    'qtbase/LICENSES/GPL-3.0-only.txt', 'qtbase/LICENSES/LGPL-3.0-only.txt',
    'qtbase/src/gui/util/LICENSE.XSVG.txt', 'qttranslations/LICENSES/BSD-3-Clause.txt',
)


def cmake_cache(path):
    values = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        if not line or line.startswith(('#', '//')) or ':' not in line or '=' not in line:
            continue
        key, remainder = line.split(':', 1)
        if '=' in remainder:
            values[key] = remainder.split('=', 1)[1]
    return values


def same_path(left, right):
    return os.path.normcase(str(Path(left).resolve())) == os.path.normcase(str(Path(right).resolve()))


def verify_build_inputs(build, source, conan, qt):
    cache = cmake_cache(build / 'CMakeCache.txt')
    expected_paths = {
        'CMAKE_HOME_DIRECTORY': source,
        'CMAKE_TOOLCHAIN_FILE': conan / 'conan_toolchain.cmake',
        'net-snmp_DIR': conan,
        'Qt6_DIR': qt / 'lib' / 'cmake' / 'Qt6',
    }
    for key, expected in expected_paths.items():
        if not cache.get(key) or not same_path(cache[key], expected):
            raise ValueError(f'Build cache {key} does not match the requested source or dependency path')
    if cache.get('CMAKE_BUILD_TYPE') != 'Release' or cache.get('CMAKE_GENERATOR') != 'Ninja':
        raise ValueError('Build must use the Ninja generator and Release configuration')


def source_revision(source):
    revision = subprocess.run(['git', '-C', str(source), 'rev-parse', '--verify', 'HEAD'],
                              capture_output=True, text=True, check=True).stdout.strip()
    if not re.fullmatch(r'[0-9a-fA-F]{40,64}', revision):
        raise ValueError('Unable to determine the source commit')
    status = subprocess.run(['git', '-C', str(source), 'status', '--porcelain', '--untracked-files=no'],
                            capture_output=True, text=True, check=True).stdout
    return revision, bool(status.strip())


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


def runtime_files(crt, dumpbin):
    if crt.parent.name.lower() != 'x64' or not re.fullmatch(r'Microsoft\.VC\d+\.CRT', crt.name, re.I):
        raise ValueError('Specify an x64 release Microsoft.VC*.CRT directory from Visual Studio Redist')
    try:
        version = tuple(int(part) for part in crt.parent.parent.name.split('.'))
    except ValueError:
        raise ValueError('Runtime directory must have a numeric version') from None
    if len(version) < 2 or version < (14, 52):
        raise ValueError('Runtime version 14.52 or newer is required for this tested build')
    files = sorted(p for p in crt.glob('*.dll') if MSVC_RUNTIME.fullmatch(p.name))
    required = {'vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll'}
    if not required.issubset({p.name.lower() for p in files}):
        raise ValueError('The CRT directory is missing required release runtime DLLs')
    for dll in files:
        headers = subprocess.run([dumpbin, '/nologo', '/headers', str(dll)], capture_output=True,
                                 text=True, errors='replace', check=True).stdout
        if not re.search(r'\b8664\s+machine\s+\(x64\)', headers, re.I):
            raise ValueError(f'CRT DLL is not x64: {dll.name}')
    return files


def copy_runtime(files, destination):
    for dll in files:
        copy_unique(dll, destination / dll.name)


def deploy_qt(deployqt, executable):
    subprocess.run([str(deployqt), '--release', '--no-compiler-runtime',
                    '--no-system-d3d-compiler', '--no-system-dxc-compiler',
                    str(executable)], check=True)


def copy_qt_notices(source, destination):
    missing = [name for name in QT_NOTICE_FILES if not (source / name).is_file()]
    if missing:
        raise ValueError('Missing Qt notice files: ' + ', '.join(missing))
    shutil.copytree(source, destination)


def verify_graphics_contents(folder):
    unwanted = [p.relative_to(folder) for p in folder.rglob('*')
                if p.is_file() and p.name.lower() in OMITTED_GRAPHICS_DLLS]
    if unwanted:
        raise ValueError('Omitted graphics DLLs unexpectedly included: ' + ', '.join(map(str, unwanted)))
    if not (folder / 'opengl32sw.dll').is_file():
        raise ValueError('Qt software OpenGL renderer was not deployed')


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
            if MSVC_RUNTIME.match(dll) and dll not in packaged:
                missing.add(f'{binary.relative_to(folder)}: {dll} (must be bundled)')
                continue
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
    parser.add_argument('--msvc-crt', required=True, type=Path, help='licensed x64 release Microsoft.VC*.CRT directory')
    parser.add_argument('--require-clean', action='store_true', help='require clean tracked source')
    args = parser.parse_args()
    if sys.platform != 'win32':
        parser.error('This packaging helper must run on Windows')
    executable = args.build / 'stg_evolved.exe'
    deployqt = args.qt / 'bin' / 'windeployqt.exe'
    dumpbin = shutil.which('dumpbin.exe')
    if not deployqt.is_file() or not dumpbin:
        parser.error('Missing windeployqt.exe or dumpbin.exe; use the x64 Native Tools prompt')
    crt = args.msvc_crt
    crt_files = runtime_files(crt, dumpbin)
    source = Path(__file__).resolve().parents[1]
    if args.output.exists():
        parser.error(f'Destination already exists; choose a new path: {args.output}')
    verify_build_inputs(args.build, source, args.conan, args.qt)
    revision, dirty = source_revision(source)
    if args.require_clean and dirty:
        parser.error('Tracked source has uncommitted changes; --require-clean requires clean source')
    subprocess.run(['cmake', '--build', str(args.build), '--target', 'stg_evolved', '--clean-first'], check=True)
    if not executable.is_file():
        raise ValueError('Build did not produce stg_evolved.exe')
    verify_build_inputs(args.build, source, args.conan, args.qt)
    if source_revision(source) != (revision, dirty):
        raise ValueError('Source revision or tracked state changed during the build')
    roots = package_roots(args.conan)
    net_bin = roots['net-snmp'] / 'bin'
    if not any(p.name.lower() == 'netsnmp.dll' for p in net_bin.glob('*.dll')):
        parser.error('The Conan Net-SNMP package does not contain bin/netsnmp.dll')
    args.output.mkdir(parents=True)
    shutil.copy2(executable, args.output / executable.name)
    executable_hash = hashlib.sha256((args.output / executable.name).read_bytes()).hexdigest()
    for name, root in roots.items():
        for dll in sorted((root / 'bin').glob('*.dll')):
            copy_unique(dll, args.output / dll.name)
        licenses = root / 'licenses'
        if licenses.is_dir():
            shutil.copytree(licenses, args.output / 'licenses' / name)
    copy_runtime(crt_files, args.output)
    license_file = Path(__file__).resolve().parents[1] / 'LICENSE'
    if not license_file.is_file():
        raise ValueError('Project LICENSE not found')
    (args.output / 'licenses').mkdir(exist_ok=True)
    shutil.copy2(license_file, args.output / 'licenses' / 'STG-Evolved-LICENSE.txt')
    copy_qt_notices(source / 'packaging' / 'windows' / 'qt-notices', args.output / 'licenses' / 'qt')

    before = {p.name.lower(): hashlib.sha256(p.read_bytes()).digest()
              for p in args.output.glob('*.dll')}
    deploy_qt(deployqt, args.output / executable.name)
    for name, digest in before.items():
        candidates = [p for p in args.output.glob('*.dll') if p.name.lower() == name]
        if len(candidates) != 1 or hashlib.sha256(candidates[0].read_bytes()).digest() != digest:
            raise ValueError(f'Qt deployment changed a Conan DLL: {name}')
    if not (args.output / 'platforms' / 'qwindows.dll').is_file():
        raise ValueError('Qt Windows platform plugin was not deployed')
    verify_graphics_contents(args.output)
    system_root = os.environ.get('SystemRoot')
    if not system_root:
        raise ValueError('SystemRoot is not set')
    scan_dependencies(args.output, dumpbin, Path(system_root) / 'System32')

    (args.output / 'README-test.txt').write_text(
        'STG Evolved Windows feasibility test; not a release.\n'
        'Copy this entire folder to the target and run stg_evolved.exe.\n'
        'Microsoft Visual C++ runtime DLLs are deployed alongside the application.\n'
        'App-local runtime DLLs must be updated and redistributed by the project.\n'
        f'Microsoft CRT source directory: {crt}\n'
        'Microsoft runtime redistribution: https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files\n'
        'This helper checks imported DLLs, not all dynamically loaded dependencies.\n'
        f'Source commit: {revision} ({"tracked changes present" if dirty else "tracked files clean"}).\n'
        f'Executable SHA-256: {executable_hash}\n'
        'Source and GPL license: https://github.com/devious507/STG-Evolved\n'
        'Qt license and source information: https://doc.qt.io/qt-6/licensing.html\n'
        'Qt, Mesa and LLVM notices and source references: licenses/qt/README.txt\n'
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
