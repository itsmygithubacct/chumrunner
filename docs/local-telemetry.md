# Local Telemetry Export

Chumrunner can write a deterministic aggregate report for balance and release
review:

```sh
./chumrunner --telemetry-report build/local-telemetry.json
```

The command runs the same fixed simulation profile used by the release gate
and writes canonical JSON. It does not inspect a save, an interactive session,
the environment, a user account, a device, or a network interface. It does not
open a network connection or upload the report. The caller chooses the local
output file.

The report has six statistical sections:

- `run_generation`: generated offers, covered families, lifecycle transitions,
  reward range, and the deterministic generator fingerprint.
- `economy`: campaign soak counts, credit bounds, income and expense coverage,
  payroll outcomes, upgrade sinks, anti-profit cycles, recoveries, and the
  deterministic economy fingerprint.
- `combat`: scenario, comparison, positioning, resource, collateral, capture,
  and ordinary-armor checks.
- `matrix`: deck, program, role, ICE, objective, authored-system, and generated
  system counts.
- `build`: content-scale counts, save format, campaign soak length, and the
  deterministic campaign fingerprint.
- `failure`: covered cases, combat and run losses, travel exhaustion,
  zero-credit continuation routes, and save round trips.

`seed_profile` records every fixed seed range used by those simulations.
`privacy` records the enforced collection boundary. There are no timestamps,
session identifiers, free-form player values, personal fields, environment
fields, or network fields.

The schema is `packaging/local-telemetry-schema.json`; it rejects unknown
fields in every object. `packaging/local-telemetry-policy.json` locks the seed
profile, section fields, privacy rules, canonical report checksum, and release
inventory. The export is written to a `.tmp` sibling and renamed only after a
complete write, so an interrupted command cannot publish a partial report.

Run `make test-local-telemetry` to generate a report, validate it against the
schema, scan it for prohibited value shapes, and compare two fresh exports
byte for byte. `make local-telemetry-policy` performs the static policy and
packaging audit without running the game.
