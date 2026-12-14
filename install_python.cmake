find_program(UV_EXECUTABLE NAMES uv)

if(UV_EXECUTABLE)
    message(STATUS "uv found: ${UV_EXECUTABLE}")
    message(STATUS "Installing Python ${PYTHON_VERSION} using uv...")

    execute_process(
        COMMAND "${UV_EXECUTABLE}" python list ${PYTHON_VERSION}
        ENCODING UTF-8
        OUTPUT_VARIABLE UV_PYTHON_LIST
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )

    string(REGEX MATCH "^[^ \t\r\n]+" UV_PYTHON_TARGET "${UV_PYTHON_LIST}")

    if("${UV_PYTHON_TARGET}" STREQUAL "")
        message(FATAL_ERROR "uv python list returned no Python targets")
    endif()

    message(STATUS "Selected Python target: ${UV_PYTHON_TARGET}")

    set(Python_INSTALL_DIR "${CMAKE_CURRENT_BINARY_DIR}/python")
    set(Python_ROOT_DIR "${CMAKE_CURRENT_BINARY_DIR}/python/${UV_PYTHON_TARGET}"
        CACHE PATH "Python installation directory" FORCE
    )
        
    execute_process(
        COMMAND "${UV_EXECUTABLE}" python install ${UV_PYTHON_TARGET} 
            -i "${Python_INSTALL_DIR}" -f
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        ENCODING UTF-8
        COMMAND_ERROR_IS_FATAL ANY
    )
    message(STATUS "Python is installed on ${Python_INSTALL_DIR}")

    if(CMAKE_HOST_WIN32)
        set(UV_PYTHON_EXECUTABLE "${Python_ROOT_DIR}/python.exe")
    else()
        set(UV_PYTHON_EXECUTABLE "${Python_ROOT_DIR}/bin/python3")
    endif()

    message(STATUS "Installing python dependencies...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env
            "UV_PROJECT_ENVIRONMENT=${Python_ROOT_DIR}"
            "${UV_EXECUTABLE}" sync
            --locked
            --python "${UV_PYTHON_EXECUTABLE}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        ENCODING UTF-8
        COMMAND_ERROR_IS_FATAL ANY
    )

    message(STATUS "Completed installing python dependencies.")

    if(WIN32)
        file(GLOB python_dll_files
            LIST_DIRECTORIES false
            "${Python_ROOT_DIR}/*.dll"
        )

        # file(COPY 
        #         ${python_dll_files} 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/Lib" 
        #         "${Python_ROOT_DIR}/tcl" 
        #     DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
        # )
        # file(COPY 
        #         ${python_dll_files} 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/Lib" 
        #         "${Python_ROOT_DIR}/tcl" 
        #     DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Debug"
        # )
        # file(COPY 
        #         ${python_dll_files} 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/DLLs" 
        #         "${Python_ROOT_DIR}/Lib" 
        #         "${Python_ROOT_DIR}/tcl" 
        #     DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Release"
        # )

        install(PROGRAMS ${python_dll_files} DESTINATION bin)
        install(DIRECTORY "${Python_ROOT_DIR}/DLLs" DESTINATION bin)
        install(DIRECTORY "${Python_ROOT_DIR}/Lib" DESTINATION bin)
        install(DIRECTORY "${Python_ROOT_DIR}/tcl" DESTINATION bin)
        install(FILES "${Python_ROOT_DIR}/LICENSE.txt"
            DESTINATION licenses
            RENAME "Python.txt"
        )
    endif()
else()
    message(FATAL_ERROR "uv not found!!!\n"
        "Please install uv from https://docs.astral.sh/uv/getting-started/installation/"
    )
endif()