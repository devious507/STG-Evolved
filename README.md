# STG Evolved

A lightweight, cross-platform desktop utility for viewing live SNMP measurements.

STG Evolved is inspired by the original STG (SNMP Traffic Grapher), a freeware Windows utility written by Leonid Mikhailov. It is an independent implementation, not a fork; the original application's source code is not available.

## Why STG Evolved?

Sometimes a network administrator needs to see what is happening on an interface **right now**, without configuring a monitoring server or waiting for the next scheduled sample.

STG Evolved will be a quick, interactive diagnostic tool that complements existing monitoring systems such as MRTG, LibreNMS and Grafana.

## Project status

**Planning / pre-implementation.** No executable is available yet. The programming language, UI toolkit, SNMP library and open-source license are not yet selected.

## Target platforms

| Platform | Architecture | Priority |
| --- | --- | --- |
| macOS | Universal application (Apple Silicon and Intel) | Required |
| Windows | x86-64 | Required |
| Windows | ARM64 | Desirable |
| Linux | x86-64 | Desirable |
| Linux | ARM64 | Desirable |

The application will use a cross-platform desktop toolkit and a common codebase.

## Planned capabilities

- Live scrolling graph with two configurable data series by default.
- Read-only SNMPv1 and SNMPv2c polling, including 64-bit counters where supported by the protocol.
- Counter-rate and absolute gauge measurements.
- Adjustable polling interval, request timeout, graph direction and scale.
- Current, average and maximum measurements; traffic in bits or bytes per second.
- Device uptime-aware rate calculations and explicit indication of missing data.
- Portable, user-managed configuration files.
- Optional CSV logging and log rotation.
- Independent monitoring sessions with no required background service.

Additional series, SNMPv3, IPv6, interface discovery, dark mode and legacy configuration import are candidates for later development. The architecture should accommodate more than two series without complicating the default experience.

## Design principles

- Fast startup, straightforward configuration and minimal resource consumption.
- No required database, server, cloud account, telemetry or subscription.
- No mandatory installation or elevated privileges for normal operation.
- Accurate reporting rather than attractive but misleading graphs.
- Consistent core functionality across supported platforms.
- An original, visually distinct interface appropriate for a modern diagnostic utility.

## Not a monitoring platform

Network-wide discovery, centralized monitoring, historical databases, alerting engines, remote dashboards, plugins and multi-user administration are outside the initial scope.

## Development

Development is planned with Codex. Review requirements and engineering conventions are documented in [CODEX.md](CODEX.md), with [AGENTS.md](AGENTS.md) as the repository's agent entry point.

- [Functional requirements](docs/REQUIREMENTS.md)
- [Architecture and technical decisions](docs/ARCHITECTURE.md)
- [Original STG compatibility](docs/STG-COMPATIBILITY.md)
- [Testing and acceptance](docs/TESTING.md)
- [Project roadmap](docs/ROADMAP.md)

## License

The intent is to release STG Evolved as open-source software. A license will be selected before distributing application source or binaries. No license has been granted by this planning document.

## Acknowledgments

Leonid Mikhailov, author of the original STG, for demonstrating the enduring value of a focused real-time network diagnostic utility.
