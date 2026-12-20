# Unrealistic Engine — UE-01 to UE-10 Build Roadmap

This roadmap is an execution ledger. Existing features must be verified and extended rather than recreated.

| Milestone | Scope | Baseline state | Required acceptance |
|---|---|---|---|
| UE-01 | Repository audit | Audit artifacts added in this branch | CI validates branch; source/PR boundaries recorded |
| UE-02 | Core runtime | Substantial implementation exists | Lifecycle, actor/component, hierarchy and fixed-step tests |
| UE-03 | Rendering | Software renderer and HDR pipeline exist | Native tests, deterministic image checks, benchmark evidence |
| UE-04 | Physics | 2D translation-only physics exists | Collision/solver regression; limitations explicit |
| UE-05 | Animation | Keyframe, state machine, skeletal/IK foundations exist | Runtime and blend/retarget tests; reconcile PR #9/#10 selectively |
| UE-06 | Browser editor | Workbench and Anime.js 3.2.2 exist | Browser contract, production build, UI interaction/E2E coverage |
| UE-07 | Asset pipeline | Resource manager and scene serialization exist | glTF scope, malformed fixtures, import/export round trips |
| UE-08 | Engineering quality | CMake/CTest/CI/tools exist | Reproducible CI, sanitizers, dependency/license inventory |
| UE-09 | Dreamcast | No proven SH-4 target | Actual KallistiOS toolchain compile/link/emulator evidence |
| UE-10 | Integration | Partial prototype | End-to-end demonstration and evidence-backed release decision |

## Execution rules

- Use one branch per coherent milestone or integration increment.
- Never overwrite user changes or force-push.
- Keep existing open PRs independent until their diffs and ancestry are reviewed.
- Do not merge automatically.
- A test is PASS only when its command ran successfully on the exact commit being evaluated.
- A feature is not complete because a header, interface, demo or document exists.
- Use `NOT_RUN` for commands not executed and `INSUFFICIENT_EVIDENCE` when required evidence is missing.
- Desktop validation and Dreamcast validation are separate gates.

## Next implementation priorities after UE-01

1. Run native and browser CI on this branch.
2. Reconcile ANIME-10/11 draft work with main without importing failing or unverified changes.
3. Add native/browser animation schema round-trip fixtures.
4. Add a documented, testable glTF 2.0 subset plan before implementation.
5. Add a separate SH-4 toolchain discovery/compile workflow only when a supported KallistiOS environment is available.
6. Revisit package/install work in PR #7 after its divergence and test omissions are resolved.
