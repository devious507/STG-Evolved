# Roadmap

These are proposed milestones, not release dates.

## 0 — Planning and design review

- Review this project scope and agent workflow with the maintainer.
- Complete the Net-SNMP feasibility check for Qt 6/C++, GPL-3.0-or-later and the required platforms.
- Verify Qt 6.12, CMake 3.25+ and Net-SNMP packaging on the required platforms and architectures.
- Complete the remaining design, packaging, test-strategy and measurement-semantics details.
- After an approved public remote repository exists, add cost-conscious CI for native build/test checks; run packaging and clean-machine validation only for release candidates.
- Review requirements and approved design before writing application code.

## 1 — Measurement feasibility

- Demonstrate read-only local simulator polling.
- Implement and test counter/gauge measurement, timing, errors and cancellation.
- Verify the chosen libraries build for the required platforms and architectures.
- Measure startup, memory and graph redraw behavior on the required platforms, then set numeric performance budgets.

## 2 — Usable diagnostic application

- Connect monitoring sessions to the project-owned Qt Widgets `QPainter` two-series graph renderer.
- Add configuration, units, statistics, scale and error presentation.
- Implement portable profiles, optional logging and concurrent sessions.

## 3 — Initial release readiness

- Validate feature acceptance and clean-machine packaging on required targets.
- Verify Apple Silicon macOS output on Homebrew-fully-supported macOS versions and native Windows x86-64 operation.
- Finish user documentation, GPL-3.0-or-later notices, dependency attributions and distribution policy.
- Conduct independent review and obtain maintainer release approval.

## Later candidates

Evaluate Linux packaging, Windows ARM64, SNMPv3, IPv6, interface discovery, dark mode, extra series, configurable graph timeframes and legacy profile import. Promote candidates only after review and approval.
