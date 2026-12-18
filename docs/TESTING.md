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
| R05 | Counter32 from 4294967290 to 4 yields 10 octets only when a single wrap is justified; otherwise mark invalid. Reboot, discontinuity, ambiguous multiple wrap and timeout must not be interpreted as traffic. |
| R04–R05 | Vary actual sample time and introduce jitter, invalid uptime, uptime wrap, reset and missing responses. Verify documented elapsed-time and quality policies. |
| R06–R08 | Verify missing samples are visually distinct from valid zero; scale, labels, direction, current/average/maximum and conversion follow the agreed definitions. |
| R07, R11, R13 | Simulate a slow or silent target; UI remains responsive, pending requests are bounded, cancellation prevents stale updates and another session continues. |
| R09 | Round-trip profile settings; reject malformed profiles, handle version changes and confirm secrets are not exported by default. |
| R10 | Verify CSV timestamps, valid/missing distinction, bounded rotation and disk-failure behavior. Search logs and diagnostics for fixture secret values; none should appear. |
| R12 | Build and launch on Windows x86-64 and on Apple Silicon and Intel macOS. Inspect universal binary and bundled native dependency architectures; verify clean-machine launch. |

Uptime and counter wrap tests must also exercise discontinuity ambiguity, since a falling counter alone does not prove rollover or reset.

## Regression integrity

For each fixed bug, demonstrate a failing test or other reproducible validation before the fix where practical. A reviewer should identify how a deliberately reintroduced defect would fail that validation. Do not change expected results merely to accommodate incorrect implementation.

Keep synthetic fixtures small, reproducible and free of real credentials. Test sample data and protocol mocks must not include customer identifiers.

## Builds and CI

Use native macOS and Windows runners after the stack is selected. Add Linux validation when feasible. Include unit, integration and packaging checks. Universal macOS packaging needs more than a successful arm64 build; verify both architectures and runtime compatibility.

Actual build and test commands, runner versions, release signing expectations and performance budgets are pending the technology decision. Never report planned checks as passed.
