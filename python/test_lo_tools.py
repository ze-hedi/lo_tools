"""Smoke test of the Python bindings: the LP of apps/solve_lp.cpp with HiGHS."""

import sys

import lo_tools


def main() -> int:
    assert "HIGHS" in lo_tools.available_solvers()
    solver = lo_tools.SolverFactory().create_solver("HIGHS", lo_tools.SolverType.CONTINUOUS)
    solver.set_output_log_level(0)
    solver.add_cols(obj=[-3.0, -2.0], lb=[0.0, 0.0], ub=[3.0, 1e20], names=["x", "y"])
    solver.add_rows(sense="LL", rhs=[4.0, 6.0], mstart=[0, 2], cols=[0, 1, 0, 1],
                    vals=[1.0, 1.0, 1.0, 3.0], names=["c1", "c2"])
    assert solver.solve_lp() == lo_tools.SolverStatus.OPTIMAL
    primals, _, _ = solver.get_lp_sol()
    assert abs(-solver.lp_value - 11.0) < 1e-6, solver.lp_value
    assert abs(primals[0] - 3.0) < 1e-6 and abs(primals[1] - 1.0) < 1e-6, primals
    print(f"objective = {-solver.lp_value}, x = {primals[0]}, y = {primals[1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
