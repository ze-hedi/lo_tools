"""Fixtures of the Python binding tests: every available solver, and the test models of tests/data."""

from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
import pytest

import lo_tools

DATA_DIR = Path(__file__).resolve().parents[2] / "tests" / "data"
INF = 1e20

# small_lp.mps: min 2x + 3y + z s.t. c1: x + y + z >= 6, c2: x - y = 1, c3: 2 <= y + z <= 8
SMALL_LP_OPTIMUM = 7.0
SMALL_LP_PRIMALS = [1.0, 0.0, 5.0]
SMALL_LP_DUALS = [1.0, 1.0, 0.0]
SMALL_LP_REDUCED_COSTS = [0.0, 3.0, 0.0]
# knapsack.mps: binary knapsack, minimized as the negative of the value
KNAPSACK_MIP_OPTIMUM = -21.0
KNAPSACK_MIP_PRIMALS = [0.0, 1.0, 1.0, 1.0]
KNAPSACK_LP_OPTIMUM = -22.0


@dataclass(frozen=True)
class Traits:
    """What a solver supports, as in tests/solver_test_common.cpp."""

    tol: float = 1e-6
    mip: bool = True
    basis: bool = True
    iteration_limit: bool = True
    algorithms: list[str] = field(default_factory=lambda: ["DUAL", "BARRIER"])


TRAITS = {
    "XPRESS": Traits(algorithms=["DUAL", "BARRIER", "BARRIER_WO_CROSSOVER"]),
    "HIGHS": Traits(algorithms=["DUAL", "BARRIER", "BARRIER_WO_CROSSOVER"]),
    "PDLP": Traits(tol=1e-3, basis=False, algorithms=["PDLP"]),
    "PDLP_GPU": Traits(tol=1e-3, mip=False, basis=False, algorithms=["PDLP"]),
    "POPSO": Traits(iteration_limit=False),
    "SIRIUS": Traits(iteration_limit=False, algorithms=["DUAL"]),
}

AVAILABLE = [s for s in lo_tools.SolverLoader.GetAvailableSolvers() if s in TRAITS]


@pytest.fixture(params=AVAILABLE)
def solver_name(request: pytest.FixtureRequest) -> str:
    return request.param


@pytest.fixture
def traits(solver_name: str) -> Traits:
    return TRAITS[solver_name]


@pytest.fixture
def factory() -> lo_tools.SolverFactory:
    return lo_tools.SolverFactory()


@pytest.fixture
def solver(factory: lo_tools.SolverFactory, solver_name: str) -> lo_tools.SolverAbstract:
    s = factory.create_solver(solver_name, lo_tools.SolverType.INTEGER)
    s.set_output_log_level(0)
    return s


@pytest.fixture
def small_lp(solver: lo_tools.SolverAbstract) -> lo_tools.SolverAbstract:
    solver.read_prob_mps(DATA_DIR / "small_lp.mps")
    return solver


@pytest.fixture
def knapsack(solver: lo_tools.SolverAbstract) -> lo_tools.SolverAbstract:
    solver.read_prob_mps(DATA_DIR / "knapsack.mps")
    return solver


def build_small_lp(solver: lo_tools.SolverAbstract) -> None:
    """Builds small_lp with add_cols / add_rows only."""
    solver.add_cols(3, 0, [2.0, 3.0, 1.0], [0, 0, 0], [], [], [0.0, 0.0, 1.0], [10.0, 5.0, INF],
                    ["x", "y", "z"])
    solver.add_rows(3, 7, "GER", [6.0, 1.0, 8.0], [0.0, 0.0, 6.0], [0, 3, 5],
                    [0, 1, 2, 0, 1, 1, 2], [1.0, 1.0, 1.0, 1.0, -1.0, 1.0, 1.0], ["c1", "c2", "c3"])


def assert_close(actual, expected, tol: float) -> None:
    np.testing.assert_allclose(np.asarray(actual), np.asarray(expected), rtol=tol, atol=tol)
