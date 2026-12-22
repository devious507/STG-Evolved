# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest
import zipfile
from unittest import mock

SCRIPT = Path(__file__).resolve().parents[2] / 'tools' / 'prepare_windows_candidate.py'
spec = importlib.util.spec_from_file_location('prepare_windows_candidate', SCRIPT)
candidate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(candidate)


class CandidateTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.folder, self.output = self.root / 'folder', self.root / 'output'
        self.folder.mkdir()
        self.output.mkdir()
        for name in candidate.REQUIRED:
            path = self.folder / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'fixture')
        executable = self.folder / 'stg_evolved.exe'
        digest = hashlib.sha256(executable.read_bytes()).hexdigest()
        (self.folder / 'README-test.txt').write_text(
            f'Source commit: {"a" * 40} (tracked files clean).\nExecutable SHA-256: {digest}\n')
        extra = self.folder / 'translations' / 'qt_en.qm'
        extra.parent.mkdir()
        extra.write_bytes(b'catalog')

    def test_candidate_contains_all_files_and_correct_checksum(self):
        archive, checksum = candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        with zipfile.ZipFile(archive) as z:
            self.assertEqual(z.read('translations/qt_en.qm'), b'catalog')
            self.assertIn('licenses/qt/README.txt', z.namelist())
            self.assertIn('README-test.txt', z.namelist())
            self.assertIn(b'unsigned', z.read('README-candidate.txt'))
        self.assertEqual(checksum.read_text().split()[0], hashlib.sha256(archive.read_bytes()).hexdigest())
        with self.assertRaisesRegex(ValueError, 'already exists'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')

    def test_rejects_modified_executable_and_missing_notice(self):
        (self.folder / 'stg_evolved.exe').write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'hash'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        (self.folder / 'stg_evolved.exe').write_bytes(b'fixture')
        (self.folder / 'licenses/qt/LLVMPIPE-NOTICE.txt').unlink()
        with self.assertRaisesRegex(ValueError, 'LLVMPIPE'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        self.assertEqual(list(self.output.iterdir()), [])

    def test_preview_contains_provenance_without_local_test_readme(self):
        readme = self.folder / 'README-test.txt'
        readme.write_text(readme.read_text() + 'Microsoft CRT source directory: C:\\Users\\private\\CRT\n')
        archive, checksum = candidate.prepare(self.folder, self.output, '0.1.0-preview.2', 'a' * 40)
        with zipfile.ZipFile(archive) as z:
            self.assertNotIn('README-test.txt', z.namelist())
            text = z.read('README-preview.txt').decode('utf-8')
            self.assertIn('unsigned Windows preview', text)
            self.assertIn('a' * 40, text)
            self.assertNotIn('C:\\Users\\private', text)
            self.assertIn('licenses/qt/README.txt', z.namelist())
        self.assertEqual(checksum.read_text().split()[0], hashlib.sha256(archive.read_bytes()).hexdigest())

    def test_preview_requires_matching_full_commit(self):
        for expected in (None, 'a' * 7, 'b' * 40):
            with self.assertRaisesRegex(ValueError, 'commit'):
                candidate.prepare(self.folder, self.output, '0.1.0-preview.2', expected)
        self.assertEqual(list(self.output.iterdir()), [])

    def test_rejects_dirty_build_and_output_inside_input(self):
        readme = self.folder / 'README-test.txt'
        readme.write_text(readme.read_text().replace('tracked files clean', 'tracked changes present'))
        with self.assertRaisesRegex(ValueError, 'clean'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        with self.assertRaisesRegex(ValueError, 'outside'):
            candidate.prepare(self.folder, self.folder, '1.0.0-rc.1')

    def test_missing_qt_plugin_dependency_is_rejected(self):
        (self.folder / 'Qt6Svg.dll').unlink()
        with self.assertRaisesRegex(ValueError, 'Qt6Svg'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')

    def test_missing_qt_license_is_rejected(self):
        (self.folder / 'licenses/qt/qtbase/LICENSES/GPL-3.0-only.txt').unlink()
        with self.assertRaisesRegex(ValueError, 'GPL-3.0-only'):
            candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        self.assertEqual(list(self.output.iterdir()), [])

    def test_failed_archive_copy_removes_partial_zip(self):
        original_open = Path.open

        class FailingOutput:
            def __init__(self, stream):
                self.stream = stream

            def __enter__(self):
                return self

            def __exit__(self, *args):
                self.stream.close()

            def write(self, data):
                raise OSError('disk full')

        def fail_archive(path, mode='r', *args, **kwargs):
            stream = original_open(path, mode, *args, **kwargs)
            if mode == 'xb' and path.suffix == '.zip':
                return FailingOutput(stream)
            return stream

        with mock.patch.object(Path, 'open', fail_archive):
            with self.assertRaisesRegex(OSError, 'disk full'):
                candidate.prepare(self.folder, self.output, '1.0.0-rc.1')
        self.assertEqual(list(self.output.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
