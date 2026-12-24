cmake_minimum_required(VERSION 3.14)
project(UnrealisticEngine VERSION 0.4.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(ue INTERFACE)
add_library(UnrealisticEngine::ue ALIAS ue)
set_target_properties(ue PROPERTIES EXPORT_NAME ue)
target_include_directories(ue INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(ue INTERFACE cxx_std_17)


# ---- relocatable C++ development package
set(UE_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/UnrealisticEngine"
    CACHE STRING "Install directory for UnrealisticEngine CMake package files")
install(TARGETS ue EXPORT UnrealisticEngineTargets
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  COMPONENT Development
)
install(EXPORT UnrealisticEngineTargets
  FILE UnrealisticEngineTargets.cmake
  NAMESPACE UnrealisticEngine::
  DESTINATION ${UE_INSTALL_CMAKEDIR}
  COMPONENT Development
)
configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/UnrealisticEngineConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/UnrealisticEngineConfig.cmake"
  INSTALL_DESTINATION ${UE_INSTALL_CMAKEDIR}
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/UnrealisticEngineConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)
install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/UnrealisticEngineConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/UnrealisticEngineConfigVersion.cmake"
  DESTINATION ${UE_INSTALL_CMAKEDIR}
  COMPONENT Development
)
install(FILES LICENSE README.md
  DESTINATION ${CMAKE_INSTALL_DOCDIR}
  COMPONENT Documentation
)

option(UE_ENABLE_SYSTEM_PACKAGES "Enable CPack DEB/RPM package generators" OFF)
set(CPACK_PACKAGE_NAME "unrealistic-engine")
set(CPACK_PACKAGE_VENDOR "LEWIS Seals Publishing L3C")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Unrealistic Engine C++17 development package")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "Project maintainers")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/ljrseals-dev/game-engine-files")
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
set(CPACK_COMPONENTS_ALL Development Documentation)
set(CPACK_GENERATOR "TGZ")
if(UE_ENABLE_SYSTEM_PACKAGES AND UNIX AND NOT APPLE)
  list(APPEND CPACK_GENERATOR DEB RPM)
  set(CPACK_DEBIAN_PACKAGE_MAINTAINER "LEWIS Seals Publishing L3C")
  set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
  set(CPACK_RPM_PACKAGE_LICENSE "MIT")
  set(CPACK_RPM_PACKAGE_GROUP "Development/Tools")
endif()
include(CPack)

option(UE_BUILD_TESTS "Build tests, demos and tools" ON)
option(UE_AUDIO "Build the optional MIDI/SoundFont audio module" OFF)
option(UE_WERROR "Treat warnings as errors" OFF)

option(UE_ENABLE_SH4_BACKEND "Enable optional SH-4 math backend" OFF)
set(UE_SH4ZAM_SOURCE_DIR "" CACHE PATH "Path to the pinned SH4ZAM source checkout (no automatic download)")
option(UE_SH4_ALLOW_APPROXIMATE_MATH "Allow SH4ZAM FSRRA-based approximate normalization/interpolation" OFF)

if(UE_ENABLE_SH4_BACKEND)
  if(NOT UE_SH4ZAM_SOURCE_DIR OR NOT EXISTS "${UE_SH4ZAM_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "UE_ENABLE_SH4_BACKEND=ON requires UE_SH4ZAM_SOURCE_DIR to point at SH4ZAM revision d4b531899a69e0c43ff42e242d4dcd5735c795b8. No dependency is downloaded automatically.")
  endif()
  find_package(Git QUIET)
  if(NOT GIT_FOUND)
    message(FATAL_ERROR "Git is required to verify the pinned SH4ZAM source revision.")
  endif()
  execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${UE_SH4ZAM_SOURCE_DIR}" rev-parse HEAD
                  OUTPUT_VARIABLE UE_SH4ZAM_ACTUAL_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE
                  RESULT_VARIABLE UE_SH4ZAM_GIT_RESULT)
  if(NOT UE_SH4ZAM_GIT_RESULT EQUAL 0 OR NOT UE_SH4ZAM_ACTUAL_REVISION STREQUAL "d4b531899a69e0c43ff42e242d4dcd5735c795b8")
    message(FATAL_ERROR "SH4ZAM checkout must be pinned at d4b531899a69e0c43ff42e242d4dcd5735c795b8.")
  endif()
  add_subdirectory("${UE_SH4ZAM_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/sh4zam" EXCLUDE_FROM_ALL)
  if(NOT TARGET sh4zam)
    message(FATAL_ERROR "The supplied SH4ZAM checkout did not define the expected 'sh4zam' target.")
  endif()

  add_library(ue_sh4_math_backend STATIC src/platform/dreamcast/sh4/sh4_math_backend.cpp)
  target_include_directories(ue_sh4_math_backend PUBLIC include)
  target_compile_features(ue_sh4_math_backend PUBLIC cxx_std_17)
  set_target_properties(ue_sh4_math_backend PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
  target_link_libraries(ue_sh4_math_backend PUBLIC ue PRIVATE sh4zam)
  if(UE_SH4_ALLOW_APPROXIMATE_MATH)
    target_compile_definitions(ue_sh4_math_backend PRIVATE UE_SH4_ALLOW_APPROXIMATE_MATH=1)
  endif()

  if(UE_BUILD_TESTS)
    add_executable(ue_sh4_math_compat tests/platform/dreamcast/sh4/sh4_math_compat_tests.cpp)
    target_compile_features(ue_sh4_math_compat PRIVATE cxx_std_17)
    set_target_properties(ue_sh4_math_compat PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(ue_sh4_math_compat PRIVATE sh4zam)
    add_test(NAME ue_sh4_math_compat COMMAND ue_sh4_math_compat)

    add_executable(ue_sh4_math_parity tests/platform/dreamcast/sh4/sh4_math_parity_tests.cpp)
    target_compile_features(ue_sh4_math_parity PRIVATE cxx_std_17)
    set_target_properties(ue_sh4_math_parity PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_link_libraries(ue_sh4_math_parity PRIVATE ue_sh4_math_backend)
    add_test(NAME ue_sh4_math_parity COMMAND ue_sh4_math_parity "${CMAKE_BINARY_DIR}/sh4_math_results.json")
  endif()
endif()
set(UE_SANITIZE "" CACHE STRING "Sanitizers, e.g. address,undefined or thread (GCC/Clang only)")

function(ue_target_flags target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- $<$<BOOL:${UE_WERROR}>:/WX>)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra $<$<BOOL:${UE_WERROR}>:-Werror>)
    if(UE_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=${UE_SANITIZE} -fno-omit-frame-pointer -g)
      target_link_options(${target} PRIVATE -fsanitize=${UE_SANITIZE})
    endif()
  endif()
  target_link_libraries(${target} PRIVATE ue)
  target_compile_definitions(${target} PRIVATE UE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

if(UE_BUILD_TESTS)
  enable_testing()
  set(UE_OUT "${CMAKE_BINARY_DIR}/outputs")
  file(MAKE_DIRECTORY "${UE_OUT}")
  add_test(NAME install_package_consumer
    COMMAND ${CMAKE_COMMAND}
      -DUE_BUILD_DIR=${CMAKE_BINARY_DIR}
      -DUE_TEST_ROOT=${CMAKE_BINARY_DIR}/install-consumer-test
      -DUE_CMAKE_COMMAND=${CMAKE_COMMAND}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/consumer_test.cmake
  )

  # ---- unit / integration tests (each is one executable; exit code != 0 on any failed check)
  set(UE_TESTS test_main test_edge test_engine test_core test_runtime test_input test_world test_graphics test_renderer3d test_procedural_texture test_bvh
               test_pipeline test_physics test_animation test_animation_bridge test_animation_timeline test_animation_motion_intelligence test_animation_graph test_animation_graph_runtime test_animation_skeletal_runtime test_scene test_resources test_editor)
  foreach(t ${UE_TESTS})
    add_executable(ue_${t} tests/${t}.cpp)
    ue_target_flags(ue_${t})
    target_include_directories(ue_${t} PRIVATE tests)
    add_test(NAME ue_${t} COMMAND ue_${t} WORKING_DIRECTORY "${UE_OUT}")
  endforeach()

  # ---- legacy examples (kept; each writes under the build tree, never into the source tree)
  foreach(e demo cartoon_ball tail_chain flock viewport)
    add_executable(ue_${e} examples/${e}.cpp)
    ue_target_flags(ue_${e})
    add_test(NAME example_${e} COMMAND ue_${e} WORKING_DIRECTORY "${UE_OUT}")
  endforeach()
  add_executable(ue_scene_viewer examples/scene_viewer.cpp)
  ue_target_flags(ue_scene_viewer)
  add_test(NAME example_scene_viewer COMMAND ue_scene_viewer ${CMAKE_CURRENT_SOURCE_DIR}/scenes/viewport.scene ${UE_OUT}/scene_viewer.gif)
  foreach(e pipeline_demo character_sim)
    add_executable(ue_${e} examples/${e}.cpp)
    ue_target_flags(ue_${e})
    add_test(NAME example_${e} COMMAND ue_${e} ${UE_OUT})
  endforeach()
  # ---- deterministic 3D software-renderer demonstration
  add_executable(ue_demo_renderer3d examples/demo_renderer3d.cpp)
  ue_target_flags(ue_demo_renderer3d)
  add_test(NAME demo_renderer3d COMMAND ue_demo_renderer3d ${UE_OUT})

  # ---- tools
  add_executable(ue_inspect tools/ue_inspect.cpp)
  ue_target_flags(ue_inspect)
  add_test(NAME check_renderer3d_png COMMAND ue_inspect png ${UE_OUT}/demo_renderer3d.png 320 240)
  set_tests_properties(check_renderer3d_png PROPERTIES DEPENDS demo_renderer3d)
  add_executable(ue_bench tools/ue_bench.cpp)
  ue_target_flags(ue_bench)

  # Portable CPU BVH reference and standalone reproducible acceleration benchmark.
  add_executable(ue_bvh_bench tools/ue_bvh_bench.cpp)
  ue_target_flags(ue_bvh_bench)

  add_executable(ue_test_acceleration tests/test_acceleration.cpp)
  ue_target_flags(ue_test_acceleration)
  add_test(NAME ue_test_acceleration COMMAND ue_test_acceleration)

  # ---- the nine v0.4 demos; each verifies its own output, then ue_inspect re-checks the files independently
  set(UE_DEMOS bouncing_ball character ik_walk physics_playground multi_actor hdr_grading scene_roundtrip headless_sim editor)
  foreach(d ${UE_DEMOS})
    add_executable(ue_demo_${d} examples/demo_${d}.cpp)
    ue_target_flags(ue_demo_${d})
    target_include_directories(ue_demo_${d} PRIVATE examples)
    add_test(NAME demo_${d} COMMAND ue_demo_${d} ${UE_OUT})
  endforeach()
  add_test(NAME check_bouncing_ball_gif COMMAND ue_inspect gif ${UE_OUT}/demo_bouncing_ball.gif 90)
  add_test(NAME check_character_gif COMMAND ue_inspect gif ${UE_OUT}/demo_character.gif 120)
  add_test(NAME check_ik_walk_gif COMMAND ue_inspect gif ${UE_OUT}/demo_ik_walk.gif 120)
  add_test(NAME check_multi_actor_gif COMMAND ue_inspect gif ${UE_OUT}/demo_multi_actor.gif 90)
  add_test(NAME check_physics_png COMMAND ue_inspect png ${UE_OUT}/demo_physics.png 640 400)
  add_test(NAME check_hdr_png COMMAND ue_inspect png ${UE_OUT}/demo_hdr_graded.png 480 270)
  add_test(NAME check_editor_png COMMAND ue_inspect png ${UE_OUT}/demo_editor_3_playing.png 960 540)
  add_test(NAME check_roundtrip_scene COMMAND ue_inspect scene ${UE_OUT}/demo_roundtrip.scene)
  add_test(NAME check_editor_scene COMMAND ue_inspect scene ${UE_OUT}/demo_editor_saved.scene)
  set_tests_properties(check_bouncing_ball_gif PROPERTIES DEPENDS demo_bouncing_ball)
  set_tests_properties(check_character_gif PROPERTIES DEPENDS demo_character)
  set_tests_properties(check_ik_walk_gif PROPERTIES DEPENDS demo_ik_walk)
  set_tests_properties(check_multi_actor_gif PROPERTIES DEPENDS demo_multi_actor)
  set_tests_properties(check_physics_png PROPERTIES DEPENDS demo_physics_playground)
  set_tests_properties(check_hdr_png PROPERTIES DEPENDS demo_hdr_grading)
  set_tests_properties(check_editor_png PROPERTIES DEPENDS demo_editor)
  set_tests_properties(check_roundtrip_scene PROPERTIES DEPENDS demo_scene_roundtrip)
  set_tests_properties(check_editor_scene PROPERTIES DEPENDS demo_editor)
  foreach(s viewport character ball walker multi)
    add_test(NAME scene_${s} COMMAND ue_inspect scene ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${s}.scene)
  endforeach()
endif()


# ---- optional host-side meshoptimizer asset-cooking tools (no runtime dependency)
option(UE_ENABLE_MESHOPT_TOOLS "Build optional meshoptimizer host asset tools" OFF)
set(UE_MESHOPT_SOURCE_DIR "" CACHE PATH "Path to meshoptimizer v1.3 source checkout (no automatic download)")
if(UE_ENABLE_MESHOPT_TOOLS)
  if(NOT UE_MESHOPT_SOURCE_DIR OR NOT EXISTS "${UE_MESHOPT_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "UE_ENABLE_MESHOPT_TOOLS=ON requires UE_MESHOPT_SOURCE_DIR at meshoptimizer commit 9e1f07b159d3cb777f1c67ed31fc11fd117986f4. No dependency is downloaded automatically.")
  endif()
  find_package(Git QUIET)
  if(NOT GIT_FOUND)
    message(FATAL_ERROR "Git is required to verify the pinned meshoptimizer source revision.")
  endif()
  execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${UE_MESHOPT_SOURCE_DIR}" rev-parse HEAD
                  OUTPUT_VARIABLE UE_MESHOPT_ACTUAL_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE
                  RESULT_VARIABLE UE_MESHOPT_GIT_RESULT)
  if(NOT UE_MESHOPT_GIT_RESULT EQUAL 0 OR NOT UE_MESHOPT_ACTUAL_REVISION STREQUAL "9e1f07b159d3cb777f1c67ed31fc11fd117986f4")
    message(FATAL_ERROR "meshoptimizer checkout must be pinned at 9e1f07b159d3cb777f1c67ed31fc11fd117986f4.")
  endif()

  set(MESHOPT_BUILD_DEMO OFF CACHE BOOL "" FORCE)
  set(MESHOPT_BUILD_GLTFPACK OFF CACHE BOOL "" FORCE)
  set(MESHOPT_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
  set(MESHOPT_INSTALL OFF CACHE BOOL "" FORCE)
  add_subdirectory("${UE_MESHOPT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/meshoptimizer" EXCLUDE_FROM_ALL)

  add_executable(ue_meshopt_asset_bench tools/ue_meshopt_asset_bench.cpp)
  target_compile_features(ue_meshopt_asset_bench PRIVATE cxx_std_17)
  target_include_directories(ue_meshopt_asset_bench PRIVATE tools)
  target_link_libraries(ue_meshopt_asset_bench PRIVATE ue meshoptimizer)

  if(UE_BUILD_TESTS)
    add_executable(ue_test_meshopt_integration tests/test_meshopt_integration.cpp)
    target_compile_features(ue_test_meshopt_integration PRIVATE cxx_std_17)
    target_include_directories(ue_test_meshopt_integration PRIVATE tools)
    target_link_libraries(ue_test_meshopt_integration PRIVATE ue meshoptimizer)
    add_test(NAME ue_test_meshopt_integration COMMAND ue_test_meshopt_integration)
  endif()
endif()

# ---- optional audio module (docs/AUDIO.md)
if(UE_AUDIO)
  add_library(ue_audio STATIC src/audio/midi.cpp src/audio/synth.cpp src/audio/tsf_impl.cpp)
  ue_target_flags(ue_audio)
  target_link_libraries(ue_audio PUBLIC ue)
  target_include_directories(ue_audio SYSTEM PRIVATE third_party/tinysoundfont)
  set_source_files_properties(src/audio/tsf_impl.cpp PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")

  if(UE_BUILD_TESTS)
    find_package(Threads REQUIRED)
    foreach(t test_audio_synth test_audio_engine)
      add_executable(ue_${t} tests/${t}.cpp)
      ue_target_flags(ue_${t})
      target_include_directories(ue_${t} PRIVATE tests)
      target_link_libraries(ue_${t} PRIVATE ue_audio Threads::Threads)
      add_test(NAME ue_${t} COMMAND ue_${t} WORKING_DIRECTORY "${UE_OUT}")
    endforeach()
    # The no-allocation check wraps malloc (GNU ld); sanitizers replace it, so skip it there.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT UE_SANITIZE)
      target_compile_definitions(ue_test_audio_synth PRIVATE GSYNTH_WRAP_MALLOC)
      target_link_options(ue_test_audio_synth PRIVATE -Wl,--wrap=malloc,--wrap=realloc,--wrap=free)
    endif()
    add_executable(ue_demo_audio examples/demo_audio.cpp)
    ue_target_flags(ue_demo_audio)
    target_link_libraries(ue_demo_audio PRIVATE ue_audio)
  endif()
endif()
