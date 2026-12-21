# SPDX-License-Identifier: GPL-3.0-or-later
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest import mock

SCRIPT = Path(__file__).resolve().parents[2] / 'tools' / 'prepare_windows_test.py'
spec = importlib.util.spec_from_file_location('prepare_windows_test', SCRIPT)
package = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package)


class PackageTest(unittest.TestCase):
    def test_build_cache_requires_matching_release_inputs(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            build, source, conan, qt = (base / name for name in ('build', 'source', 'conan', 'qt'))
            for directory in (build, source, conan, qt):
                directory.mkdir()
            cache = build / 'CMakeCache.txt'
            cache.write_text(
                f'CMAKE_HOME_DIRECTORY:INTERNAL={source}\n'
                f'CMAKE_TOOLCHAIN_FILE:FILEPATH={conan / "conan_toolchain.cmake"}\n'
                f'net-snmp_DIR:PATH={conan}\n'
                f'Qt6_DIR:PATH={qt / "lib" / "cmake" / "Qt6"}\n'
                'CMAKE_BUILD_TYPE:STRING=Release\nCMAKE_GENERATOR:INTERNAL=Ninja\n')
            package.verify_build_inputs(build, source, conan, qt)
            original = cache.read_text()
            cache.write_text(original.replace(f'net-snmp_DIR:PATH={conan}',
                                              f'net-snmp_DIR:PATH={base / "different"}'))
            with self.assertRaisesRegex(ValueError, 'net-snmp_DIR'):
                package.verify_build_inputs(build, source, conan, qt)
            cache.write_text(original)
            cache.write_text(cache.read_text().replace('=Release', '=Debug'))
            with self.assertRaisesRegex(ValueError, 'Release'):
                package.verify_build_inputs(build, source, conan, qt)

    def test_source_revision_reports_dirty_state(self):
        revision = 'a' * 40
        results = [mock.Mock(stdout=revision + '\n'), mock.Mock(stdout=' M CMakeLists.txt\n')]
        with mock.patch.object(package.subprocess, 'run', side_effect=results):
            self.assertEqual(package.source_revision(Path('/source')), (revision, True))

    def test_package_roots_are_deduplicated_and_references_ignored(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root = base / 'snmp'
            root.mkdir()
            meta = base / 'metadata'
            meta.mkdir()
            line = f'set(net-snmp_PACKAGE_FOLDER_RELEASE "{root}")\n'
            (meta / 'net-snmp-release-x86_64-data.cmake').write_text(
                line + 'set(net-snmp_BIN_DIRS_RELEASE "${net-snmp_PACKAGE_FOLDER_RELEASE}/bin")\n')
            (meta / 'module-net-snmp-release-x86_64-data.cmake').write_text(line)
            self.assertEqual(package.package_roots(meta), {'net-snmp': root})

    def test_missing_or_conflicting_metadata_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            with self.assertRaises(ValueError):
                package.package_roots(base)
            a, b = base / 'a', base / 'b'
            a.mkdir()
            b.mkdir()
            (base / 'net-snmp-release-x86_64-data.cmake').write_text(
                f'set(net-snmp_PACKAGE_FOLDER_RELEASE "{a}")\n')
            (base / 'module-net-snmp-release-x86_64-data.cmake').write_text(
                f'set(net-snmp_PACKAGE_FOLDER_RELEASE "{b}")\n')
            with self.assertRaises(ValueError):
                package.package_roots(base)

    def test_dll_collision_rejects_different_contents(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            dest = base / 'dest'
            dest.mkdir()
            one, two = base / 'one.dll', base / 'two.dll'
            one.write_bytes(b'one')
            two.write_bytes(b'two')
            package.copy_unique(one, dest / 'dependency.dll')
            package.copy_unique(one, dest / 'DEPENDENCY.DLL')
            with self.assertRaises(ValueError):
                package.copy_unique(two, dest / 'DEPENDENCY.DLL')

    def test_dependency_scan_detects_missing_but_accepts_system_and_api_sets(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            folder, system = base / 'app', base / 'system'
            folder.mkdir()
            system.mkdir()
            (folder / 'stg_evolved.exe').touch()
            (folder / 'netsnmp.dll').touch()
            (system / 'kernel32.dll').touch()
            output = '    netsnmp.dll\n    KERNEL32.dll\n    api-ms-win-core-synch-l1-2-0.dll\n    missing.dll\n'
            result = mock.Mock(stdout=output)
            with mock.patch.object(package.subprocess, 'run', return_value=result):
                with self.assertRaisesRegex(ValueError, 'missing.dll'):
                    package.scan_dependencies(folder, 'dumpbin', system)
                (folder / 'missing.dll').touch()
                package.scan_dependencies(folder, 'dumpbin', system)

    def test_dependency_scan_rejects_unparseable_executable_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            (base / 'stg_evolved.exe').touch()
            with mock.patch.object(package.subprocess, 'run', return_value=mock.Mock(stdout='unexpected output')):
                with self.assertRaisesRegex(ValueError, 'Could not read imported DLLs'):
                    package.scan_dependencies(base, 'dumpbin', base)


if __name__ == '__main__':
    unittest.main()
