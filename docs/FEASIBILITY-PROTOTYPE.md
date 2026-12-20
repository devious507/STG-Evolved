# Net-SNMP / Qt feasibility prototype

Status: authorized prototype only; not the application architecture or release implementation.

## Scope

- Prove a CMake/Ninja C++17 project can link Qt 6.12 Core and Net-SNMP.
- Send one read-only SNMPv1/v2c `GET` containing two measurement OIDs and `sysUpTime.0`.
- Preserve Counter32/Counter64 results as integer values, including values above `2^53`.
- Use Net-SNMP's per-session asynchronous API on a worker thread, with no retries and a cancellation check at least every 50 ms.
- Establish whether the required dependencies—including Net-SNMP's OpenSSL dependency—can be discovered, built and bundled for macOS and Windows.

## Explicit non-goals

- No desktop UI, graph, polling scheduler, measurement engine, profile loader, CSV logger, installer or release artifact.
- No SNMP `SET`, v3, IPv6, persistent credential storage, external service or telemetry.
- No claim of cross-platform validation until each platform has been built and tested.

## Acceptance criteria

1. Configure and build the CMake project with Qt 6.12, CMake 3.25+, Ninja, and Net-SNMP.
2. Run deterministic Counter64 boundary tests without a network device.
3. Demonstrate a local, read-only SNMP simulator request containing exactly the two configured OIDs and `sysUpTime.0`, using the placeholder-only `prototype/fixtures/snmpd.conf` fixture.
4. Demonstrate cancellation of a silent target without allowing more than one outstanding request for the prototype session.
5. Inspect the macOS output and dependency architecture before considering packaging feasibility complete.

## Current environment status

The local machine has CMake 4.5.1, Ninja 1.13.2, Homebrew Qt 6.12.1, Net-SNMP 5.9.5.2, and OpenSSL 4.1.1 available. The default `xcrun` SDK lookup resolves to a missing Command Line Tools SDK, but explicitly selecting Xcode 27.3's macOS 27.3 SDK permits configuration and compilation; this exceeds the Xcode 16+/macOS 15 SDK build-host baseline. The prototype's CMake configuration therefore requires a valid selected SDK and explicit OpenSSL discovery rather than host include paths.

On 2026-12-18, the prototype configured and built with an explicit Xcode SDK, Qt 6.12.1, Net-SNMP, and OpenSSL 4.1.1. Its executable has `LC_BUILD_VERSION` minimum macOS 14.4. Both deterministic tests passed (including the 60-second-timeout cancellation test) when the local-only `127.0.0.1:1162` fixture was permitted; the standalone probe also launched. A temporary local read-only `snmpd` simulator returned a successful three-OID response (`state=0`) and was stopped afterward.

This is not release-target validation: the installed Homebrew Net-SNMP and OpenSSL libraries are arm64-only and declare macOS 27.0 as their own minimum version. Linking them emits an expected warning for the prototype's historical 14.4 target. The current policy supports Apple Silicon macOS versions fully supported by Homebrew; release dependencies and the chosen distribution must be checked against the versions claimed at release time. Intel macOS is no longer a target. Windows build, test, and packaging validation remain unperformed.
