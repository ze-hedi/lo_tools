"""Reading and writing problems and bases."""

import pytest

import lo_tools

from conftest import DATA_DIR, SMALL_LP_OPTIMUM, assert_close


def reread(factory, solver_name, reader, path):
    other = factory.create_solver(solver_name, lo_tools.SolverType.INTEGER)
    other.set_output_log_level(0)
    getattr(other, reader)(path)
    return other


def test_read_lp_matches_mps(factory, solver_name, small_lp) -> None:
    lp = reread(factory, solver_name, "read_prob_lp", DATA_DIR / "small_lp.lp")
    assert (lp.get_ncols(), lp.get_nrows(), lp.get_nelems()) == (3, 3, 7)
    assert_close(lp.get_obj(0, 2), small_lp.get_obj(0, 2), 0)


def test_write_and_read_back(factory, solver_name, traits, small_lp, tmp_path) -> None:
    small_lp.write_prob_mps(tmp_path / "p.mps")
    small_lp.write_prob_lp(tmp_path / "p.lp")
    small_lp.save_prob(tmp_path / "saved")
    mps = reread(factory, solver_name, "read_prob_mps", tmp_path / "p.mps")
    assert (mps.get_ncols(), mps.get_nrows(), mps.get_nelems()) == (3, 3, 7)
    assert_close(mps.get_rhs(0, 2), small_lp.get_rhs(0, 2), 0)
    # LP writers may reorder or split rows: compare the optimum
    lp = reread(factory, solver_name, "read_prob_lp", tmp_path / "p.lp")
    assert lp.get_ncols() == 3
    assert lp.solve_lp() == lo_tools.SolverStatus.OPTIMAL
    assert lp.get_lp_value() == pytest.approx(SMALL_LP_OPTIMUM, rel=traits.tol)
    restored = factory.create_solver(solver_name)
    restored.set_output_log_level(0)
    saved = next(tmp_path.glob("saved*"))
    restored.restore_prob(saved)
    assert restored.get_ncols() == 3


def test_paths_as_strings(small_lp, tmp_path) -> None:
    small_lp.write_prob_mps(str(tmp_path / "p.mps"))
    assert (tmp_path / "p.mps").exists()


def test_read_missing_file_raises(solver) -> None:
    with pytest.raises(RuntimeError):
        solver.read_prob_mps(DATA_DIR / "does_not_exist.mps")
