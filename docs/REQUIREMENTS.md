# Functional requirements

Status: planning baseline, subject to maintainer review.

## Required initial capabilities

| ID | Outcome / acceptance |
| --- | --- |
| R01 | A user can enter a device hostname or address, SNMP version, applicable credentials, and two numeric OIDs, then start and stop monitoring without external infrastructure. |
| R02 | SNMPv1 and v2c devices can be queried using read-only requests. Where supported, the requested OIDs and device uptime are obtained in one request. |
| R03 | Each series independently supports cumulative counter rates and absolute gauge values. Counter32 and Counter64 are correctly interpreted when supplied by the protocol; Counter64 does not require SNMPv1 support. |
| R04 | Counter rates reflect measured elapsed time. Prefer device `sysUpTime.0` when it increases and its TimeTicks delta converted to milliseconds agrees with monotonic local elapsed time within `max(250 ms, 25% of local elapsed duration)` between two valid counter replies. If device uptime decreases, accept one 32-bit TimeTicks wrap only when `((2^32 − previous) + current) × 10 ms` agrees with local elapsed time under that same tolerance; otherwise classify it as restart/untrustworthy timing. When uptime is missing, malformed or an increasing delta fails that agreement but counters are valid, use positive monotonic local elapsed time only when both replies belong to the same uninterrupted session. Do not impose a separate maximum duration. Counter discontinuity or unavailable/non-positive local elapsed duration produces an invalid sample, not a rate. |
| R05 | Rollover, device reboot, counter discontinuity, missing or malformed values and timeouts do not generate false traffic spikes or false zero readings. Each series may have an optional maximum credible rate in bytes/s, separate from graph scaling. A falling Counter32 is a single rollover only when elapsed time and that limit make exactly one wrap possible; if the limit is unset, the decrease is ambiguous. A falling Counter64 is invalid/reset by default. Any actual timeout, transport/protocol error, malformed counter, rejected uptime decrease, device restart, Counter64 decrease or ambiguous Counter32 decrease establishes a fresh baseline without inferring traffic; the next successful reply is an initial baseline, not a rate. A skipped scheduling tick alone does not discard a slow request or valid prior baseline. |
| R06 | A continuously scrolling two-series chart, rendered by a project-owned Qt Widgets `QPainter` component, displays valid samples, with clear units, legends and gaps or explicit markers for invalid samples. Auto-scale considers valid samples in the rolling 15-minute window only, adds 10% headroom and rounds upward to `1`, `2` or `5 × 10ⁿ`; it recalculates only for a new maximum or when the former maximum ages out. With no valid nonzero value, it uses a 1-unit labeled scale. Fixed scale uses a positive maximum for each applicable scale. Compatible display units share a vertical scale; incompatible units use independent color-associated vertical scales and are never normalized. A value above a fixed maximum is visibly marked as overflow, not clipped or altered in statistics/logs. In normal direction, oldest data is left and newest data is right; reverse direction mirrors the data and time labels. Direction is presentation-only. Its original, MRTG-inspired aesthetic uses a high-contrast grid, clear rate scale, differentiated series and compact summary statistics without copying STG or MRTG artwork, screenshots, source or exact UI layout. The default workflow is simple. |
| R07 | Users can configure an integer polling interval from 100 ms through 2,000,000,000 ms inclusive and an integer request timeout from 100 ms through 60,000 ms inclusive, plus auto or fixed graph scaling and graph direction. Each session has at most one in-flight request, does not automatically retry, and does not queue overlapping requests. A scheduled poll while a request is active is a visible missed-sample event; polling remains bounded and responsive under slow or unavailable targets. |
| R08 | Current, average and maximum measurements can be viewed per series. Counter-rate data support bits/s and bytes/s display. Gauge units are not implicitly converted to traffic rates. Missing samples are excluded from statistics; valid zero values are included. The statistics window is labeled. |
| R09 | Configurations can be saved and loaded as UTF-8 `.stge.ini` files without requiring registry entries or a database. Profiles use a required versioned `[stg_evolved]` section and documented named sections/keys. Secrets are never exported or included in ordinary diagnostic output. Unknown keys produce an acknowledged warning and are ignored; malformed values, missing required keys or unsupported format versions are visible load failures. |
| R10 | Optional per-session CSV logging and bounded log rotation are available. Each row has a UTC RFC 3339 timestamp with milliseconds, measured elapsed time, explicit per-series states, values only when valid, and a sanitized event category without credentials. Rotation retains an integer 1–100 completed files, defaulting to 10, and rotates daily by default; hourly, weekly and monthly rotation are selectable. Logging failure is visible and does not freeze the UI. |
| R11 | Each monitoring window hosts one independent session. Users can create additional windows within the same application process or launch additional application instances to monitor different targets or OIDs concurrently. Stopping or closing one window cancels only its own request, closes only its own log and does not disrupt another session. |
| R12 | The app works on Windows 10 version 22H2 or later and Windows 11, x86-64, and on Apple Silicon macOS versions fully supported by Homebrew. When Homebrew moves a macOS version out of full support, that version is deprecated for STG Evolved; continued operation is not guaranteed. Intel Macs are unsupported. Normal monitoring needs no elevated privilege, cloud account or service. |
| R13 | Core monitoring behavior is consistent across required platforms and GUI interaction remains responsive. |
| R14 | Initial macOS distribution uses a source-built Homebrew formula on Apple Silicon, with declared Homebrew-managed dependencies and a verified source archive checksum; a signed and notarized DMG is not required. Windows distribution uses an unsigned portable `.zip` with privately bundled Qt and Net-SNMP dependencies and a published SHA-256 checksum; a detached project signature is optional. Vendor-provided binaries and their existing signatures remain unmodified. A Windows installer is not required. Applicable license notices and source information accompany distribution. |
| R15 | On macOS, valid command-line GUI launches return control to the terminal promptly and continue running independently, with or without startup options. Help and invalid command-line arguments report synchronously in the terminal. |

## Planned defaults to review

- Two series; visibly prefill editable green inbound Counter64 OID `1.3.6.1.2.1.31.1.1.1.6.1` and blue outbound Counter64 OID `1.3.6.1.2.1.31.1.1.1.10.1`. The final component is ifIndex; confirm or replace it, or choose other OIDs. SNMPv1 requires Counter32 OIDs.
- A 2,000 ms default polling interval. Target latency and the timeout/overlap policy may make some configured intervals impractical.
- A 3,000 ms default request timeout, within the accepted 100–60,000 ms inclusive range. A completed or timed-out request does not trigger catch-up polling; the next request starts at the next regular interval boundary.
- Maximum credible rate is unset by default. When set per series in bytes/s, it is used only to validate Counter32 rollover plausibility; it neither caps measurements nor determines graph scale.
- Retain a bounded rolling 15 minutes of timestamped samples per session. Average and maximum use valid samples in this window; missing, invalid, reset and initial-baseline samples are excluded, while valid zero is included. Current reflects the latest per-series outcome: it is unavailable with its state when that outcome is not valid.
- Use high-capacity interface octet counters where supported; preserve support for legacy 32-bit counters.
- Credentials are entered per session only and are never persisted in exported profiles. Optional OS credential storage is a future candidate.
- CSV logging is disabled by default. When enabled, it retains 10 files and rotates daily unless configured otherwise.

## Candidates for subsequent scope

SNMPv3 (including authenticated/encrypted sessions), IPv6 transport, interface selection by name or index, additional series, dark mode and importing eligible legacy .stg files. Linux and Windows ARM64 packaging are desirable, not initial release blockers.

## Explicit exclusions

Centralized collection, network-wide discovery, long-term historical databases, alerting, remotely hosted dashboards, plugin frameworks, user accounts, SNMP writes and cloud services.

## Open requirements decisions

- Linux distributions and packaging formats.
- Statistics definition for future configurable long timeframes, including time weighting where appropriate.
- Whether optional capabilities move into the first release.
