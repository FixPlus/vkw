# Opt-in native Linux instrumentation. Flags are never usage requirements.
include_guard(GLOBAL)
option(VKW_ENABLE_SANITIZERS "Instrument runtime and owned consumers with ASan/UBSan" OFF)
if(VKW_ENABLE_SANITIZERS)
    if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
            NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "VKW_ENABLE_SANITIZERS requires native Linux GCC or Clang")
    endif()
endif()
function(vkw_project_sanitizers target)
    if(VKW_ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined
                -fsanitize-address-use-after-scope -fno-omit-frame-pointer
                -fno-sanitize-recover=all)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()
