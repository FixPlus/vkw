include(GenerateExportHeader)

generate_export_header(${VKW_RUNTIME_LIB} EXPORT_FILE_NAME ${VKW_GENERATED_DIR}/vkwrt.h)
install(FILES ${VKW_GENERATED_DIR}/vkwrt.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vkw)
set_property(TARGET ${VKW_RUNTIME_LIB} PROPERTY VERSION ${PROJECT_VERSION})

install(TARGETS ${VKW_RUNTIME_LIB} EXPORT ${PROJECT_NAME}Targets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${PROJECT_NAME}ConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
)
export(EXPORT ${PROJECT_NAME}Targets
        FILE "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${PROJECT_NAME}Targets.cmake"
        NAMESPACE ${PROJECT_NAME}::
)
set(ConfigPackageLocation ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})
configure_package_config_file(cmake/${PROJECT_NAME}Config.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${PROJECT_NAME}Config.cmake"
        INSTALL_DESTINATION ${ConfigPackageLocation}
)
foreach(_dependency_file find_dependencies.cmake find_vulkan_headers.cmake)
    configure_file("cmake/${_dependency_file}"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${_dependency_file}" COPYONLY)
endforeach()

install(EXPORT ${PROJECT_NAME}Targets
        FILE ${PROJECT_NAME}Targets.cmake
        NAMESPACE ${PROJECT_NAME}::
        DESTINATION ${ConfigPackageLocation}
)
install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${PROJECT_NAME}Config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/${PROJECT_NAME}ConfigVersion.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/find_dependencies.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/find_vulkan_headers.cmake"
        DESTINATION ${ConfigPackageLocation}
        COMPONENT Devel
)
