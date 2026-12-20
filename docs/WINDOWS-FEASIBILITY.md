# Windows feasibility build

This is a development build procedure, not a packaged release. The Conan and Windows-specific build changes have not yet been compiled or tested on Windows. Windows x86-64, Visual C++ 2022, CMake 3.25+, Ninja, Qt 6.12, and Conan 2 are expected. Use a Qt build matching the MSVC x64 compiler and a Release Conan profile with the dynamic MSVC runtime.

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

After a successful build, run `build-windows-ninja\stg_evolved.exe` from the same prompt to check the window. Runtime network polling, simulator testing, clean-machine deployment, and Windows release packaging remain separate validation steps. Do not record a Windows result until it has actually been observed.
