# Interface discovery

The maintainer approved a background read-only interface probe. It lists interfaces whose administrative and operational states are both up, with name, description and index. Selecting one fills the two counter OIDs and both maximum credible rates. Fields remain editable. Discovery failure does not replace the existing settings; diagnostics must not contain credentials.

Use bounded, cancellable GETNEXT walks for interface columns, indexed joins, strictly increasing OIDs, no retries, and one in-flight request. Optional columns may be unavailable, including on SNMPv1. Confirm both high-capacity counter OIDs for each SNMPv2c interface before selecting them; otherwise select legacy Counter32 OIDs. SNMPv1 uses Counter32. Reject incomplete required status data rather than guessing whether an interface is up.

Prefer a positive `ifHighSpeed` value, converted from megabits/s to bytes/s. This value is an approximation because the device reports whole megabits per second. Otherwise use a positive `ifSpeed` below its saturated maximum, converted from bits/s to bytes/s. If neither value is trustworthy, clear both limits and show a warning. Validate walk bounds, request timeouts, cancellation, inaccessible columns, non-increasing OIDs, unsupported Counter64, speed fallback and saturation, stale results and partial failures using controlled responses.

Independent design review approved with no unresolved Critical or Important findings. Implementation and implementation review remain outstanding.
