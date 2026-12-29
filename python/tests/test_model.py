"""Building, reading and modifying a model through SolverAbstract."""

import numpy as np
import pytest

import lo_tools

from conftest import INF, assert_close, build_small_lp


def test_status_strings(solver: lo_tools.SolverAbstract) -> None:
    assert solver.SOLVER_STRING_STATUS[0] == "OPTIMAL"
    solver._name = "my_problem"
    assert solver._name == "my_problem"


def test_empty_solver(solver: lo_tools.SolverAbstract) -> None:
    assert (solver.get_ncols(), solver.get_nrows(), solver.get_nelems()) == (0, 0, 0)
    assert solver.get_n_integer_vars() == 0


def test_build_matches_mps(solver: lo_tools.SolverAbstract, small_lp_built, small_lp) -> None:
    assert small_lp_built.get_ncols() == small_lp.get_ncols() == 3
    assert small_lp_built.get_nrows() == small_lp.get_nrows() == 3
    assert small_lp_built.get_nelems() == small_lp.get_nelems() == 7
    for name in ("get_obj", "get_lb", "get_ub"):
        assert_close(getattr(small_lp_built, name)(0, 2), getattr(small_lp, name)(0, 2), 0)
    assert small_lp_built.get_row_type(0, 2) == small_lp.get_row_type(0, 2)


@pytest.fixture
def small_lp_built(factory: lo_tools.SolverFactory, solver_name: str) -> lo_tools.SolverAbstract:
    s = factory.create_solver(solver_name, lo_tools.SolverType.INTEGER)
    s.set_output_log_level(0)
    build_small_lp(s)
    return s


def test_get_columns_data(small_lp: lo_tools.SolverAbstract) -> None:
    obj = small_lp.get_obj(0, 2)
    assert isinstance(obj, np.ndarray) and obj.dtype == np.float64
    assert_close(obj, [2.0, 3.0, 1.0], 0)
    assert_close(small_lp.get_obj(1, 2), [3.0, 1.0], 0)
    assert_close(small_lp.get_lb(0, 2), [0.0, 0.0, 1.0], 0)
    assert_close(small_lp.get_ub(0, 1), [10.0, 5.0], 0)
    assert small_lp.get_ub(2, 2)[0] >= INF
    assert small_lp.get_col_type(0, 2) == "CCC"


def test_get_rows_data(small_lp: lo_tools.SolverAbstract) -> None:
    assert small_lp.get_row_type(0, 2) == "GER"
    assert_close(small_lp.get_rhs(0, 2), [6.0, 1.0, 8.0], 0)
    assert small_lp.get_rhs_range(2, 2)[0] == pytest.approx(6.0)


def test_get_rows_matrix(small_lp: lo_tools.SolverAbstract) -> None:
    mstart, cols, vals = small_lp.get_rows(0, 2)
    assert list(mstart) == [0, 3, 5, 7]
    rows = [dict(zip(cols[mstart[i]:mstart[i + 1]], vals[mstart[i]:mstart[i + 1]]))
            for i in range(3)]
    assert rows == [{0: 1.0, 1: 1.0, 2: 1.0}, {0: 1.0, 1: -1.0}, {1: 1.0, 2: 1.0}]
    mstart, cols, vals = small_lp.get_rows(1, 1)
    assert list(mstart) == [0, 2] and len(cols) == len(vals) == 2


def test_get_cols_matrix(small_lp: lo_tools.SolverAbstract) -> None:
    mstart, rows, vals = small_lp.get_cols(0, 2)
    assert list(mstart) == [0, 2, 5, 7]
    cols = [dict(zip(rows[mstart[j]:mstart[j + 1]], vals[mstart[j]:mstart[j + 1]]))
            for j in range(3)]
    assert cols == [{0: 1.0, 1: 1.0}, {0: 1.0, 1: -1.0, 2: 1.0}, {0: 1.0, 2: 1.0}]


def test_names(small_lp: lo_tools.SolverAbstract) -> None:
    assert small_lp.get_col_names() == ["x", "y", "z"]
    assert small_lp.get_row_names() == ["c1", "c2", "c3"]
    assert small_lp.get_col_names(1, 2) == ["y", "z"]
    assert small_lp.get_row_names(0, 0) == ["c1"]
    assert small_lp.get_col_index("z") == 2
    assert small_lp.get_row_index("c2") == 1
    small_lp.chg_col_name(0, "xx")
    small_lp.chg_row_name(0, "cc1")
    small_lp.add_name(2, "zz", 2)
    small_lp.add_name(1, "cc3", 2)
    assert small_lp.get_col_names() == ["xx", "y", "zz"]
    assert small_lp.get_row_names() == ["cc1", "c2", "cc3"]
    small_lp.add_names(2, ["a", "b"], 0, 1)
    assert small_lp.get_col_names(0, 1) == ["a", "b"]


def test_numpy_inputs(solver: lo_tools.SolverAbstract) -> None:
    solver.add_cols(2, 0, np.array([1.0, 2.0]), np.zeros(2, dtype=np.int32), np.array([]),
                    np.array([]), np.zeros(2), np.full(2, 4.0))
    solver.add_rows(1, 2, "L", np.array([3.0]), np.array([]), np.array([0]),
                    np.array([0, 1]), np.array([1, 1]))
    assert (solver.get_ncols(), solver.get_nrows(), solver.get_nelems()) == (2, 1, 2)


def test_add_cols_with_matrix(small_lp: lo_tools.SolverAbstract) -> None:
    small_lp.add_cols(1, 2, [5.0], [0], [0, 2], [1.0, 2.0], [0.0], [7.0], ["w"])
    assert small_lp.get_ncols() == 4 and small_lp.get_nelems() == 9
    mstart, rows, vals = small_lp.get_cols(3, 3)
    assert dict(zip(rows, vals)) == {0: 1.0, 2: 2.0}
    assert small_lp.get_col_names(3, 3) == ["w"]


def test_size_checks(solver: lo_tools.SolverAbstract) -> None:
    with pytest.raises(ValueError, match="bdl"):
        solver.add_cols(2, 0, [1.0, 2.0], [0, 0], [], [], [0.0], [1.0, 1.0])
    with pytest.raises(ValueError, match="qrtype"):
        solver.add_rows(1, 0, "LL", [1.0], [], [0], [], [])
    with pytest.raises(ValueError, match="last"):
        solver.get_obj(2, 1)


def test_delete(small_lp: lo_tools.SolverAbstract) -> None:
    small_lp.del_rows(0, 0)
    assert small_lp.get_row_names() == ["c2", "c3"]
    small_lp.del_cols(1, 2)
    assert small_lp.get_col_names() == ["x"]
    assert small_lp.get_nelems() == 1


def test_objective(small_lp: lo_tools.SolverAbstract) -> None:
    small_lp.chg_obj([0, 2], [4.0, 5.0])
    assert_close(small_lp.get_obj(0, 2), [4.0, 3.0, 5.0], 0)
    small_lp.set_obj([7.0, 8.0], 1, 2)
    assert_close(small_lp.get_obj(0, 2), [4.0, 7.0, 8.0], 0)
    small_lp.set_obj_to_zero()
    assert_close(small_lp.get_obj(0, 2), [0.0, 0.0, 0.0], 0)
    with pytest.raises(ValueError):
        small_lp.set_obj([1.0], 0, 2)


def test_bounds_and_types(small_lp: lo_tools.SolverAbstract) -> None:
    small_lp.chg_bounds([0, 1, 2], "LUB", [1.0, 4.0, 2.0])
    assert_close(small_lp.get_lb(0, 2), [1.0, 0.0, 2.0], 0)
    assert_close(small_lp.get_ub(0, 2), [10.0, 4.0, 2.0], 0)
    small_lp.chg_col_type([0, 1], "IB")
    assert small_lp.get_col_type(0, 2) == "IBC"
    assert small_lp.get_n_integer_vars() == 2


def test_rhs_and_coefficients(small_lp: lo_tools.SolverAbstract) -> None:
    small_lp.chg_rhs(0, 7.0)
    small_lp.chg_rhs_values([1, 2], [2.0, 9.0])
    assert_close(small_lp.get_rhs(0, 2), [7.0, 2.0, 9.0], 0)
    small_lp.chg_coef(0, 0, 3.0)
    small_lp.chg_coefs([1, 2], [2, 0], [4.0, 5.0])
    mstart, cols, vals = small_lp.get_rows(0, 2)
    rows = [dict(zip(cols[mstart[i]:mstart[i + 1]], vals[mstart[i]:mstart[i + 1]]))
            for i in range(3)]
    assert rows[0][0] == 3.0 and rows[1][2] == 4.0 and rows[2][0] == 5.0
    assert small_lp.get_nelems() == 9


def test_init_and_free(solver: lo_tools.SolverAbstract) -> None:
    build_small_lp(solver)
    solver.free()
    solver.init()
    solver.set_output_log_level(0)
    assert solver.get_ncols() == 0
