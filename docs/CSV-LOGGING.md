# CSV logging format

Status: approved initial-release format.

CSV logging is optional, disabled by default and configured per monitoring session. It records measurement outcomes without credentials. Logging failure is visible to the user and must not freeze the UI or monitoring session.

## Row schema

The active log begins with this header:

```text
timestamp_utc,elapsed_ms,green_state,green_value,blue_state,blue_value,event
```

- `timestamp_utc` is the UTC outcome timestamp in RFC 3339 format with milliseconds.
- `elapsed_ms` is the measured elapsed duration when available; otherwise it is blank.
- `green_state` and `blue_state` independently identify `valid`, `initial_baseline`, `missing`, `timeout`, `error`, `reset`, or `invalid`.
- `green_value` and `blue_value` contain the displayed measurement only when that series is `valid`; otherwise they are blank. A zero is written only for a valid zero measurement.
- `event` is a sanitized event category. It may identify a skipped scheduled tick, timeout, transport/protocol error, reset or other measurement condition, but never includes a community string, SNMPv3 secret or other credential.

## Rotation

The active filename is the configured `path`. Rotation is time-based, with `rotation_period` set to `hourly`, `daily`, `weekly` or `monthly`.

The default is `daily` and `retention_files=10`. `retention_files` accepts integers from 1 through 100 inclusive. On rotation, the completed log receives a UTC timestamp suffix and the configured path becomes a new active file. Retention is bounded by deleting the oldest completed rotated files for that session after successful rotation.
