cmake_minimum_required(VERSION 3.19)

project(pybind11_example_cpp_calls_python)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# control where the static and shared libraries are built so that on windows
# we don't need to tinker with the path to run the executable
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

set(gcc_like_cxx "$<COMPILE_LANG_AND_ID:CXX,ARMClang,AppleClang,Clang,GNU,LCC>")
set(msvc_cxx "$<COMPILE_LANG_AND_ID:CXX,MSVC>")
set(msvc_c "$<COMPILE_LANG_AND_ID:C,MSVC>")

# compiler warning options
add_compile_options(
    "$<${gcc_like_cxx}:$<BUILD_INTERFACE:-Wall;-Wextra;-Wshadow;-Wformat=2;-Wunused>>"
    "$<${msvc_cxx}:$<BUILD_INTERFACE:/W4>>")

# MSVC /permissive- compile option
add_compile_options(
    "$<${msvc_cxx}:$<BUILD_INTERFACE:/permissive->>")

# MSVC utf-8 option
add_compile_options(
    "$<${msvc_cxx}:$<BUILD_INTERFACE:/utf-8>>"
    "$<${msvc_c}:$<BUILD_INTERFACE:/utf-8>>"
)

set(PYTHON_VERSION 3.12 CACHE STRING
    "Python version to install"
)
include(install_python.cmake)

find_package(OpenCV REQUIRED)
find_package(Python ${PYTHON_VERSION} REQUIRED EXACT COMPONENTS Interpreter Development)
add_subdirectory(extern/pybind11)
add_subdirectory(extern/spdlog)

pybind11_add_module(example src/cpp/example_module.cc)

set(PY_MODULES_DIR "${CMAKE_CURRENT_BINARY_DIR}/py_modules")
set(ALGORITHM_PY_HEADER "${PY_MODULES_DIR}/algorithm_py.h")
set(ALGORITHM_PY_SOURCE "${PY_MODULES_DIR}/algorithm_py.cc")

add_custom_command(
    OUTPUT 
        "${ALGORITHM_PY_HEADER}"
        "${ALGORITHM_PY_SOURCE}"
    
    COMMAND ${UV_EXECUTABLE} run python 
        "${CMAKE_CURRENT_SOURCE_DIR}/src/python/file_to_header.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/python/algorithm.py"
        -o "${PY_MODULES_DIR}" -f
        --output-name algorithm_py

    DEPENDS 
        "${CMAKE_CURRENT_SOURCE_DIR}/src/python/file_to_header.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/python/algorithm.py"

    VERBATIM
)

add_executable(interpreter_embedding_examples 
    src/cpp/interpreter_embedding_examples.cc
)
target_link_libraries(interpreter_embedding_examples PRIVATE pybind11::embed)
target_compile_definitions(interpreter_embedding_examples
    PRIVATE PROJECT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

add_executable(type_conversion_examples src/cpp/type_conversion_examples.cc)
target_include_directories(type_conversion_examples PRIVATE extern/eigen)
target_link_libraries(type_conversion_examples PRIVATE pybind11::embed)

add_executable(check_array_pass 
    src/cpp/check_array_pass.cc
    ${ALGORITHM_PY_SOURCE}
    ${ALGORITHM_PY_HEADER}
)
target_include_directories(check_array_pass PRIVATE ${PY_MODULES_DIR})
target_link_libraries(check_array_pass 
    PRIVATE ${OpenCV_LIBS}
    PRIVATE pybind11::embed
)

add_executable(python_runtime
    src/cpp/python_runtime.cc
    ${ALGORITHM_PY_SOURCE}
    ${ALGORITHM_PY_HEADER}
)
target_include_directories(python_runtime PRIVATE ${PY_MODULES_DIR})
target_link_libraries(python_runtime 
    PRIVATE spdlog::spdlog_header_only
    PRIVATE pybind11::embed
)