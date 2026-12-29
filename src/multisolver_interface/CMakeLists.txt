# ===========================================================================
# CMake configuration
# ===========================================================================

# ===========================================================================
# External requirements
# ===========================================================================

# ===========================================================================
# Targets
# ===========================================================================

# ---------------------------------------------------------------------------
# Conditionnal settings of solver source files
# ---------------------------------------------------------------------------
list(APPEND Solver_sources
        ${CMAKE_CURRENT_LIST_DIR}/SolverAbstract.cpp
        ${CMAKE_CURRENT_LIST_DIR}/SolverFactory.cpp
        ${CMAKE_CURRENT_LIST_DIR}/SolverConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/Solver.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/SolverAbstract.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/SolverConfig.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/SolverFactory.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/dynamic_library.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/antares-xpansion/multisolver_interface/environment.h

)

list(APPEND XPRESS_LOAD
        ${CMAKE_CURRENT_LIST_DIR}/environment.cc
)

# XPRESS
list(APPEND Solver_sources
        ${CMAKE_CURRENT_LIST_DIR}/SolverXpress.cpp
        ${CMAKE_CURRENT_LIST_DIR}/include/antares-xpansion/multisolver_interface/SolverXpress.h
)

#Clp - CBc
IF (COIN_OR)
    list(APPEND Solver_sources
            ${CMAKE_CURRENT_LIST_DIR}/SolverCbc.cpp
            ${CMAKE_CURRENT_LIST_DIR}/SolverClp.cpp
            ${CMAKE_CURRENT_LIST_DIR}/COIN_common_functions.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/COIN_common_functions.h
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverCbc.h
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverClp.h
    )
ENDIF (COIN_OR)

#HiGHS
IF (HIGHS)
    list(APPEND Solver_sources
            ${CMAKE_CURRENT_LIST_DIR}/SolverHighs.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverHighs.h
            ${CMAKE_CURRENT_LIST_DIR}/SolverPdlp.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverPdlp.h
    )
ENDIF (HIGHS)

#cuPDLPx
IF (PDLP_GPU)
    list(APPEND Solver_sources
            ${CMAKE_CURRENT_LIST_DIR}/SolverPdlpGpu.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverPdlpGpu.h
    )
ENDIF (PDLP_GPU)

#popso
IF (POPSO)
    list(APPEND Solver_sources
            ${CMAKE_CURRENT_LIST_DIR}/SolverPopso.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverPopso.h
    )
ENDIF (POPSO)

#Sirius
IF (SIRIUS)
    list(APPEND Solver_sources
            ${CMAKE_CURRENT_LIST_DIR}/SolverSirius.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/private/SolverSirius.h
    )
ENDIF (SIRIUS)

# ---------------------------------------------------------------------------
# Solver library creation and conditionnal link to internal solvers libraries
# ---------------------------------------------------------------------------
add_library(solvers)
target_sources(solvers PRIVATE
        ${Solver_sources}
        ${XPRESS_LOAD}
)

add_library(antaresXpansion::solvers ALIAS solvers)

target_include_directories(solvers
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        PRIVATE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/private>
)

target_link_libraries(solvers
        PUBLIC
        ${PROJECT_NAME}::xpansion_interfaces
        ${CMAKE_DL_LIBS}
)

#CLP-CBC
if (COIN_OR)
    target_link_libraries(solvers
            PRIVATE
            Coin::Clp
            Coin::Cgl
            Coin::CoinUtils
            Coin::Osi
            Coin::Cbc
    )
endif ()

#HiGHS
if (HIGHS)
    target_link_libraries(solvers
            PRIVATE
            highs::highs
    )
    target_compile_definitions(solvers PRIVATE HIGHS=true)
endif ()

#cuPDLPx
if (PDLP_GPU)
    target_include_directories(solvers PRIVATE ${CUPDLPX_ROOT}/include)
    target_link_libraries(solvers
            PRIVATE
            ${CUPDLPX_LIBRARY}
            CUDA::cudart
    )
    # libcupdlpx needs cuBLAS and cuSPARSE but has no RUNPATH to find them: linked here (kept by
    # --as-needed linkers), executables load them from the CUDA toolkit directory without
    # LD_LIBRARY_PATH
    target_link_libraries(solvers
            PRIVATE
            "-Wl,--push-state,--no-as-needed"
            CUDA::cublas
            CUDA::cusparse
            "-Wl,--pop-state"
    )
    target_compile_definitions(solvers PRIVATE PDLP_GPU=true)
endif ()

#popso
if (POPSO)
    target_include_directories(solvers PRIVATE ${POPSO_ROOT}/include)
    target_link_libraries(solvers
            PRIVATE
            ${POPSO_LIBRARY}
    )
    target_compile_definitions(solvers PRIVATE POPSO=true)
endif ()

#Sirius
if (SIRIUS)
    target_link_libraries(solvers PRIVATE sirius_solver)
    target_compile_definitions(solvers PRIVATE SIRIUS=true)
endif ()

install(DIRECTORY include/antares-xpansion
        DESTINATION "include"
)