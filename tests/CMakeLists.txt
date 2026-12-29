# Unit tests of the multisolver interface: one executable, run with ctest.
# The solver tests run on every solver available when ctest starts (XPRESS needs XPAUTH_PATH).

include(FetchContent)
FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(lo_tools_tests
        solver_test_common.cpp
        test_solver_config.cpp
        test_solver_factory.cpp
        test_solver_io.cpp
        test_solver_model.cpp
        test_solver_solve.cpp
        test_solver_specifics.cpp
        test_xpansion_interfaces.cpp
)
target_link_libraries(lo_tools_tests
        PRIVATE
        antaresXpansion::solvers
        GTest::gtest_main
)
target_compile_definitions(lo_tools_tests
        PRIVATE
        TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
        $<$<BOOL:${COIN_OR}>:WITH_COIN_OR>
        $<$<BOOL:${HIGHS}>:WITH_HIGHS>
        $<$<BOOL:${PDLP_GPU}>:WITH_PDLP_GPU>
        $<$<BOOL:${POPSO}>:WITH_POPSO>
        $<$<BOOL:${SIRIUS}>:WITH_SIRIUS>
)

include(GoogleTest)
# PRE_TEST: the list of solvers is read when ctest runs, not at build time
gtest_discover_tests(lo_tools_tests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 120)

# The apps
add_test(NAME app.solve_lp.HIGHS COMMAND solve_lp HIGHS)
set_tests_properties(app.solve_lp.HIGHS PROPERTIES PASS_REGULAR_EXPRESSION "objective = 11\nx = 3\ny = 1")
add_test(NAME app.solve_lp.unknown_solver COMMAND solve_lp GUROBI)
set_tests_properties(app.solve_lp.unknown_solver PROPERTIES WILL_FAIL TRUE)
add_test(NAME app.bench_solvers COMMAND bench_solvers ${CMAKE_CURRENT_SOURCE_DIR}/data/small_lp.mps 1e-6 HIGHS,PDLP)
set_tests_properties(app.bench_solvers PROPERTIES PASS_REGULAR_EXPRESSION
        "HIGHS +Optimal .* 7\\.0000000000e\\+00 +0\\.00e\\+00.*\nPDLP +Optimal")
add_test(NAME app.bench_solvers.usage COMMAND bench_solvers)
set_tests_properties(app.bench_solvers.usage PROPERTIES WILL_FAIL TRUE)
