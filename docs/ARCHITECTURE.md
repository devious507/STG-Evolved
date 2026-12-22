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
- **Polling coordinator:** Session scheduling, timeout handling, request identity, target changes and prevention of stale or overlapping results. It permits one in-flight request per session, has no automatic retries and records a scheduled tick during an active request as a missed-sample event rather than queuing or catching up.
- **Measurement engine:** Pure counter/gauge logic, integer-safe deltas, elapsed time, unit conversions and sample quality. It prefers increasing device `sysUpTime.0` only when its TimeTicks delta converted to milliseconds agrees with monotonic local elapsed time within `max(250 ms, 25% of local elapsed duration)` between valid replies. A decrease is a single 32-bit TimeTicks wrap only when `((2^32 − previous) + current) × 10 ms` agrees under that same tolerance; otherwise it is restart/untrustworthy timing. It falls back to a positive monotonic-local duration within an uninterrupted session when counters are valid but uptime is missing, malformed or has an increasing delta that fails agreement. No separate maximum elapsed duration is imposed. Other timing states produce invalid samples. A per-series optional maximum credible rate in bytes/s, separate from graph scaling, is used only to validate Counter32 rollover plausibility. A falling Counter32 is a single rollover only when elapsed time and that limit make exactly one wrap possible; a falling Counter64 is invalid/reset by default. Any actual failed or untrustworthy response establishes a fresh baseline; the next successful reply is an initial baseline, not a rate. A skipped scheduling tick alone does not invalidate an active slow request or valid prior baseline.
- **Session state/history:** One independent session per monitoring window, with bounded per-session buffers retaining a rolling 15 minutes of timestamped samples and statistics over that same window. Average and maximum use valid samples; Current reflects the latest per-series outcome and is unavailable with its state after a non-valid outcome. A window owns only its own request lifecycle and optional CSV log; creating, stopping or closing it does not affect other windows.
- **Desktop interface:** Configuration and graph presentation. Network work never blocks the UI.
- **Persistence:** Explicitly saved UTF-8 `.stge.ini` profiles and optional logs; isolated credential handling. The profile loader validates the strict documented schema, warns and ignores unknown keys after acknowledgment, and rejects malformed values, missing required keys or unsupported versions. Each session may write its own CSV event log; valid measurements and invalid states remain distinguishable without credentials.

Possible sample states include valid, initial baseline, missing, reset/discontinuity and invalid. A sample cannot become valid solely because a graphing component requires a number.

The live graph is a project-owned Qt Widgets renderer using `QPainter`. It consumes only typed, bounded history and sample-quality state; it does not calculate measurements or replace invalid samples with zero. Auto-scale considers valid samples only, adds 10% headroom and rounds upward to `1`, `2` or `5 × 10ⁿ`, recalculating only for a new maximum or when the former maximum ages out; it uses a labeled 1-unit scale where no valid nonzero value exists. Fixed scale has a positive maximum per applicable scale. Counter-rate maxima are stored in bytes/s and converted only for display; gauge maxima remain in their native unit. Compatible display units share a vertical scale; incompatible units have independent color-associated vertical scales and are never normalized. Values above a fixed maximum have an explicit overflow indicator and retain their true values in statistics and logs. In normal direction, oldest history is left and newest data is right; reverse direction mirrors the data and time labels. Direction is presentation-only and cannot affect sampling, history, statistics, CSV order or measurement. It uses an original, MRTG-inspired aesthetic: a high-contrast grid, clear rate scale, differentiated two-series presentation and compact summary statistics. Do not copy STG or MRTG artwork, screenshots, source or exact UI layout.

## Technology selection

| Candidate | Initial rationale | Questions for evaluation |
| --- | --- | --- |
| Qt 6 / C++ | **Selected.** Mature cross-platform desktop ecosystem | Restrict use to GPL-3.0-or-later-compatible modules; evaluate packaging size, graphing modules and SNMP integration |
| wxWidgets / C++ | Traditional desktop toolkit with native controls | Not selected; graphing strategy, packaging and portability were less direct fits |
| Fyne / Go | Compact codebase and concurrency primitives | Not selected; desktop behavior, render performance and universal macOS packaging need more validation |
| Other toolkits | Consider where they demonstrably meet the requirements | Not selected for the initial implementation |

Use Qt 6 and modern C++ for the desktop application. Keep SNMP transport, polling, measurement, persistence and session logic independent of Qt UI classes where practical, so their behavior remains independently testable.

Complete the selected Net-SNMP feasibility check for v1/v2c, Counter64 correctness, device uptime, cancellation, timeouts, licensing and architecture support. Verify actual supported versions and build workflows against primary documentation before implementation.

## SNMP transport selection

Use Net-SNMP behind a project-owned C++ transport adapter. The adapter must provide typed read-only SNMPv1/v2c results, request identity and safe cancellation/close behavior without exposing Net-SNMP types to polling, measurement or UI layers.

Before implementation, complete a feasibility check demonstrating a single request for both measurement OIDs and `sysUpTime.0`, exact Counter32/Counter64 representation, bounded timeout/retry behavior, safe cancellation, GPL-3.0-or-later compatibility and required notices, and Apple Silicon macOS plus Windows x86-64 packaging.

## Build baseline

Use Qt 6.12, CMake 3.25 or later as the sole supported build system, Ninja as the default local and CI generator, and C++17 as the minimum language standard. Use Xcode 16 or later with the macOS 15 SDK on macOS and MSVC 2022 on Windows, for local builds and CI. macOS targets Apple Silicon (`arm64`) on macOS versions fully supported by Homebrew; a version is deprecated for STG Evolved when it leaves Homebrew's full support. Intel Macs are unsupported. Verify the toolkit, dependencies and actual testing separately for each release. Windows artifacts are x86-64. Use Qt's target-based CMake API and `qt_standard_project_setup()`; do not maintain qmake project files. Upgrade Qt only through an explicit dependency-review change.

Dynamically link Qt and Net-SNMP. On macOS, a source-built Homebrew formula declares and uses Homebrew-managed dependencies. On Windows, bundle the exact runtime libraries privately beside the executable. Ship applicable license notices and corresponding-source information. Verify macOS dependency and plugin compatibility on supported Apple Silicon systems, including launch from the installed formula.

The macOS formula references an immutable source archive and its SHA-256 checksum; a signed and notarized DMG is not required. On Windows, distribute an unsigned project executable in a portable ZIP and publish a SHA-256 checksum of the archive. A detached project signature is optional. Preserve vendor-provided binaries and any existing vendor signatures without modification. Windows may warn about or block an unfamiliar unsigned application depending on security policy.

CI is deferred until an approved public remote repository exists. At that point, use standard hosted CI for native macOS and Windows build/test checks on proposed changes, with minimal artifact retention. Run clean-machine packaging, native-binary inspection and release validation only for release candidates; the expected cadence is no more than one or two releases per year. Do not place signing keys in ordinary CI.

## Design gates

1. Establish the supported platform/build matrix and evaluate the selected Qt 6 modules and Net-SNMP against it.
2. Verify the selected stack is compatible with GPL-3.0-or-later.
3. Review component boundaries, sampling and measurement semantics.
4. Review test and packaging approach (including Apple Silicon macOS dependency compatibility).
5. Produce a small feasibility prototype only after the design gate and maintainer approval.

## Decision log

| Date | Decision | Status |
| --- | --- | --- |
| 2026-12-20 | Detach valid macOS GUI launches from the invoking terminal | Validate arguments first; help and argument errors remain synchronous. Start the GUI in a fresh detached process before Qt GUI initialization and preserve startup options. Other platforms retain their existing launch behavior. |
| 2026-12-18 | Independent implementation inspired by original STG | Agreed |
| 2026-12-18 | Cross-platform desktop application; Windows and universal macOS required, Linux desirable | Superseded for macOS architecture by the Apple Silicon-only decision below |
| 2026-12-18 | Two default series; extensible internal design | Agreed |
| 2026-12-18 | Codex-assisted development with documented review practices | Agreed direction; review details proposed |
| 2026-12-18 | No mandatory infrastructure; real-time diagnostics remain the focus | Agreed direction |
| 2026-12-18 | GPL-3.0-or-later is the intended project license | Maintainer-approved; dependency compatibility review required before adoption or release |
| 2026-12-18 | macOS 14.4+ universal and Windows 10 22H2+/Windows 11 x86-64 are required deployment floors | macOS portion superseded by the Apple Silicon and Homebrew support policy below; Windows target remains |
| 2026-12-18 | macOS supports Apple Silicon only and tracks Homebrew's fully supported macOS versions | Maintainer-approved; versions leaving full support become deprecated, not necessarily nonfunctional. Intel Macs are unsupported; verify actual dependencies and release tests. |
| 2026-12-18 | Initial releases use a signed/notarized macOS DMG and signed portable Windows ZIP | Superseded by the Homebrew formula and unsigned Windows ZIP decisions below |
| 2026-12-18 | Distribute macOS through a source-built Homebrew formula | Maintainer-approved; Homebrew and command-line developer tools are prerequisites. A release archive, checksum, tap and installation testing remain to be completed. |
| 2026-12-18 | Qt 6 and modern C++ are the desktop stack | Maintainer-approved; use only GPL-3.0-or-later-compatible Qt modules and keep core logic independent of Qt UI classes where practical |
| 2026-12-18 | Live graph uses an original, MRTG-inspired aesthetic | Preserve the functional visual language without copying STG or MRTG artwork, screenshots, source or exact UI layout |
| 2026-12-18 | Net-SNMP is the SNMP protocol dependency | Maintainer-approved; isolate it behind a project-owned adapter and complete cancellation, precision, licensing and packaging feasibility checks |
| 2026-12-18 | Live graph uses a project-owned Qt Widgets `QPainter` renderer | Renderer consumes typed bounded history and sample quality only; interactive zoom/pan and image export are deferred |
| 2026-12-18 | Polling interval accepts integers from 100 ms to 2,000,000,000 ms inclusive | Matches STG's supported range; default is 2,000 ms and timeout/overlap policy is separate |
| 2026-12-18 | Polling permits one in-flight request per session, with no automatic retries or catch-up | Default request timeout is 3,000 ms; an active request at a scheduled tick produces a visible missed-sample event |
| 2026-12-18 | Request timeout accepts integers from 100 ms to 60,000 ms inclusive | Default is 3,000 ms; it remains independent of the polling interval |
| 2026-12-18 | Rate elapsed time prefers plausibly increasing device `sysUpTime.0` | Use monotonic local elapsed time only for a positive, plausible duration within an uninterrupted session; malformed/decreasing/implausible timing is invalid |
| 2026-12-18 | Counter decreases use conservative rollover classification | A falling Counter32 needs exactly one credible wrap; falling Counter64 and ambiguous decreases are invalid/reset and establish a fresh baseline |
| 2026-12-18 | Maximum credible rate is an optional per-series bytes/s setting | Unset by default; used only for Counter32 rollover plausibility and kept separate from graph scaling |
| 2026-12-18 | Actual failed or untrustworthy responses reset the measurement baseline | The next successful reply is initial baseline; a skipped scheduling tick alone does not invalidate an active slow request or valid prior baseline |
| 2026-12-18 | Graph history and summary statistics retain a rolling 15 minutes | Current, arithmetic average and maximum refer to that window; invalid states are excluded and valid zero is included |
| 2026-12-18 | Device uptime is usable only when it agrees with local elapsed time | Tolerance is `max(250 ms, 25% of local duration)`; otherwise use positive local elapsed time, with no separate maximum duration |
| 2026-12-18 | Decreasing device uptime is a wrap only when one wrapped duration matches local time | Calculate `(2^32 − previous) + current`; otherwise treat it as restart/untrustworthy timing and reset the baseline |
| 2026-12-18 | Profiles use strict, human-editable UTF-8 `.stge.ini` files | Unknown keys warn then are ignored after acknowledgment; malformed/missing required values and unsupported versions fail visibly; credentials are session-only |
| 2026-12-18 | CSV logging uses explicit state fields and bounded time-based rotation | Default is 10 retained files rotated daily; hourly, weekly and monthly rotation are selectable; timestamps are UTC RFC 3339 with milliseconds |
| 2026-12-18 | Auto-scale uses valid 15-minute history with 10% headroom and 1–2–5 rounding | Compatible units share a scale; incompatible units use independent color-associated scales without normalization |
| 2026-12-18 | Fixed scale uses positive per-scale maxima without clipping | Counter maxima are stored in bytes/s and converted for display; overflow is marked while true values remain in statistics/logs |
| 2026-12-18 | Graph direction defaults to normal with optional reverse presentation | Normal is oldest-left/newest-right; reverse mirrors data and labels without affecting monitoring semantics |
| 2026-12-18 | One independent monitoring session is hosted per window | Users may create more windows in-process or launch more instances; each window owns its request lifecycle and optional log |
| 2026-12-22 | Windows release uses an unsigned portable ZIP with SHA-256 | Maintainer-approved; a detached signature is optional and vendor binaries remain unmodified |
| 2026-12-18 | CMake, Ninja and C++17 are the build baseline | Use Qt's target-based CMake API; pin the minimum CMake version with the selected Qt 6 release line |
| 2026-12-18 | Qt 6.12 and CMake 3.25+ are the supported framework/build-tool line | Verify support for the current Apple Silicon macOS policy and Windows 10/11 x86-64; Qt upgrades require explicit dependency review |
| 2026-12-18 | Xcode 16+ with the macOS 15 SDK and MSVC 2022 are the native compiler toolchains | Verify Apple Silicon macOS and Windows x86-64 artifacts against their current targets |
| 2026-12-18 | Qt and Net-SNMP are dynamically linked and bundled privately | macOS bundling superseded by the Homebrew formula decision; private bundling remains the Windows plan |
| 2026-12-18 | Release artifacts use platform-native code signing plus detached archive verification | Superseded by the Homebrew formula and unsigned Windows ZIP decisions |
| 2026-12-18 | CI is deferred until an approved public remote repository exists | Use standard hosted native build/test checks with minimal artifact retention; reserve packaging validation for one or two annual release candidates |
| 2026-12-18 | Numeric performance budgets are deferred until feasibility measurements exist | Set startup, memory and graph-redraw budgets from measured macOS and Windows prototype baselines |
| 2026-12-18 | TimeTicks comparisons convert to milliseconds; Current is unavailable after an invalid outcome | Missing/malformed uptime may use local fallback with valid counters; rejected uptime decreases reset the baseline |
| 2026-12-18 | Independent design review of the full current design | Approved: no unresolved Critical or Important findings. Cosmetic follow-ups: clarify feasibility wording, consider CSV unit/mode metadata, and preserve placeholder-only example fixtures. |
