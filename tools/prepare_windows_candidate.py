#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create an unsigned Windows candidate or preview ZIP from a test folder."""

import argparse
import hashlib
from pathlib import Path
import re
import tempfile
import zipfile

REQUIRED = (
    'stg_evolved.exe', 'netsnmp.dll', 'Qt6Core.dll', 'Qt6Gui.dll',
    'Qt6Widgets.dll', 'Qt6Network.dll', 'Qt6Svg.dll', 'opengl32sw.dll', 'platforms/qwindows.dll',
    'vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll',
    'licenses/STG-Evolved-LICENSE.txt', 'licenses/qt/README.txt',
    'licenses/qt/LLVMPIPE-NOTICE.txt', 'licenses/qt/LLVM-NOTICE.txt',
    'licenses/qt/QT-DEPENDENCY-NOTICES.txt', 'licenses/qt/QT-FILE-NOTICES.txt',
    'licenses/qt/qtbase/LICENSES/GPL-3.0-only.txt',
    'licenses/qt/qtbase/LICENSES/LGPL-3.0-only.txt',
    'licenses/qt/qtbase/src/gui/util/LICENSE.XSVG.txt',
    'licenses/qt/qttranslations/LICENSES/BSD-3-Clause.txt',
    'licenses/net-snmp/COPYING', 'licenses/openssl/LICENSE.txt',
    'licenses/pcre/LICENCE', 'licenses/zlib/LICENSE', 'README-test.txt',
)


def prepare(folder, output_dir, version, expected_commit=None):
    folder, output_dir = folder.resolve(), output_dir.resolve()
    version_match = re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+-(rc|preview)\.[0-9]+', version)
    if not version_match:
        raise ValueError('Version must look like 1.0.0-rc.1 or 0.1.0-preview.2')
    preview = version_match.group(1) == 'preview'
    if preview and (not expected_commit or not re.fullmatch(r'[0-9a-fA-F]{40,64}', expected_commit)):
        raise ValueError('A full expected source commit is required for a preview')
    if not folder.is_dir() or not output_dir.is_dir():
        raise ValueError('Input and output directories must exist')
    if output_dir == folder or folder in output_dir.parents:
        raise ValueError('Output directory must be outside the input folder')
    for path in folder.rglob('*'):
        if path.is_symlink():
            raise ValueError(f'Symbolic link is not allowed: {path}')
    for name in REQUIRED:
        if not (folder / name).is_file():
            raise ValueError(f'Missing required file: {name}')
    provenance = (folder / 'README-test.txt').read_text(encoding='utf-8')
    match = re.search(r'^Executable SHA-256: ([0-9a-fA-F]{64})$', provenance, re.M)
    commit = re.search(r'^Source commit: ([0-9a-fA-F]{40,64}) \(([^\n]+)\)\.$', provenance, re.M)
    digest = hashlib.sha256((folder / 'stg_evolved.exe').read_bytes()).hexdigest()
    if not match or digest.lower() != match.group(1).lower() or not commit:
        raise ValueError('Executable hash or source metadata does not match README-test.txt')
    if commit.group(2) != 'tracked files clean':
        raise ValueError('Test folder must be built from clean tracked source')
    if expected_commit and commit.group(1).lower() != expected_commit.lower():
        raise ValueError('Test folder source commit does not match expected commit')
    name = f'stg-evolved-{version}-windows-x64-unsigned.zip'
    archive = output_dir / name
    checksum = output_dir / (name + '.sha256')
    if archive.exists() or checksum.exists():
        raise ValueError('Candidate ZIP or checksum already exists')
    if preview:
        text = (f'STG Evolved {version} — unsigned Windows preview\n'
                'Extract the entire ZIP and run stg_evolved.exe.\n'
                'Windows may warn about an unfamiliar unsigned application.\n'
                f'Source commit: {commit.group(1)}\n'
                f'Executable SHA-256: {digest}\n'
                f'Source: https://github.com/devious507/STG-Evolved/tree/{commit.group(1)}\n'
                'License notices and Qt source references are in licenses/.\n'
                'Microsoft Visual C++ runtime DLLs are included alongside the application.\n')
    else:
        text = (f'STG Evolved {version} — unsigned Windows release candidate\n'
                'Extract the entire ZIP and run stg_evolved.exe.\n'
                'This candidate is for testing and is not a signed release.\n'
                'License notices and Qt source references are in licenses/.\n'
                'Build provenance, source commit, and executable hash are in README-test.txt.\n')
    # Build outside the input and publish the two files only after the ZIP is complete.
    with tempfile.TemporaryDirectory(dir=output_dir) as tmp:
        temporary = Path(tmp) / name
        with zipfile.ZipFile(temporary, 'w', compression=zipfile.ZIP_DEFLATED, allowZip64=True) as z:
            z.writestr('README-preview.txt' if preview else 'README-candidate.txt', text)
            for path in sorted(folder.rglob('*')):
                if path.is_file() and not (preview and path == folder / 'README-test.txt'):
                    z.write(path, path.relative_to(folder).as_posix())
        checksum_text = f'{hashlib.sha256(temporary.read_bytes()).hexdigest()}  {name}\n'
        # Exclusive creation prevents overwriting existing artifacts.
        created = False
        try:
            with archive.open('xb') as dest:
                created = True
                with temporary.open('rb') as src:
                    while chunk := src.read(1024 * 1024):
                        dest.write(chunk)
            with checksum.open('x', encoding='ascii', newline='\n') as dest:
                dest.write(checksum_text)
        except OSError:
            if created:
                archive.unlink(missing_ok=True)
            raise
    return archive, checksum


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--folder', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True, help='existing output directory')
    parser.add_argument('--version', required=True, help='version, e.g. 1.0.0-rc.1 or 0.1.0-preview.2')
    parser.add_argument('--expected-commit', help='full source commit (required for previews)')
    args = parser.parse_args()
    try:
        archive, checksum = prepare(args.folder, args.output, args.version, args.expected_commit)
    except (OSError, ValueError, zipfile.BadZipFile) as exc:
        parser.exit(1, f'Candidate preparation failed: {exc}\n')
    print(f'Unsigned archive: {archive}\nSHA-256 file: {checksum}')


if __name__ == '__main__':
    main()
