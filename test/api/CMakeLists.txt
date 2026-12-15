include("${PROJECT_SOURCE_DIR}/nix/tests/api/Checks.cmake")
vkw_add_api_checks(vkw_api_checks ${VKW_RUNTIME_LIB}
        "${PROJECT_SOURCE_DIR}/include" "${PROJECT_BINARY_DIR}/include")
add_dependencies(vkw_api_checks vkw_generated_headers)
