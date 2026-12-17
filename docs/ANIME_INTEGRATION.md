# Anime.js integration

- Pinned package: `animejs@3.2.2` (exact version in `web/package.json`).
- License: Anime.js is distributed under the MIT license; retain upstream copyright/license notices when redistributing the package. Verify the license file for the exact pinned package before shipping a bundled distribution.
- Scope: browser/editor runtime only. The native C++17 build does not depend on Node, npm, Anime.js, a CDN or network access.
- Install from the web directory with `npm install`; run `npm run serve` and open the printed local URL. Run browser-contract tests with `npm test`.
- Offline operation: after npm dependencies have been installed and cached, the editor can be served locally without a CDN. A clean machine still needs the package archive or an approved offline npm cache; vendor the exact package and its license for fully self-contained distribution.
- API boundary: all incoming clip data must pass `validateClip` before runtime creation. Resolve target ids through the editor's controlled resolver; never evaluate arbitrary expressions or generated JavaScript from animation data.
