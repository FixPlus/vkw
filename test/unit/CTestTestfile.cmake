# Relocatable entry point for the packaged Windows unit-test executable.
# Paths are relative to CTest's working directory, the bundle root.
add_test(vkw.unit "bin/vkw_unit_tests.exe")
set(_vkw_test_env "VK_DRIVER_FILES=bin/vk_swiftshader_icd.json")
if(DEFINED ENV{WSL_DISTRO_NAME} AND NOT CMAKE_HOST_WIN32)
    # WSL only forwards explicitly listed environment variables to Windows.
    # This relative path works on both platforms without path translation.
    string(REPLACE ":" ";" _vkw_wslenv "$ENV{WSLENV}")
    list(FILTER _vkw_wslenv EXCLUDE REGEX "^VK_DRIVER_FILES(/.*)?$")
    list(APPEND _vkw_wslenv "VK_DRIVER_FILES")
    list(JOIN _vkw_wslenv ":" _vkw_wslenv)
    list(APPEND _vkw_test_env "WSLENV=${_vkw_wslenv}")
endif()
set_tests_properties(vkw.unit PROPERTIES
        LABELS "unit" TIMEOUT 60 ENVIRONMENT "${_vkw_test_env}")
