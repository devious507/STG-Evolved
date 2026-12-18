# STG Evolved — Codex project context

## Purpose and status

This project is an independent, lightweight, cross-platform SNMP diagnostic utility. It is not a source port of the original closed-source STG executable. Preserve the original's useful behavior and simplicity while designing the interface independently.

The planning documents are the starting baseline. The maintainer is responsible for approving the scope, stack, license and release policy. Proposed decisions are not authorization to implement.

## Engineering workflow

1. Inspect the relevant project documents, existing code, tests and Git state.
2. State the requested outcome, constraints, non-goals and measurable acceptance criteria. Distinguish requirements from implementation approaches.
3. Propose a design, including alternatives, failure modes, platform effects and the testing approach.
4. Obtain an independent design review before implementation.
5. Implement only the approved scope, with tests and documentation.
6. Run appropriate validation and report exact results, including unavailable platforms or skipped checks.
7. Obtain independent implementation review of the full branch diff.
8. Address findings and repeat the required reviews. Commit or push only following approval of the current branch state and explicit authorization.

## Rule of Two

No implementation change is to be committed or pushed until a separate reviewer who did not produce the change approves the current full branch diff against the intended base. Independent design and implementation reviews are separate gates.

Use a separate review agent when supported by the environment. Give reviewers sufficient context, the requirements, acceptance criteria, and the relevant design or complete diff. If independent agent review is unavailable, seek an independent human review from the maintainer. Do not substitute self-review, invent approvals, or waive a gate for a supposedly trivial change.

Include these severity definitions in each review brief:

- **Critical:** The change is broken in a concrete scenario.
- **Important:** The change fails a requirement, masks a defect by weakening tests, or leaves tests unable to detect a material regression.
- **Cosmetic:** Other observations, such as nonessential style preferences; these do not block approval.

Critical or important findings must describe the actual inputs or state and the resulting incorrect behavior. For inadequate tests, name a specific regression the test should detect but would not. Speculation without a concrete scenario does not block the gate.

Both gates require no unresolved critical or important findings. Any branch change invalidates implementation approval; review the entire branch again, not merely the latest edits. A changed design also requires a fresh design review before proceeding. Record review outcomes and outstanding cosmetic suggestions accurately. Never suppress errors or alter expectations simply to make tests pass.

## Project-specific guardrails

- Default to two series; keep the internal representation extensible.
- Use read-only SNMP operations. Do not introduce SET operations.
- Keep all network I/O and potentially slow processing off the UI thread.
- A timeout, error, counter reset or untrustworthy sample is not zero traffic.
- Preserve 64-bit integer counter precision through delta computation. Treat rollover, restart and discontinuity distinctly.
- Prefer device-side elapsed time when valid; do not silently calculate rates from an assumed fixed interval.
- Do not log community strings, SNMPv3 secrets or other credentials. Exported profiles must not contain secrets by default.
- Ensure polling can be stopped safely and that slow or unreachable targets do not produce unbounded outstanding requests.
- Keep platform-specific integration isolated.
- Avoid mandatory persistent services, external infrastructure and telemetry.
- Avoid dependencies that undermine portability, size, startup or the intended open-source license.
- Use original UI design and assets; do not copy the legacy application's artwork or exact interface.
- Do not expand the approved scope without consulting the maintainer.

## Architecture and documentation

Maintain the architecture overview and dated decision log. Record the reasoning, alternatives and consequences of meaningful technical decisions. Record intentional departures from legacy behavior in STG-COMPATIBILITY.md.

Separate SNMP transport, polling coordination, measurement calculation, history/session state, graph presentation and file persistence. Keep core logic independently testable without a GUI or real network.

Document reproducible build, packaging and test commands once the stack is chosen. State which platforms have actually been built or tested rather than assuming portability.

## Testing

Use deterministic simulated SNMP responses, controlled clocks and counter fixtures. Validate numeric boundary cases, errors, cancellation, configuration round trips and graph semantics. Do not depend on live production equipment in automated tests.

Add regression tests for confirmed defects. A test must fail under the defect it claims to catch. Preserve test failures and diagnostics; report skipped, unavailable or failed tests honestly. See docs/TESTING.md.

When user-visible behavior changes, update the corresponding documentation and test expectations together.

## Git and contribution conventions

- Inspect the working tree before making changes; preserve unrelated maintainer work.
- Use focused branches and descriptive commit messages; avoid unrelated refactors and dependency upgrades.
- Never rewrite shared history or change remote configuration without authorization.
- Do not commit generated artifacts, secrets, real network captures, customer identifiers or local settings.
- Do not add AI co-author trailers automatically.
- Describe what changed, why it is necessary and how it was validated; do not narrate the development process.
- Do not automatically close issues unless the maintainer requests it.
- Never commit, push, tag or publish a release without the required approvals.

## Before the first implementation

Complete and review the stack comparison, protocol/library evaluation, packaging strategy and initial architecture. Obtain the maintainer's technology and licensing decisions. Do not fabricate build commands or test results before the implementation exists.
