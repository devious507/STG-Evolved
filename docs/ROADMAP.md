# Roadmap

These are proposed milestones, not release dates.

## 0 — Planning and design review

- Review this project scope and agent workflow with the maintainer.
- Compare toolkit, programming language, SNMP library and licensing alternatives.
- Choose stack, supported OS versions, packaging, test strategy and measurement semantics.
- Review requirements and approved design before writing application code.

## 1 — Measurement feasibility

- Demonstrate read-only local simulator polling.
- Implement and test counter/gauge measurement, timing, errors and cancellation.
- Verify the chosen libraries build for the required platforms and architectures.

## 2 — Usable diagnostic application

- Connect monitoring sessions to an original two-series graph interface.
- Add configuration, units, statistics, scale and error presentation.
- Implement portable profiles, optional logging and concurrent sessions.

## 3 — Initial release readiness

- Validate feature acceptance and clean-machine packaging on required targets.
- Verify universal macOS output and native Windows x86-64 operation.
- Finish user documentation, license and distribution policy.
- Conduct independent review and obtain maintainer release approval.

## Later candidates

Evaluate Linux packaging, Windows ARM64, SNMPv3, IPv6, interface discovery, dark mode, extra series and legacy profile import. Promote candidates only after review and approval.
