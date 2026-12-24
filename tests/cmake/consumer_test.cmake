if(NOT DEFINED UE_BUILD_DIR OR NOT DEFINED UE_TEST_ROOT OR NOT DEFINED UE_CMAKE_COMMAND)
  message(FATAL_ERROR "UE_BUILD_DIR, UE_TEST_ROOT and UE_CMAKE_COMMAND are required")
endif()

set(prefix "${UE_TEST_ROOT}/prefix")
set(build "${UE_TEST_ROOT}/consumer-build")
file(REMOVE_RECURSE "${UE_TEST_ROOT}")
file(MAKE_DIRECTORY "${UE_TEST_ROOT}")

execute_process(
  COMMAND "${UE_CMAKE_COMMAND}" --install "${UE_BUILD_DIR}" --prefix "${prefix}"
  RESULT_VARIABLE install_result
  OUTPUT_VARIABLE install_out
  ERROR_VARIABLE install_err
)
if(NOT install_result EQUAL 0)
  message(FATAL_ERROR "CMake install failed:\n${install_out}\n${install_err}")
endif()

execute_process(
  COMMAND "${UE_CMAKE_COMMAND}" -S "${CMAKE_CURRENT_LIST_DIR}/consumer" -B "${build}"
          "-DCMAKE_PREFIX_PATH=${prefix}"
  RESULT_VARIABLE configure_result
  OUTPUT_VARIABLE configure_out
  ERROR_VARIABLE configure_err
)
if(NOT configure_result EQUAL 0)
  message(FATAL_ERROR "Installed package consumer configure failed:\n${configure_out}\n${configure_err}")
endif()

execute_process(
  COMMAND "${UE_CMAKE_COMMAND}" --build "${build}" --config Release
  RESULT_VARIABLE build_result
  OUTPUT_VARIABLE build_out
  ERROR_VARIABLE build_err
)
if(NOT build_result EQUAL 0)
  message(FATAL_ERROR "Installed package consumer build failed:\n${build_out}\n${build_err}")
endif()
