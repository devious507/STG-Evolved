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
    def test_qt_notices_are_copied_and_missing_required_text_is_rejected(self):
        source = SCRIPT.parents[1] / 'packaging' / 'windows' / 'qt-notices'
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            destination = root / 'notices'
            package.copy_qt_notices(source, destination)
            self.assertEqual((destination / 'LLVMPIPE-NOTICE.txt').read_bytes(),
                             (source / 'LLVMPIPE-NOTICE.txt').read_bytes())
            self.assertTrue((destination / 'qtbase' / 'src' / 'gui' / 'util' / 'LICENSE.XSVG.txt').is_file())
            (destination / 'LLVMPIPE-NOTICE.txt').unlink()
            with self.assertRaisesRegex(ValueError, 'LLVMPIPE-NOTICE'):
                package.copy_qt_notices(destination, root / 'incomplete')

    def test_deploy_qt_omits_system_graphics_compilers(self):
        with mock.patch.object(package.subprocess, 'run') as run:
            package.deploy_qt(Path('windeployqt.exe'), Path('app.exe'))
        run.assert_called_once_with(
            ['windeployqt.exe', '--release', '--no-compiler-runtime',
             '--no-system-d3d-compiler', '--no-system-dxc-compiler', 'app.exe'], check=True)

    def test_graphics_package_requires_renderer_and_rejects_omitted_dlls(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            with self.assertRaisesRegex(ValueError, 'renderer'):
                package.verify_graphics_contents(folder)
            (folder / 'opengl32sw.dll').touch()
            package.verify_graphics_contents(folder)
            subdir = folder / 'plugins'
            subdir.mkdir()
            for name in ('DXCOMPILER.DLL', 'dxil.dll', 'd3dcompiler_47.dll'):
                unwanted = subdir / name
                unwanted.touch()
                with self.assertRaisesRegex(ValueError, 'unexpectedly included'):
                    package.verify_graphics_contents(folder)
                unwanted.unlink()

    def test_runtime_selection_and_copy(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            crt = root / '14.52.37025' / 'x64' / 'Microsoft.VC145.CRT'
            crt.mkdir(parents=True)
            output = root / 'out'
            output.mkdir()
            names = ('msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')
            for name in names:
                (crt / name).write_bytes(name.encode())
            result = mock.Mock(stdout='8664 machine (x64)')
            with mock.patch.object(package.subprocess, 'run', return_value=result):
                files = package.runtime_files(crt, 'dumpbin')
                package.copy_runtime(files, output)
                self.assertEqual({p.name for p in output.iterdir()}, set(names))
                (output / names[0]).write_bytes(b'conflicting')
                with self.assertRaisesRegex(ValueError, 'Conflicting'):
                    package.copy_runtime(files, output)
                (crt / names[0]).unlink()
                with self.assertRaisesRegex(ValueError, 'missing'):
                    package.runtime_files(crt, 'dumpbin')
                (crt / names[0]).touch()
                result.stdout = '14C machine (x86)'
                with self.assertRaisesRegex(ValueError, 'not x64'):
                    package.runtime_files(crt, 'dumpbin')
            older = root / '14.44.35112' / 'x64' / 'Microsoft.VC143.CRT'
            with self.assertRaisesRegex(ValueError, '14.52'):
                package.runtime_files(older, 'dumpbin')
            with self.assertRaisesRegex(ValueError, 'x64 release'):
                package.runtime_files(crt.parent / 'Microsoft.VC145.DebugCRT', 'dumpbin')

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

    def test_runtime_must_be_packaged_even_if_installed_on_build_host(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            folder, system = base / 'app', base / 'system'
            folder.mkdir()
            system.mkdir()
            (folder / 'stg_evolved.exe').touch()
            (system / 'vcruntime140_1.dll').touch()
            result = mock.Mock(stdout='    VCRUNTIME140_1.dll\n')
            with mock.patch.object(package.subprocess, 'run', return_value=result):
                with self.assertRaisesRegex(ValueError, 'must be bundled'):
                    package.scan_dependencies(folder, 'dumpbin', system)
                (folder / 'vcruntime140_1.dll').touch()
                package.scan_dependencies(folder, 'dumpbin', system)


if __name__ == '__main__':
    unittest.main()
