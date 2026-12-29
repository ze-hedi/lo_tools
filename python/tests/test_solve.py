"""Solving, solutions, options, bases and presolve."""

import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest

import lo_tools

from conftest import (
    KNAPSACK_LP_OPTIMUM,
    KNAPSACK_MIP_OPTIMUM,
    KNAPSACK_MIP_PRIMALS,
    SMALL_LP_DUALS,
    SMALL_LP_OPTIMUM,
    SMALL_LP_PRIMALS,
    SMALL_LP_REDUCED_COSTS,
    assert_close,
    build_small_lp,
)

OPTIMAL = lo_tools.SolverStatus.OPTIMAL


def test_solve_lp(small_lp, traits) -> None:
    assert small_lp.solve_lp() == OPTIMAL
    assert small_lp.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)
    primals, duals, reduced_costs = small_lp.get_lp_sol()
    assert all(isinstance(a, np.ndarray) for a in (primals, duals, reduced_costs))
    assert_close(primals, SMALL_LP_PRIMALS, traits.tol)
    assert_close(duals, SMALL_LP_DUALS, traits.tol)
    assert_close(reduced_costs, SMALL_LP_REDUCED_COSTS, traits.tol)
    assert small_lp.get_splex_num_of_ite_last() >= 0


def test_solve_built_model(solver, traits) -> None:
    build_small_lp(solver)
    assert solver.solve_lp() == OPTIMAL
    assert solver.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)


def test_maximize(small_lp, traits) -> None:
    small_lp.chg_obj_direction(False)
    assert small_lp.solve_lp() == OPTIMAL
    assert small_lp.get_lp_value() > SMALL_LP_OPTIMUM
    small_lp.chg_obj_direction(True)
    assert small_lp.solve_lp() == OPTIMAL
    assert small_lp.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)


def test_infeasible(small_lp) -> None:
    small_lp.chg_bounds([0], "U", [0.0])  # x = 0 but c2: x - y = 1 with y >= 0
    assert small_lp.solve_lp() in (lo_tools.SolverStatus.INFEASIBLE,
                                   lo_tools.SolverStatus.INForUNBOUND)


def test_solve_mip(knapsack, traits) -> None:
    if not traits.mip:
        with pytest.raises(NotImplementedError):
            knapsack.solve_mip()
        return
    assert knapsack.get_n_integer_vars() == 4
    assert knapsack.solve_mip() == OPTIMAL
    assert knapsack.get_mip_value() == pytest.approx(KNAPSACK_MIP_OPTIMUM, rel=1e-6)
    assert_close(knapsack.get_mip_sol(), KNAPSACK_MIP_PRIMALS, 1e-6)


def test_lp_relaxation(knapsack, traits) -> None:
    assert knapsack.solve_lp() == OPTIMAL
    assert knapsack.get_lp_value() == pytest.approx(KNAPSACK_LP_OPTIMUM, rel=traits.tol)


SETTINGS_SCRIPT = """
import sys
import lo_tools
from conftest import build_small_lp
solver = lo_tools.SolverFactory().create_solver(sys.argv[1])
solver.set_threads(1)
solver.set_optimality_gap(1e-6)
solver.set_output_log_level(0)
build_small_lp(solver)
assert solver.solve_lp() == lo_tools.SolverStatus.OPTIMAL
print(solver.get_lp_value())
"""


def test_settings(solver_name, traits) -> None:
    # In a fresh process: HiGHS cannot change its thread count once its thread pool has started
    result = subprocess.run([sys.executable, "-c", SETTINGS_SCRIPT, solver_name],
                            cwd=Path(__file__).parent, capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stderr
    assert float(result.stdout.split()[-1]) == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)


ALL_ALGORITHMS = ["DUAL", "BARRIER", "BARRIER_WO_CROSSOVER", "PDLP"]


@pytest.mark.parametrize("algorithm", ALL_ALGORITHMS)
def test_algorithms(factory, solver_name, traits, algorithm) -> None:
    solver = factory.create_solver(solver_name)
    solver.set_output_log_level(0)
    if algorithm not in traits.algorithms:
        with pytest.raises(lo_tools.InvalidSolverOptionError):
            solver.set_algorithm(algorithm)
        return
    solver.set_algorithm(algorithm)
    build_small_lp(solver)
    assert solver.solve_lp() == OPTIMAL
    assert solver.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)


def test_unknown_algorithm(solver) -> None:
    with pytest.raises(lo_tools.InvalidSolverOptionError):
        solver.set_algorithm("SIMPLEX_PLEASE")


def test_iteration_limit(small_lp, traits) -> None:
    if not traits.iteration_limit:
        pytest.skip("no iteration limit")
    small_lp.set_simplex_iter(0)
    assert small_lp.solve_lp() != OPTIMAL


def test_basis(small_lp, traits, tmp_path) -> None:
    assert small_lp.solve_lp() == OPTIMAL
    if not traits.basis:
        pytest.skip("no basis")
    rstatus, cstatus = small_lp.get_basis()
    assert (len(rstatus), len(cstatus)) == (3, 3)
    small_lp.write_basis(tmp_path / "b.bas")
    small_lp.read_basis(tmp_path / "b.bas")
    small_lp.set_basis(rstatus, cstatus)
    assert small_lp.solve_lp() == OPTIMAL
    assert small_lp.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM)


def test_presolve(small_lp, solver_name) -> None:
    if solver_name != "XPRESS":
        with pytest.raises(NotImplementedError):
            small_lp.mark_indices_to_keep_presolve([0], [0])
        with pytest.raises(lo_tools.NotImplementedFeatureError):
            small_lp.presolve_only()
        with pytest.raises(NotImplementedError):
            small_lp.get_presolve_map()
        return
    small_lp.mark_indices_to_keep_presolve([0], [0])
    small_lp.presolve_only()
    rowmap, colmap = small_lp.get_presolve_map()
    assert len(rowmap) == small_lp.get_nrows() and len(colmap) == small_lp.get_ncols()


def test_log_file(factory, solver_name, tmp_path) -> None:
    log = lo_tools.SolverLogManager(tmp_path / "solver.log")
    s = factory.create_solver(solver_name, lo_tools.SolverType.CONTINUOUS, log)
    build_small_lp(s)
    assert s.solve_lp() == OPTIMAL
    assert (tmp_path / "solver.log").exists()
