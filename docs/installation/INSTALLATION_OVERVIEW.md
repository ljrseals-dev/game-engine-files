# Unrealistic Engine CMake development package

**Repository:** `ljrseals-dev/game-engine-files`  
**Integrated baseline:** `6044e125cf56c629a51872d6cc167a03a562f8e1`  
**Engine version:** `0.4.0`

## Package contract

The native engine is a C++17 header-only INTERFACE library. The installation increment exports it as `UnrealisticEngine::ue`, installs the public headers and license/documentation, and generates relocatable CMake package and same-major version configuration files.

CPack defaults to a TGZ development archive. DEB/RPM generators are opt-in with `UE_ENABLE_SYSTEM_PACKAGES=ON`; configuring those generators does not itself establish that packages were produced or validated.

## Build and install

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure -R install_package_consumer
cmake --install build --prefix ./dist/install
cpack --config build/CPackConfig.cmake -G TGZ
```

Consumer projects use:

```cmake
find_package(UnrealisticEngine 0.4 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE UnrealisticEngine::ue)
```

The CTest integration stages an install into the build tree, configures a separate consumer project with that prefix, and builds it. It does not overwrite a user's system installation.

## Scope limits

This is a CMake development package, not a complete end-user desktop installer. Windows NSIS/WiX, macOS app/DMG, system package signing, offline installers, upgrade/uninstall data preservation, and platform-specific application bundles remain unimplemented or unverified. No platform support is claimed from package generation alone.
