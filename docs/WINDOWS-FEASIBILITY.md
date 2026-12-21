# Windows feasibility build

This is a development build procedure, not a packaged release. The feasibility branch built and opened on the maintainer's Windows 11 x86-64 PC; seven automated suites passed and simulator-dependent tests were not run. Windows x86-64, Visual C++ 2022, CMake 3.25+, Ninja, Qt 6.12, and Conan 2 are expected. Use a Qt build matching the MSVC x64 compiler and a Release Conan profile with the dynamic MSVC runtime.

The test setup used for this investigation installs Qt 6.12.1 under `%USERPROFILE%\stg-windows\Qt` and Conan generators under `%USERPROFILE%\stg-windows\conan-ninja`. Conan's `net-snmp/5.9.5.2` is installed as a shared library with its transitive dependencies. `CMakeDeps`, `CMakeToolchain`, and `VirtualRunEnv` are enabled. The generated Conan target is `net-snmp::net-snmp`. Generate the toolchain with `-c tools.cmake.cmaketoolchain:generator=Ninja`; Conan's default Visual Studio generator settings are incompatible with a Ninja configuration.

From an **x64 Native Tools Command Prompt for VS 2022**, after obtaining a checkout containing these changes, set up the runtime paths and configure a Release build:

```cmd
cd /d "%USERPROFILE%\stg-windows\STG-Evolved"
call "%USERPROFILE%\stg-windows\conan-ninja\conanrun.bat"
set "PATH=%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64\bin;%PATH%"
cmake -S . -B build-windows-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="%USERPROFILE%\stg-windows\conan-ninja\conan_toolchain.cmake" -DCMAKE_PREFIX_PATH="%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64"
cmake --build build-windows-ninja
ctest --test-dir build-windows-ninja --output-on-failure
```

The Conan Net-SNMP package provides a library rather than an `snmpd` simulator. Without an independently installed simulator, CMake disables the standalone SNMP integration test and the two simulator-dependent window test cases report skips. Other tests still run; do not treat those skipped checks as passed. With a compatible `snmpd`, provide its absolute path through `-DNETSNMPD_EXECUTABLE=...` and verify that its configuration is supported before interpreting simulator tests.

After a successful build, run `build-windows-ninja\stg_evolved.exe` from the same prompt to check the window. The maintainer subsequently transferred the portable test folder to a separate datacenter Windows VM and confirmed successful interface discovery and live monitoring against the CMTS. The VM has no development stack; its registered Visual C++ x64 runtime is version 14.50.35719.00. Its Windows version and behavior without that runtime have not been verified. Simulator testing and Windows release packaging remain separate validation steps.

## Portable test folder

From the same x64 Native Tools prompt, after building successfully, create a **new** test folder with:

```cmd
"%USERPROFILE%\stg-windows\.venv\Scripts\python.exe" tools\prepare_windows_test.py --build build-windows-ninja --conan "%USERPROFILE%\stg-windows\conan-ninja" --qt "%USERPROFILE%\stg-windows\Qt\6.12.1\msvc2022_64" --output "%USERPROFILE%\stg-windows\stg-portable-test"
```

The helper refuses to overwrite an existing destination. It gathers DLLs from the Conan package directories recorded in the build metadata, uses Qt's `windeployqt` for Qt libraries and plugins, copies available dependency notices, and checks imported DLLs with `dumpbin`. If it fails, the incomplete folder remains for inspection; choose a new output path before retrying.

Copy the entire folder to the target PC and launch `stg_evolved.exe` from that folder. The target may need the [Microsoft Visual C++ x64 Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). The helper does not install it or make registry changes. Static import inspection cannot discover every dynamically loaded component. The maintainer confirmed discovery and live CMTS monitoring on a Windows VM without development tools, with x64 runtime 14.50.35719.00 installed. The build used MSVC v14.44; Microsoft recommends a redistributable at least as recent as the build tools. The exact minimum runtime version and launch behavior without it have not been tested. This remains an unsigned feasibility build, not a release package.
