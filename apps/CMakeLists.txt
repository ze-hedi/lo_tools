add_executable(solve_lp solve_lp.cpp)
target_link_libraries(solve_lp PRIVATE antaresXpansion::solvers)

add_executable(bench_solvers bench_solvers.cpp)
target_link_libraries(bench_solvers PRIVATE antaresXpansion::solvers)
