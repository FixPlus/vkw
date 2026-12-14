execute_process(
        COMMAND "${PYTHON_EXECUTABLE}" "${SCRIPT}" "-path=${INPUT_DIRECTORY}"
        OUTPUT_FILE "${OUTPUT}.tmp"
        ERROR_VARIABLE generator_error
        RESULT_VARIABLE generator_result)
if(NOT generator_result EQUAL 0)
    file(REMOVE "${OUTPUT}.tmp")
    message(FATAL_ERROR "${SCRIPT} failed: ${generator_error}")
endif()
file(RENAME "${OUTPUT}.tmp" "${OUTPUT}")
