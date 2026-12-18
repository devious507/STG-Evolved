# Functional requirements

Status: planning baseline, subject to maintainer review.

## Required initial capabilities

| ID | Outcome / acceptance |
| --- | --- |
| R01 | A user can enter a device hostname or address, SNMP version, applicable credentials, and two numeric OIDs, then start and stop monitoring without external infrastructure. |
| R02 | SNMPv1 and v2c devices can be queried using read-only requests. Where supported, the requested OIDs and device uptime are obtained in one request. |
| R03 | Each series independently supports cumulative counter rates and absolute gauge values. Counter32 and Counter64 are correctly interpreted when supplied by the protocol; Counter64 does not require SNMPv1 support. |
| R04 | Counter rates reflect measured elapsed time; monotonic local timing is an explicit fallback when usable device timing is unavailable. Unusable deltas are omitted, not invented. |
| R05 | Rollover, device reboot, counter discontinuity, missing or malformed values and timeouts do not generate false traffic spikes or false zero readings. |
| R06 | A continuously scrolling two-series chart displays valid samples, with clear units, legends and gaps or explicit markers for invalid samples. The default workflow is simple. |
| R07 | Users can configure polling interval and request timeout, select auto or fixed graph scaling and change graph direction. Polling remains bounded and responsive under slow or unavailable targets. |
| R08 | Current, average and maximum measurements can be viewed per series. Counter-rate data support bits/s and bytes/s display. Gauge units are not implicitly converted to traffic rates. Missing samples are excluded from statistics; valid zero values are included. The statistics window is labeled. |
| R09 | Configurations can be saved and loaded without requiring registry entries or a database. Secrets are not exported by default and never appear in ordinary diagnostic output. |
| R10 | Optional CSV logging and bounded log rotation are available. Logs distinguish valid values from errors and contain timestamps without credentials. Logging failure is visible and does not freeze the UI. |
| R11 | Independent sessions can monitor different targets or OIDs concurrently; stopping or closing one does not disrupt another. Separate instances or windows may fulfill this requirement. |
| R12 | The app works on Windows x86-64 and as one universal macOS app containing arm64 and x86-64 executables. Normal monitoring needs no elevated privilege, installer, cloud account or service. |
| R13 | Core monitoring behavior is consistent across required platforms and GUI interaction remains responsive. |

## Planned defaults to review

- Two series; suggested traffic OIDs are selected by the user, not silently assumed.
- A one-second default interval; allow sub-second operation down to a proposed 100 ms where target latency permits.
- Use high-capacity interface octet counters where supported; preserve support for legacy 32-bit counters.
- Bounded, in-memory graph history. A fixed duration or sample count is to be selected during design.
- No automatic credential persistence in exported files. Optional OS credential storage is a design candidate.

## Candidates for subsequent scope

SNMPv3 (including authenticated/encrypted sessions), IPv6 transport, interface selection by name or index, additional series, dark mode and importing eligible legacy .stg files. Linux and Windows ARM64 packaging are desirable, not initial release blockers.

## Explicit exclusions

Centralized collection, network-wide discovery, long-term historical databases, alerting, remotely hosted dashboards, plugin frameworks, user accounts, SNMP writes and cloud services.

## Open requirements decisions

- Exact supported minimum OS versions, Linux distributions and packaging formats.
- Polling limits, default timeout, retry behavior and visible history size.
- Exact counter discontinuity and device-time fallback policies, including ambiguous wraps.
- Profile format and optional credential storage policy.
- CSV schema, rotation rules and statistics definition (including time weighting where appropriate).
- Whether optional capabilities move into the first release.
