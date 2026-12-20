# STG Evolved

A lightweight, cross-platform desktop utility for viewing live SNMP measurements.

STG Evolved is inspired by the original STG (SNMP Traffic Grapher), a freeware Windows utility written by Leonid Mikhailov. It is an independent implementation, not a fork; the original application's source code is not available.

## Why STG Evolved?

Sometimes a network administrator needs to see what is happening on an interface **right now**, without configuring a monitoring server or waiting for the next scheduled sample.

STG Evolved will be a quick, interactive diagnostic tool that complements existing monitoring systems such as MRTG, LibreNMS and Grafana.

## Project status

**Planning / pre-implementation.** No executable is available yet. The application will use Qt 6.12, C++ and Net-SNMP.

The project will build with CMake 3.25 or later, using Ninja as the default generator and C++17 as its language baseline. Native toolchains are Xcode 16 or later with the macOS 15 SDK on macOS, and MSVC 2022 on Windows.

## Target platforms

| Platform | Architecture | Priority |
| --- | --- | --- |
| Homebrew fully supported macOS versions | Apple Silicon (arm64) | Required |
| Windows 10 version 22H2 or later; Windows 11 | x86-64 | Required |
| Windows | ARM64 | Desirable |
| Linux | x86-64 | Desirable |
| Linux | ARM64 | Desirable |

The application will use Qt 6, C++ and Qt Widgets with a common codebase. Its live graph will be a project-owned `QPainter` renderer. Only Qt modules with terms compatible with GPL-3.0-or-later may be adopted.

macOS support tracks Homebrew's fully supported Apple Silicon macOS versions. When Homebrew moves a macOS version out of full support, that version is deprecated for STG Evolved; it may still work but is no longer a supported target. Intel Macs are not supported. Toolkit and dependency compatibility and actual test coverage must still be verified for each release.

## Distribution

The existing release plan calls for a Developer ID-signed and notarized Apple Silicon macOS `.dmg` containing the application bundle, and a portable Windows `.zip` containing Authenticode-signed executables and dependencies. Release archives will have published SHA-256 checksums and detached project signatures. Qt and Net-SNMP runtime libraries are dynamically linked and bundled privately; no system-installed runtime or service is required. A Homebrew formula is being considered as an alternative macOS distribution approach; it has not yet replaced this plan. Neither planned format requires an installer or elevated privileges for normal monitoring. A per-user Windows installer may be evaluated later as an optional convenience.

## Planned capabilities

- Live scrolling graph with two configurable data series by default.
- Read-only SNMPv1 and SNMPv2c polling, including 64-bit counters where supported by the protocol.
- Counter-rate and absolute gauge measurements.
- Adjustable polling interval, request timeout, graph direction and scale.
- Current, average and maximum measurements; traffic in bits or bytes per second.
- Device uptime-aware rate calculations and explicit indication of missing data.
- Portable, user-managed configuration files.
- Optional CSV logging and log rotation.
- Independent monitoring sessions in separate windows, with no required background service.

Additional series, SNMPv3, IPv6, interface discovery, dark mode and legacy configuration import are candidates for later development. The architecture should accommodate more than two series without complicating the default experience.

## Design principles

- Fast startup, straightforward configuration and minimal resource consumption.
- No required database, server, cloud account, telemetry or subscription.
- No mandatory installation or elevated privileges for normal operation.
- Accurate reporting rather than attractive but misleading graphs.
- Consistent core functionality across supported platforms.
- An original interface appropriate for a modern diagnostic utility. The live graph may use an MRTG-inspired aesthetic—high-contrast grid, clear rate scale, two differentiated series and compact summary statistics—without copying STG or MRTG artwork, screenshots, source or exact UI layout.

## Not a monitoring platform

Network-wide discovery, centralized monitoring, historical databases, alerting engines, remote dashboards, plugins and multi-user administration are outside the initial scope.

## Development

Development is planned with Codex. Review requirements and engineering conventions are documented in [CODEX.md](CODEX.md), with [AGENTS.md](AGENTS.md) as the repository's agent entry point.

- [Functional requirements](docs/REQUIREMENTS.md)
- [Architecture and technical decisions](docs/ARCHITECTURE.md)
- [Original STG compatibility](docs/STG-COMPATIBILITY.md)
- [Testing and acceptance](docs/TESTING.md)
- [Project roadmap](docs/ROADMAP.md)
- [Future features](docs/FUTURE-FEATURES.md)
- [Profile format](docs/PROFILE-FORMAT.md)
- [CSV logging format](docs/CSV-LOGGING.md)

## License

STG Evolved is intended to be licensed under the GNU General Public License, version 3 or later (GPL-3.0-or-later). This preserves recipients' rights to use, study, modify and redistribute the application, including modified versions.

Before dependencies are adopted or releases are distributed, their exact licenses, notices and compatibility with GPL-3.0-or-later must be reviewed. A license notice file and source-file identifiers will be added with the first approved implementation change.

## Acknowledgments

Leonid Mikhailov, author of the original STG, for demonstrating the enduring value of a focused real-time network diagnostic utility.
