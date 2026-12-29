"""SolverLoader, SolverConfig, SolverLogManager and SolverFactory."""

import pytest

import lo_tools

from conftest import AVAILABLE


def test_available_solvers_are_supported() -> None:
    supported = lo_tools.SolverLoader.GetSupportedSolvers()
    assert set(lo_tools.SolverLoader.GetAvailableSolvers()) <= set(supported)
    assert "HIGHS" in supported and "PDLP" in supported


def test_factory_lists_available_solvers(factory: lo_tools.SolverFactory) -> None:
    assert factory.get_solvers_list() == lo_tools.SolverLoader.GetAvailableSolvers()
    assert factory.is_xpress_available() == ("XPRESS" in factory.get_solvers_list())


def test_solver_config() -> None:
    config = lo_tools.SolverConfig("HIGHS")
    assert config.Name() == "highs"  # stored lowercase
    assert config == "highs"
    assert "highs" in repr(config)


def test_create_solver_every_overload(
    factory: lo_tools.SolverFactory, solver_name: str, tmp_path
) -> None:
    log = lo_tools.SolverLogManager(tmp_path / "solver.log")
    assert log.log_file_path == tmp_path / "solver.log"
    config = lo_tools.SolverConfig(solver_name)
    continuous = lo_tools.SolverType.CONTINUOUS
    solvers = [
        factory.create_solver(solver_name),
        factory.create_solver(solver_name, log),
        factory.create_solver(solver_name, continuous),
        factory.create_solver(solver_name, continuous, log),
        factory.create_solver(config),
        factory.create_solver(config, continuous),
        factory.create_solver(config, log),
        factory.create_solver(config, continuous, log),
        factory.create_solver(solver_name=solver_name, solver_type=lo_tools.SolverType.INTEGER),
    ]
    for s in solvers:
        assert isinstance(s, lo_tools.SolverAbstract)
        assert s.get_solver_name() == solver_name
        assert s.get_number_of_instances() >= 1


def test_default_log_manager() -> None:
    assert lo_tools.SolverLogManager().log_file_path.as_posix() in ("", ".")


def test_unknown_solver_raises(factory: lo_tools.SolverFactory) -> None:
    with pytest.raises(lo_tools.InvalidSolverNameError):
        factory.create_solver("GUROBI")
    with pytest.raises(RuntimeError):
        factory.create_solver("GUROBI", lo_tools.SolverType.CONTINUOUS)


@pytest.mark.skipif("HIGHS" not in AVAILABLE, reason="needs HIGHS")
def test_coin_key_needs_coin_or(factory: lo_tools.SolverFactory) -> None:
    if "CLP" in lo_tools.SolverLoader.GetAvailableSolvers():
        lp = factory.create_solver("COIN", lo_tools.SolverType.CONTINUOUS)
        mip = factory.create_solver("COIN", lo_tools.SolverType.INTEGER)
        assert (lp.get_solver_name(), mip.get_solver_name()) == ("CLP", "CBC")
    else:
        with pytest.raises(RuntimeError):
            factory.create_solver("COIN", lo_tools.SolverType.CONTINUOUS)


def test_copy_solver_and_clone(small_lp: lo_tools.SolverAbstract) -> None:
    copy = lo_tools.SolverFactory.copy_solver(small_lp)
    clone = small_lp.clone()
    for other in (copy, clone):
        assert other.get_solver_name() == small_lp.get_solver_name()
        assert other.get_ncols() == small_lp.get_ncols()
        assert other.get_nrows() == small_lp.get_nrows()
        assert other == small_lp
    copy.chg_rhs(0, 100.0)
    assert small_lp.get_rhs(0, 0)[0] == 6.0
    assert not copy == small_lp


def test_status_strings_and_zero_status_check() -> None:
    names = [s.name for s in lo_tools.SolverStatus.__members__.values()]
    assert names == ["OPTIMAL", "INFEASIBLE", "UNBOUNDED", "INForUNBOUND", "UNKNOWN"]
    lo_tools.SolverAbstract.zero_status_check(0, "nothing", "here")
    with pytest.raises(lo_tools.InvalidStatusError, match="invalid status 3"):
        lo_tools.SolverAbstract.zero_status_check(3, "do something", "here")
    with pytest.raises(lo_tools.SolverError):
        lo_tools.SolverAbstract.zero_status_check(1, "do something", "here")
