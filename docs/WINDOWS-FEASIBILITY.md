# Windows feasibility build

This is a development build procedure, not a packaged release. The feasibility branch built and opened on the maintainer's Windows 11 x86-64 PC; seven automated suites passed and simulator-dependent tests were not run. Windows x86-64, Visual C++ 2022, CMake 3.25+, Ninja, Qt 6.12, and Conan 2 are expected. Use a Qt build matching the MSVC x64 compiler and a Release Conan profile with the dynamic MSVC runtime.

The tested setup uses Qt 6.12.1 under `%USERPROFILE%\stg-windows\Qt`, MSVC 19.44.35230, CMake 3.31.6, Ninja 1.12.1, and Conan 2.35.0. The Windows CMake configuration requires Qt 6.12.1 exactly. The checked-in Conan manifest, MSVC x64 Release profile, and lockfile record the tested Net-SNMP recipe and its dependency recipe revisions. The profile selects Ninja and the dynamic MSVC runtime; Conan's default Visual Studio generator settings are incompatible with Ninja.

The lockfile pins recipe revisions, not binary package revisions or all toolchain binaries. It does not guarantee identical binaries, and a missing package may need to be rebuilt. The existing successful build used the following package IDs and revisions; compare Conan's installation output to these if matching the tested binaries is important:

```text
net-snmp/5.9.5.2:27ba575c71dad97d32f902cd355901f265ca1340#1efb8b4e808bda6fdb1f68061a83cdea
openssl/3.6.5:111e012ac7b80f8c6c869ac11bbd7c66155c6ede#026839b9defa3eca6101ee2820ceae61
pcre/8.45:b7bb93786ba403a1a0730c2ab8756e0be832c5af#9f47fa05d45628c320adb48b5c0251ef
zlib/1.4:0d6dd492a7d31822b2f2686ec67bbaef586416a3#0821ef60cf293beab9ba940fc3f84f1d
```

Install the locked dependencies into a new generator directory. This may download or build missing packages, and requires the Conan profile's MSVC toolchain to be available:

```cmd
cd /d "%USERPROFILE%\stg-windows\STG-Evolved"
"%USERPROFILE%\stg-windows\.venv\Scripts\conan.exe" install packaging\windows\conanfile.txt -pr:h=packaging\windows\msvc-x64-release.profile -pr:b=packaging\windows\msvc-x64-release.profile --lockfile=packaging\windows\conan.lock --output-folder="%USERPROFILE%\stg-windows\conan-locked" --build=missing
```

From an **x64 Native Tools Command Prompt for VS 2022**, after obtaining a checkout containing these changes, set up the runtime paths and configure a Release build:

```cmd
cd /d "%USERPROFILE%\stg-windows\STG-Evolved"
call "%USERPROFILE%\stg-windows\conan-locked\conanrun.bat"
set "PATH=%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64\bin;%PATH%"
cmake -S . -B build-windows-locked -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="%USERPROFILE%\stg-windows\conan-locked\conan_toolchain.cmake" -DCMAKE_PREFIX_PATH="%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64"
cmake --build build-windows-locked
ctest --test-dir build-windows-locked --output-on-failure
```

The Conan Net-SNMP package provides a library rather than an `snmpd` simulator. Without an independently installed simulator, CMake disables the standalone SNMP integration test and the two simulator-dependent window test cases report skips. Other tests still run; do not treat those skipped checks as passed. With a compatible `snmpd`, provide its absolute path through `-DNETSNMPD_EXECUTABLE=...` and verify that its configuration is supported before interpreting simulator tests.

After a successful build, run `build-windows-locked\stg_evolved.exe` from the same prompt to check the window. The earlier, unlocked feasibility build was transferred to a separate datacenter Windows VM, where the maintainer confirmed successful interface discovery and live monitoring against the CMTS. The VM has no development stack; its registered Visual C++ x64 runtime is version 14.50.35719.00. Its Windows version and behavior without that runtime have not been verified. Simulator testing and Windows release packaging remain separate validation steps.

## Portable test folder

From the same x64 Native Tools prompt, after building successfully, create a **new** test folder with:

```cmd
"%USERPROFILE%\stg-windows\.venv\Scripts\python.exe" tools\prepare_windows_test.py --build build-windows-locked --conan "%USERPROFILE%\stg-windows\conan-locked" --qt "%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64" --msvc-crt "PATH_TO_LICENSED_VISUAL_STUDIO\VC\Redist\MSVC\VERSION\x64\Microsoft.VC143.CRT" --require-clean --output "%USERPROFILE%\stg-windows\stg-portable-with-crt"
```

Replace the `--msvc-crt` example with the actual x64 release CRT directory from a licensed Visual Studio installation. The helper requires a version directory of at least 14.52, the baseline selected for this test; it does not independently verify each DLL's file version. Use a non-preview redistributable at least as recent as the compiler and all packaged dependencies; retain its provenance and comply with the applicable Microsoft terms and redistribution list. Do not use `debug_nonredist` files. The helper includes the CRT DLLs unmodified, checks their architecture, and rejects missing imported CRT DLLs even if installed on the build host. App-local copies must be updated and redistributed by the project when needed.

The helper refuses to overwrite an existing destination and checks that the build cache points to the supplied source, Conan, and Qt directories. It cleans and rebuilds the application target before packaging, removing other generated build products in that build directory. Close any running executable from that directory first. `--require-clean` rejects tracked source changes; it does not check untracked files. The generated README records the source commit, tracked dirty state, and executable SHA-256. The helper gathers DLLs from the Conan package directories recorded in the build metadata, uses Qt's `windeployqt` for Qt libraries and plugins, copies available dependency notices, and checks imported DLLs with `dumpbin`. If it fails, the incomplete folder remains for inspection; choose a new output path before retrying.

The helper omits app-local `dxcompiler.dll`, `dxil.dll`, and `d3dcompiler_47.dll`, and requires the Qt software renderer `opengl32sw.dll`. It fails if any of those three omitted DLL names appear anywhere in the output. The Microsoft Visual C++ runtime DLLs remain app-local. The maintainer reported that the earlier test folder continued to launch, discover the CMTS interface and graph live traffic on the Windows 10 VM after renaming those three app-local graphics DLLs. On that VM, `d3dcompiler_47.dll` was present in System32; `dxcompiler.dll` and `dxil.dll` were not. The maintainer also reported the app worked after renaming the same three app-local files on the Windows 11 build PC, where `d3dcompiler_47.dll` was present in System32. A clean Windows 11 VM and other graphics fallback configurations were not tested. The revised helper's output has not yet been validated on Windows.

Copy the entire folder to the target PC and launch `stg_evolved.exe` from that folder. The helper makes no registry changes. Static import inspection cannot discover every dynamically loaded component. The earlier folder without app-local CRT failed on a Windows 10 VM with runtime 14.12, and worked after the x64 redistributable was installed. After restoring the snapshot from before that installation, the maintainer reported that the locked folder with app-local CRT launched, discovered an interface, and graphed live CMTS traffic without installing the newer runtime. The VM reports Windows 10 Home 22H2, build 19045.6456. The later runtime registry query produced no visible output, so the post-restore runtime version is not confirmed; runtime 14.12.25810.00 was observed before the newer runtime was installed. The tested folder's README records source commit `cdbf581bddd810ea1043d63e4eda95014eaa06ea` and executable SHA-256 `ce3e8bb0135a8fd426edfd126bc12399c755a7eaab284b43098ba0fa1952dd48`; these are reported values, not independently recomputed here. Microsoft recommends a [runtime at least as recent as the build tools](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). This remains an unsigned feasibility build, not a release package.

## Release package and notices audit

The maintainer supplied a recursive inventory of the Windows 10-tested folder. It lists the executable, `netsnmp.dll`, Qt Core, Gui, Widgets, Network and Svg DLLs, Qt platform and other plugins and translations, Visual C++ runtime DLLs, and DirectX and software OpenGL graphics DLLs. The `licenses` directory contains the project license plus Net-SNMP, OpenSSL, PCRE and zlib license files. The inventory does not include Qt module or third-party license texts. The helper checks imported DLLs and records the executable hash; actual binary versions, publisher signatures, license text contents and provenance have not been independently verified.

Before release, review every deployed binary and associated license, copyright notice, third-party attribution and source obligation. In particular, the helper does not collect or verify complete Qt module and third-party notices, and it copies Conan license directories only when they exist without checking completeness. Generic project, Qt, Net-SNMP and OpenSSL source links in the test README have not been verified as sufficient for the exact versions and builds. Confirm corresponding source availability and applicable GPL/LGPL obligations for the actual Qt modules and other components, including any modifications and build instructions. Confirm the Microsoft CRT files' provenance and redistribution terms and keep them unmodified; see the [Visual Studio 2026 redistribution list](https://learn.microsoft.com/en-us/visualstudio/releases/2026/redistribution). Qt's [licensing overview](https://doc.qt.io/qt-6/licensing.html) describes its license options.

The test folder is not a signed release ZIP. Full notice/source review, release artifact signing and verification, and clean-machine testing of the actual release ZIP remain outstanding.
