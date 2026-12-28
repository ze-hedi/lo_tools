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

# Kept so the copied modules resolve ${PROJECT_NAME}::xpansion_interfaces
add_subdirectory(src/xpansion_interfaces)
add_subdirectory(src/multisolver_interface)

if (COIN_OR)
    target_compile_definitions(solvers PUBLIC COIN_OR=true)
endif ()

add_subdirectory(apps)
