cmake_minimum_required(VERSION 3.20)
project(lo_tools LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COIN_OR "Use COIN Clp and Cbc solvers" OFF)
if (COIN_OR)
    find_package(CoinUtils REQUIRED)
    find_package(Clp REQUIRED)
    find_package(Osi REQUIRED)
    find_package(Cgl REQUIRED)
    find_package(Cbc REQUIRED)
endif ()

option(HIGHS "Use HiGHS solver" ON)
if (HIGHS)
    find_package(highs CONFIG REQUIRED)
endif ()

# PDLP on GPU with cuPDLPx, the model is held by HiGHS
option(PDLP_GPU "Use cuPDLPx GPU PDLP solver (needs HIGHS and CUDA)" ON)
if (PDLP_GPU)
    if (NOT HIGHS)
        message(FATAL_ERROR "PDLP_GPU requires HIGHS=ON")
    endif ()
    find_package(CUDAToolkit REQUIRED)
    set(CUPDLPX_ROOT "$ENV{HOME}/code/pdlp/cuPDLPx" CACHE PATH "cuPDLPx source tree, built in <root>/build")
    find_library(CUPDLPX_LIBRARY cupdlpx PATHS ${CUPDLPX_ROOT}/build NO_DEFAULT_PATH REQUIRED)
endif ()

# popso LP/MILP solver, the model is held by HiGHS
option(POPSO "Use popso solver (needs HIGHS)" OFF)
if (POPSO)
    if (NOT HIGHS)
        message(FATAL_ERROR "POPSO requires HIGHS=ON")
    endif ()
    set(POPSO_ROOT "$ENV{HOME}/src/popso" CACHE PATH "popso source tree, built in <root>/build")
    find_library(POPSO_LIBRARY popso PATHS ${POPSO_ROOT}/build NO_DEFAULT_PATH REQUIRED)
endif ()

# RTE's Sirius LP/MILP solver, the model is held by HiGHS
option(SIRIUS "Use Sirius solver (needs HIGHS)" OFF)
if (SIRIUS)
    if (NOT HIGHS)
        message(FATAL_ERROR "SIRIUS requires HIGHS=ON")
    endif ()
    # sirius_solver_ROOT: the Sirius install directory
    cmake_policy(SET CMP0074 NEW)
    find_package(sirius_solver CONFIG REQUIRED)
endif ()

option(LO_TOOLS_JAVA "Build the Java binding (needs JDK 22+ and Maven)" OFF)
option(LO_TOOLS_C_API "Build the C interface lo_tools_c" ${LO_TOOLS_JAVA})
if (LO_TOOLS_JAVA AND NOT LO_TOOLS_C_API)
    message(FATAL_ERROR "LO_TOOLS_JAVA needs LO_TOOLS_C_API")
endif ()

# The static libraries end up in shared libraries: the Python module and lo_tools_c
if (LO_TOOLS_PYTHON OR LO_TOOLS_C_API)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif ()

# Kept so the copied modules resolve ${PROJECT_NAME}::xpansion_interfaces
add_subdirectory(src/xpansion_interfaces)
add_subdirectory(src/multisolver_interface)

if (COIN_OR)
    target_compile_definitions(solvers PUBLIC COIN_OR=true)
endif ()

add_subdirectory(apps)

option(LO_TOOLS_TESTS "Build the unit tests (downloads GoogleTest)" ON)
if (LO_TOOLS_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif ()

if (LO_TOOLS_C_API)
    if (LO_TOOLS_TESTS)
        include(GoogleTest)
    endif ()
    add_subdirectory(capi)
endif ()

if (LO_TOOLS_JAVA)
    add_subdirectory(java)
endif ()

option(LO_TOOLS_PYTHON "Build the Python bindings (downloads pybind11)" OFF)
if (LO_TOOLS_PYTHON)
    add_subdirectory(python)
endif ()
