# Compatibility with original STG

Reference: Leonid Mikhailov's STG 1.4.5 README (2001 distribution). It describes freeware usage and redistribution and states that source code is unavailable. STG Evolved is an independent project. No original executable, code, artwork or interface design is included.

The goal is comparable diagnostic capability rather than exact visual or binary compatibility.

| Original documented behavior | STG Evolved intention |
| --- | --- |
| Two configurable SNMP variables | Two default series; extensible representation |
| SNMPv1 and v2c | Retain; evaluate SNMPv3 separately |
| Counters or gauges | Retain with explicit modes and modern 64-bit support |
| Multiple OIDs in one request and target sysUpTime timing | Retain where supported; specify safe fallback and discontinuity handling |
| Current, average and maximum | Retain with explicit statistics and missing-data semantics |
| Adjustable interval and timeout | Retain; resolve minimum interval during design |
| Bits/bytes, max-rate reference, fixed or auto scaling, reverse direction | Retain equivalent functional controls; design original UI |
| Timeout indicator | Retain meaning; use distinct gaps/error markers, never artificial zeros |
| CSV logging and time-based rotation | Retain equivalent capability; new schema without community strings |
| Saved .stg settings | New portable profile format; legacy import optional after format/credential review |
| Multiple instances | Independent sessions, windows or processes |
| Standalone Windows utility | Portable desktop application for Windows and Apple Silicon macOS; Linux desired |

## Intentional departures

- The new UI is independently designed and need not match the original layout.
- The live graph uses an original MRTG-inspired visual language (high-contrast grid, clear rate scale and differentiated series) without copying STG or MRTG artwork, screenshots, source or exact UI layout.
- Do not reproduce the original log header's plaintext community string.
- Preserve Counter64 precision and handle ambiguous counter wraps or reset events explicitly.
- Do not depend on Windows-only SNMP runtime libraries.
- Do not promise exact legacy file compatibility without inspecting permissible sample files and validating a safe importer.

Record new departures in this file with their rationale and test coverage.
