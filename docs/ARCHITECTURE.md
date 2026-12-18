# Architecture

Status: conceptual design only. Implementation details require design review.

## Logical components

```mermaid
flowchart LR
    UI[Desktop interface] --> S[Monitoring session]
    S --> P[Polling coordinator]
    P --> T[SNMP transport]
    T <--> D[Network device]
    P --> M[Measurement engine]
    M --> H[Bounded sample history]
    H --> UI
    M --> L[Optional CSV logger]
    UI <--> C[Profile storage]
```

- **SNMP transport:** Protocol and address handling, typed results, request errors and cancellation.
- **Polling coordinator:** Session scheduling, timeout handling, request identity, target changes and prevention of stale or overlapping results.
- **Measurement engine:** Pure counter/gauge logic, integer-safe deltas, elapsed time, unit conversions and sample quality.
- **Session state/history:** Independent sessions, bounded series buffers and statistics.
- **Desktop interface:** Configuration and graph presentation. Network work never blocks the UI.
- **Persistence:** Explicitly saved portable profiles and optional logs; isolated credential handling.

Possible sample states include valid, initial baseline, missing, reset/discontinuity and invalid. A sample cannot become valid solely because a graphing component requires a number.

## Technology evaluation (not selected)

| Candidate | Initial rationale | Questions for evaluation |
| --- | --- | --- |
| Qt 6 / C++ | Mature cross-platform desktop ecosystem | Licensing, packaging size, graphing modules, SNMP integration |
| wxWidgets / C++ | Traditional desktop toolkit with native controls | Graphing strategy, licensing, packaging and portability |
| Fyne / Go | Compact codebase and concurrency primitives | Desktop behavior, render performance, native universal packaging |
| Other toolkits | Consider where they demonstrably meet the requirements | Portability, lifecycle, testability, runtime footprint |

Evaluate SNMP libraries independently for v1/v2c, Counter64 correctness, device uptime, v3 extensibility, IPv6, cancellation, timeouts, licensing and architecture support. Verify actual supported versions and build workflows against primary documentation before choosing.

## Design gates

1. Establish supported platform/build matrix and compare toolkits and SNMP libraries.
2. Choose a stack and compatible open-source licensing approach with maintainer approval.
3. Review component boundaries, sampling and measurement semantics.
4. Review test and packaging approach (including universal macOS dependency slices).
5. Produce a small feasibility prototype only after the design gate and maintainer approval.

## Decision log

| Date | Decision | Status |
| --- | --- | --- |
| 2026-12-18 | Independent implementation inspired by original STG | Agreed |
| 2026-12-18 | Cross-platform desktop application; Windows and universal macOS required, Linux desirable | Agreed |
| 2026-12-18 | Two default series; extensible internal design | Agreed |
| 2026-12-18 | Codex-assisted development with documented review practices | Agreed direction; review details proposed |
| 2026-12-18 | No mandatory infrastructure; real-time diagnostics remain the focus | Agreed direction |
| Pending | Language, toolkit, protocol library, license, graph implementation and distribution | Open |
