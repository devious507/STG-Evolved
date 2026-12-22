# STG Evolved

A lightweight, cross-platform desktop utility for viewing live SNMP measurements.

STG Evolved is inspired by the original STG (SNMP Traffic Grapher), a freeware Windows utility written by Leonid Mikhailov. It is an independent implementation, not a fork; the original application's source code is not available.

## Why STG Evolved?

Sometimes a network administrator needs to see what is happening on an interface **right now**, without configuring a monitoring server or waiting for the next scheduled sample.

STG Evolved is a quick, interactive diagnostic tool that complements existing monitoring systems such as MRTG, LibreNMS and Grafana.

## Project status

**macOS preview available.** [Version 0.1.0-preview.1](https://github.com/devious507/STG-Evolved/releases/tag/v0.1.0-preview.1) runs on Apple Silicon Macs and is distributed through Homebrew. Windows has not yet been validated for this preview. Installation and launch have been tested on the maintainer's Mac; a clean-machine installation and other macOS versions have not yet been verified.

The application uses Qt 6.12, C++ and Net-SNMP. It builds with CMake 3.25 or later, using Ninja as the default generator and C++17 as its language baseline. Native toolchain targets are Xcode 16 or later with the macOS 15 SDK on macOS, and MSVC 2022 on Windows.

## Target platforms

| Platform | Architecture | Priority |
| --- | --- | --- |
| Homebrew fully supported macOS versions | Apple Silicon (arm64) | Required |
| Windows 10 version 22H2 or later; Windows 11 | x86-64 | Required |
| Windows | ARM64 | Desirable |
| Linux | x86-64 | Desirable |
| Linux | ARM64 | Desirable |

The application uses Qt Widgets with a common codebase and a project-owned `QPainter` graph renderer. Only Qt modules with terms compatible with GPL-3.0-or-later may be adopted.

macOS support tracks Homebrew's fully supported Apple Silicon macOS versions. When Homebrew moves a macOS version out of full support, that version is deprecated for STG Evolved; it may still work but is no longer a supported target. Intel Macs are not supported. Toolkit and dependency compatibility and actual test coverage must still be verified for each release.

## Distribution

Install the macOS preview on Apple Silicon using [Homebrew](https://brew.sh/) and Apple's command-line developer tools:

```sh
brew install devious507/tap/stg-evolved
stg_evolved
```

Homebrew builds the application from source and manages its dependencies. Run `stg_evolved --help` for command-line options. The current preview requires Qt 6.12; a future Homebrew Qt upgrade outside that series may require an update. See the [Homebrew packaging notes](packaging/homebrew/README.md) for testing and release details.

On macOS, a normal launch returns the terminal prompt while the window continues running. Command-line help and argument errors are displayed in the terminal before the application starts.

Windows distribution remains planned as an unsigned portable `.zip` with privately bundled dependencies and a published SHA-256 checksum. A detached signature is optional. Windows may warn about or block an unfamiliar unsigned application. Normal monitoring requires no elevated privileges or background service.

## Preview capabilities

- Live scrolling graph with two configurable data series by default.
- Read-only SNMPv1 and SNMPv2c polling, including 64-bit counters where supported by the protocol.
- Configurable counter OIDs, polling interval and request timeout.
- Interface discovery and selection, with counter OIDs and credible-rate limits populated when available.
- Current, minimum, average and maximum rates, with bits/s or bytes/s display.
- Device uptime-aware rate calculations and explicit indication of missing data.

Planned capabilities include gauge measurements, graph direction and fixed scale, portable configuration files, CSV logging and multiple monitoring windows. Additional series, SNMPv3, IPv6 and legacy configuration import are candidates for later development. The architecture should accommodate more than two series without complicating the default experience.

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

Review requirements and engineering conventions are documented in [CODEX.md](CODEX.md), with [AGENTS.md](AGENTS.md) as the repository's agent entry point.

- [Functional requirements](docs/REQUIREMENTS.md)
- [Architecture and technical decisions](docs/ARCHITECTURE.md)
- [Original STG compatibility](docs/STG-COMPATIBILITY.md)
- [Testing and acceptance](docs/TESTING.md)
- [Project roadmap](docs/ROADMAP.md)
- [Future features](docs/FUTURE-FEATURES.md)
- [Profile format](docs/PROFILE-FORMAT.md)
- [CSV logging format](docs/CSV-LOGGING.md)

## License

STG Evolved is licensed under the [GNU General Public License, version 3 or later](LICENSE) (GPL-3.0-or-later). This preserves recipients' rights to use, study, modify and redistribute the application, including modified versions.

Homebrew installs Qt, Net-SNMP and OpenSSL separately; their distributions provide their respective license notices and source information. Dependency licensing and notices should be reviewed when release dependencies change.

## Acknowledgments

Leonid Mikhailov, author of the original STG, for demonstrating the enduring value of a focused real-time network diagnostic utility.
