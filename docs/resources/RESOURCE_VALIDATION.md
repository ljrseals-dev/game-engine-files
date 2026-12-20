# Resource Validation

## Local command

```bash
python3 tools/validate_resources.py
```

The validator uses only the Python standard library. It checks JSON parsing, catalog version, non-empty resource list, required fields, unique identifiers, HTTPS URL shape, adoption status, integration complexity and supported-language arrays.

## What it does not prove

- That an upstream URL is reachable.
- That a repository or documentation page is authoritative or current.
- That a license is cleared for redistribution.
- That an upstream project supports the engine's exact compiler/toolchain.
- That a feature has been integrated or benchmarked.
- That a desktop feature works in a browser or on Dreamcast SH-4.

## Evidence vocabulary

- `PASS`: the stated command actually ran and passed.
- `NOT RUN`: the check was not executed.
- `INSUFFICIENT_EVIDENCE`: evidence does not support the claim.
- `UNVERIFIED`: source exists or a claim is documented, but required execution/target evidence is absent.

Catalog validator output is structural validation only.
