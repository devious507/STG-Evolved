# Testing and acceptance

Status: planned tests, not executed results. No implementation exists.

## Strategy

Use controlled clocks, simulated SNMP responses and deterministic fixtures for measurement logic. Run protocol integration tests against local simulators or isolated test devices. Automated tests must never depend on production ISP equipment or customer data.

## Core acceptance matrix

| Requirement | Example test |
| --- | --- |
| R01–R02 | Poll two OIDs and uptime from a local v1/v2c simulator; verify read-only request and typed response. |
| R03–R04 | From 1000 to 1500 octets over 2 seconds, expect 250 bytes/s or 2000 bits/s. A gauge reading of 42 remains 42. |
| R03 | Counter64 above 2^53: from 9007199254740993 to 9007199254740994 over one second, expect exactly 1 octet/s. |
| R05 | With a maximum credible rate that permits exactly one wrap, Counter32 from 4294967290 to 4 yields 10 octets; with the limit unset or exceeded, mark it invalid and establish a fresh baseline. Verify the credible-rate setting does not cap measurements or alter graph scaling. A falling Counter64, reboot, discontinuity, ambiguous multiple wrap and timeout must not be interpreted as traffic. |
| R04–R05 | After any actual timeout, transport/protocol error, malformed value, reset or ambiguous decrease, verify the next successful reply is an initial baseline and only the subsequent successful reply can yield a rate. Verify a skipped scheduling tick alone does not discard an active slow request or valid baseline. |
| R04–R05 | Verify an increasing device uptime is used only when its TimeTicks delta is converted to milliseconds and agrees with local elapsed time within `max(250 ms, 25%)`. Verify a decreasing uptime is accepted only when the single wrapped duration `((2^32 − previous) + current) × 10 ms` meets that same tolerance; otherwise verify restart/untrustworthy timing and a fresh baseline. With valid counters and missing, malformed or implausibly increasing uptime, verify positive local elapsed time is used only within an uninterrupted session. Verify long measured intervals remain valid. |
| R06–R08 | Verify the `QPainter` graph renderer keeps missing samples visually distinct from valid zero and renders the agreed grid, labels and direction. Verify auto-scale uses only valid 15-minute history, has 10% headroom, rounds to `1`, `2` or `5 × 10ⁿ`, uses a labeled 1-unit scale with no valid nonzero value, and changes only for a new/aged-out maximum. Verify compatible units share a scale and incompatible units use independent color-associated scales without normalization; verify current/average/maximum and conversion follow the agreed definitions. |
| R06–R08 | Verify fixed scale rejects non-positive maxima, shares a maximum for compatible units and uses independent maxima for incompatible units. Verify counter-rate maxima are stored in bytes/s while display can change between bytes/s and bits/s. Verify values above a fixed maximum show overflow without clipping or changing statistics/logged values. |
| R06 | Verify normal direction renders oldest history left and newest sample right; verify reverse direction mirrors both data and time labels. Verify direction changes do not alter sample order, statistics, CSV order or measurement results. |
| R06–R08 | Verify history is bounded to a rolling 15-minute window and that the graph, current, arithmetic average and maximum all use that window. Verify missing, invalid, reset and initial-baseline samples are excluded while valid zero is included. |
| R08 | After a timeout, reset or other non-valid per-series outcome, verify Current is unavailable and displays that state rather than silently retaining the preceding valid value. Verify valid earlier values remain eligible for the windowed average and maximum. |
| R07, R11, R13 | Simulate a slow or silent target; UI remains responsive, each session has no more than one pending request, scheduled ticks during an active request become visible missed samples without queued retries or catch-up, cancellation prevents stale updates, and stopping/closing one window closes only its own request/log while another window continues. |
| R07 | Accept polling intervals of exactly 100 ms and 2,000,000,000 ms; reject 99 ms and 2,000,000,001 ms without starting a session. |
| R07 | Accept request timeouts of exactly 100 ms and 60,000 ms; reject 99 ms and 60,001 ms without starting a session. Verify the default is 3,000 ms and a timeout may exceed the polling interval without creating an overlapping request. |
| R09 | Round-trip UTF-8 `.stge.ini` profile settings; reject malformed values, missing required keys and unsupported versions; show an acknowledged warning and continue after ignoring unknown keys; confirm credentials are not exported. |
| R10 | Verify UTC RFC 3339 timestamps with milliseconds, per-series valid/invalid-state distinction, blank values for non-valid samples, default daily rotation retaining 10 files, selectable hourly/weekly/monthly rotation, accepted retention bounds of 1 and 100, rejected values of 0 and 101, and disk-failure behavior. Search logs and diagnostics for fixture secret values; none should appear. |
| R12 | Build and launch on Windows 10 version 22H2 or later and Windows 11, x86-64, and on Apple Silicon macOS versions fully supported by Homebrew. Record which versions were actually tested, inspect application and dependency architecture and minimum macOS versions, and verify clean-machine launch. |
| R14 | Install the formula from its real checksummed source archive on a clean supported Apple Silicon Homebrew setup; verify dependencies, command-line help, actual GUI launch including the Qt platform plugin, and normal-user operation. Extract and launch the unsigned Windows portable ZIP as a standard user with its Qt and Net-SNMP dependencies present, without a system runtime or service. Verify the archive checksum, applicable dependency notices and source information, and that vendor binaries and their existing signatures are preserved unmodified. Verify a detached signature if one is provided. |
| R15 | On macOS, launch the executable without arguments and with indexed probing; verify each launcher exits promptly while one GUI process stays alive. Verify help and invalid options retain their output and exit status, and that startup arguments reach the GUI child. |

Uptime and counter wrap tests must also exercise discontinuity ambiguity, since a falling counter alone does not prove rollover or reset.

## Regression integrity

For each fixed bug, demonstrate a failing test or other reproducible validation before the fix where practical. A reviewer should identify how a deliberately reintroduced defect would fail that validation. Do not change expected results merely to accommodate incorrect implementation.

Keep synthetic fixtures small, reproducible and free of real credentials. Test sample data and protocol mocks must not include customer identifiers.

## Builds and CI

Use native Apple Silicon macOS and Windows runners after the stack is selected. Add Linux validation when feasible. Include unit, integration and packaging checks. Build hosts may require newer OS versions than supported application targets; validate runtime and dependency compatibility independently. Record versions actually tested rather than assuming coverage.

Until an approved public remote repository exists, run builds and tests locally and record the actual platforms used. Once it exists, standard hosted CI runs native macOS and Windows build/test checks on proposed changes with minimal artifact retention. Clean-machine packaging, native-binary inspection and release validation run only for release candidates; expected cadence is no more than one or two releases each year. Signing keys do not enter ordinary CI.

Actual build and test commands, runner versions and release-signing execution details are pending. Numeric performance budgets are intentionally deferred until the approved feasibility prototype establishes measured macOS and Windows startup, memory and graph-redraw baselines. The supported build baseline is Qt 6.12, CMake 3.25+, Ninja and C++17, using Xcode 16+ with the macOS 15 SDK on macOS and MSVC 2022 on Windows. Never report planned checks as passed.
