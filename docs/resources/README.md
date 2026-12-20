# Unrealistic Engine Resource Library

This directory records external engineering references and their evidence-based relationship to the existing Unrealistic Engine.

## Ground rules

- Native runtime remains C++17, header-only where already established, and CPU/software-rendered.
- Browser editor dependencies remain isolated from native C++.
- References are not instructions to replace the engine.
- No dependency is approved merely because it appears in this catalog.
- License and target compatibility are evaluated at a pinned upstream revision before code is copied or linked.
- A resource marked `INTEGRATED` describes only the scope stated in its record.

## Files

- [RESOURCE_CATALOG.md](RESOURCE_CATALOG.md) — human-readable index.
- [RESOURCE_COMPATIBILITY.md](RESOURCE_COMPATIBILITY.md) — desktop/browser/SH-4/host-tool matrix.
- [RESOURCE_LICENSES.md](RESOURCE_LICENSES.md) — license evidence and unresolved reviews.
- [RESOURCE_IMPLEMENTATION_MAP.md](RESOURCE_IMPLEMENTATION_MAP.md) — references mapped to engine subsystems.
- [RESOURCE_VALIDATION.md](RESOURCE_VALIDATION.md) — catalog validator and evidence policy.
- [resources.json](resources.json) — machine-readable source of truth.

Validate locally:

```bash
python3 tools/validate_resources.py
```

Catalog validity is not upstream URL reachability, license clearance, feature integration, or target compatibility.
