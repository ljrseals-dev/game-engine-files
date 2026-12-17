# Animation validation record

## Scope added by GAME-ENGINE-FILES-ANIME-01
The bridge schema, browser validator/sampler, Anime.js adapter, browser workbench and focused tests are introduced in this milestone.

## Commands to run
```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cd web
npm install
npm test
npm run serve
```

## Evidence status
The repository connector can write and inspect GitHub files but does not provide a local compiler/browser execution environment in this workflow. Therefore all commands above are **NOT RUN** here. Do not treat the test sources as passing evidence. CI must run the native and web tests before this pull request is eligible for merge.

## Known limitations
- C++ bridge provides typed validation and sampling, not JSON parsing or direct binding into `AnimationPlayer`; an explicit importer/exporter is a follow-up.
- Timeline currently supports clip validation, track selection, keyframe seeking, zoom, playback and JSON export. Full drag/drop keyframe editing, graph-curve handles, layered compositing and native scene preview are not yet implemented.
- AI natural-language generation is not implemented. Generated definitions must be treated as untrusted and pass schema validation plus target/property allowlists before execution.
- GIF/frame-sequence export and native engine deterministic export are not wired to the editor yet.
- Browser runtime is preview-only; Anime.js timing is not a deterministic physics clock.
