# Profile format

Status: approved initial-release format.

Profiles are portable, UTF-8 INI files using the `.stge.ini` extension. They are intentionally concise and human-editable for system administrators. They contain configuration only: no community string, SNMPv3 secret or other credential may be exported.

## Versioning and validation

Every profile requires a `[stg_evolved]` section with `format_version=1`. The loader validates all known values before a session can start.

- Unknown keys produce a modal warning that names the ignored keys. After the user acknowledges it, the profile loads and execution may continue with the known settings.
- Unknown sections are handled as unknown keys within that section and are included in the warning.
- Malformed values, duplicate keys, missing required keys and unsupported format versions are visible load failures. The application must not partially start monitoring with guessed settings.
- Keys include their unit where ambiguity is possible, for example `timeout_ms` and `poll_interval_ms`.

## Initial schema

```ini
[stg_evolved]
format_version=1
target=10.1.1.1
snmp_version=v2c
timeout_ms=3000
poll_interval_ms=1000
graph_scale=auto
graph_direction=normal

[series.green]
oid=1.3.6.1.2.1.31.1.1.1.6.1
mode=counter
display_unit=bytes_per_second
maximum_credible_rate_bytes_per_second=
fixed_maximum_bytes_per_second=

[series.blue]
oid=1.3.6.1.2.1.31.1.1.1.10.1
mode=counter
display_unit=bytes_per_second
maximum_credible_rate_bytes_per_second=
fixed_maximum_bytes_per_second=

[csv]
enabled=false
path=
rotation_period=daily
retention_files=10
```

Profiles may include comments, but comments have no semantic effect. See [CSV logging format](CSV-LOGGING.md) for row and rotation semantics.

When `graph_scale=fixed`, each counter-rate series requires a positive `fixed_maximum_bytes_per_second`. Compatible display units must specify the same maximum because they share one scale. Gauge series use a positive `fixed_maximum` in their native unit instead. These maxima are ignored when `graph_scale=auto`.

`graph_direction` accepts `normal` or `reverse`, defaulting to `normal`. It changes only the graph presentation: normal is oldest-left/newest-right, while reverse mirrors data and time labels.

## Credential policy

Credentials are entered for an active session and are not written to a profile. A later optional operating-system credential-store integration may let a profile reference a non-secret credential identifier; it is outside the initial release scope.
