# Unrealistic Engine installation — implementation status

## Current verified repository baseline

- Repository: `ljrseals-dev/game-engine-files`
- Baseline branch: `main`
- Baseline commit: `38be78444a8ae5e838c7abbe13e930cdd9c92cac`
- Engine version declared by CMake: `0.4.0`
- Native library target: `ue` (header-only C++17 INTERFACE target)
- Optional native audio target: `ue_audio` (built only with `UE_AUDIO=ON`)
- Existing native executables are tests, demos, and diagnostic tools; repository inspection did not identify a consumer desktop application executable.
- The browser package currently declares `test` and `serve` scripts; it does not yet declare a production build script. Anime.js is pinned to 3.2.2 and Vite to 6.0.7.

## Implemented in GAME-ENGINE-INSTALL-01

The first implementation increment adds a relocatable CMake development package:

- Installs the public `include/` tree.
- Exports the header-only target as `UnrealisticEngine::ue`.
- Generates a package config and same-major-compatible version config.
- Installs the project license and README as package documentation.
- Adds a CPack TGZ development-package generator; DEB/RPM generators are opt-in with `UE_ENABLE_SYSTEM_PACKAGES=ON`.
- Adds an external CMake consumer smoke-test source and driver.

## Not yet implemented or verified

This is not a complete desktop installer or application release. Windows NSIS/WiX, Linux system package validation, macOS app/DMG packaging, browser production deployment, offline bundle installer, dependency diagnostics, lifecycle manager, upgrade/uninstall preservation tests, signing, and notarization remain outstanding.

No platform is declared supported by this document. A package generator being configured is not evidence that a package was built or installed successfully.

## Developer commands

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build --prefix ./dist/install
```

The exported package can be consumed with:

```cmake
find_package(UnrealisticEngine 0.4 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE UnrealisticEngine::ue)
```

Run the consumer smoke test through CTest after configuring and building with tests enabled. The installation test uses a temporary directory under the build tree.
