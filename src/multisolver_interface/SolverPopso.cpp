#include "SolverPopso.h"

#include <algorithm>
#include <memory>

#include "popso.h"

namespace
{
using PopsoModel = std::unique_ptr<popso_model, decltype(&popso_free)>;

void popso_check(const popso_model* model, int code, const std::string& action)
{
    if (code != POPSO_OK)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : popso could not " + action + ": "
                                     + popso_last_error(model));
    }
}

int to_popso_type(HighsVarType type)
{
    switch (type)
    {
    case HighsVarType::kInteger:
        return POPSO_INTEGER;
    case HighsVarType::kSemiContinuous:
        return POPSO_SEMICONTINUOUS;
    case HighsVarType::kSemiInteger:
        return POPSO_SEMIINTEGER;
    default:
        return POPSO_CONTINUOUS;
    }
}

// Basis statuses as SolverHighs::get_basis returns them
int to_highs_basis_status(int status)
{
    switch (status)
    {
    case POPSO_BASIS_BASIC:
        return static_cast<int>(HighsBasisStatus::kBasic);
    case POPSO_BASIS_LOWER:
        return static_cast<int>(HighsBasisStatus::kLower);
    case POPSO_BASIS_UPPER:
        return static_cast<int>(HighsBasisStatus::kUpper);
    default:
        return static_cast<int>(HighsBasisStatus::kZero);
    }
}
} // namespace

/*************************************************************************************************
-----------------------------------    Constructor/Desctructor
--------------------------------
*************************************************************************************************/

SolverPopso::SolverPopso(const SolverLogManager& log_manager):
    SolverHighs(log_manager)
{
}

SolverPopso* SolverPopso::clone() const
{
    return new SolverPopso(*this);
}

/*************************************************************************************************
-----------------------------    Methods to solve the problem
---------------------------------
*************************************************************************************************/
int SolverPopso::solve_lp()
{
    // Integrality is ignored: the continuous relaxation is solved, as XPRSlpoptimize does
    return run_popso(false);
}

int SolverPopso::solve_mip()
{
    return run_popso(true);
}

int SolverPopso::run_popso(bool integer)
{
    HighsLp lp = _highs.getLp();
    lp.a_matrix_.ensureRowwise();

    PopsoModel model(popso_create(), &popso_free);
    if (model == nullptr)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : popso could not create a model.");
    }
    popso_model* m = model.get();

    std::vector<int> types(lp.num_col_, POPSO_CONTINUOUS);
    if (integer && !lp.integrality_.empty())
    {
        std::ranges::transform(lp.integrality_, types.begin(), to_popso_type);
    }
    popso_check(m,
                popso_add_vars(m,
                               lp.num_col_,
                               lp.col_lower_.data(),
                               lp.col_upper_.data(),
                               lp.col_cost_.data(),
                               types.data(),
                               nullptr),
                "add the columns");
    popso_check(m,
                popso_add_rows(m,
                               lp.num_row_,
                               lp.a_matrix_.start_.data(),
                               lp.a_matrix_.index_.data(),
                               lp.a_matrix_.value_.data(),
                               lp.row_lower_.data(),
                               lp.row_upper_.data(),
                               nullptr),
                "add the rows");
    popso_check(m,
                popso_set_objective_sense(m,
                                          lp.sense_ == ObjSense::kMaximize ? POPSO_MAXIMIZE
                                                                           : POPSO_MINIMIZE),
                "set the objective sense");
    popso_check(m, popso_set_objective_constant(m, lp.offset_), "set the objective constant");

    popso_check(m, popso_set_param(m, "threads", _threads), "set threads");
    popso_check(m, popso_set_param(m, "mip_gap", _gap), "set mip_gap");
    popso_check(m, popso_set_param(m, "lp_method", _lp_method), "set lp_method");
    popso_check(m, popso_set_param(m, "verbosity", _verbosity), "set verbosity");

    popso_check(m, popso_solve(m), "solve the problem");

    _primals.assign(lp.num_col_, 0.0);
    _objective = 0;
    if (popso_has_solution(m))
    {
        popso_check(m, popso_get_solution(m, _primals.data(), lp.num_col_), "get the solution");
        popso_check(m, popso_get_objective(m, &_objective), "get the objective");
    }

    long long iterations = 0;
    popso_get_lp_iterations(m, &iterations);
    _iterations = static_cast<int>(iterations);

    _has_duals = popso_has_duals(m) != 0;
    if (_has_duals)
    {
        _duals.resize(lp.num_row_);
        _reduced_costs.resize(lp.num_col_);
        popso_check(m, popso_get_duals(m, _duals.data(), lp.num_row_), "get the duals");
        popso_check(m,
                    popso_get_reduced_costs(m, _reduced_costs.data(), lp.num_col_),
                    "get the reduced costs");
    }

    _has_basis = popso_has_basis(m) != 0;
    if (_has_basis)
    {
        _col_basis.resize(lp.num_col_);
        _row_basis.resize(lp.num_row_);
        popso_check(m, popso_get_basis(m, _col_basis.data(), _row_basis.data()), "get the basis");
        std::ranges::transform(_col_basis, _col_basis.begin(), to_highs_basis_status);
        std::ranges::transform(_row_basis, _row_basis.begin(), to_highs_basis_status);
    }

    const int popso_status = popso_get_status(m);
    switch (popso_status)
    {
    case POPSO_STATUS_OPTIMAL:
        return OPTIMAL;
    case POPSO_STATUS_INFEASIBLE:
        return INFEASIBLE;
    case POPSO_STATUS_UNBOUNDED:
        return UNBOUNDED;
    case POPSO_STATUS_INF_OR_UNBD:
        return INForUNBOUND;
    default:
        std::cout << "Error : UNKNOWN POPSO STATUS IS : " << popso_status_string(popso_status)
                  << std::endl;
        return UNKNOWN;
    }
}

/*************************************************************************************************
-------------------------    Methods to get solutions information
-----------------------------
*************************************************************************************************/
void SolverPopso::get_basis(int* rstatus, int* cstatus) const
{
    if (!_has_basis)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : get_basis, no valid basis.");
    }
    std::ranges::copy(_col_basis, cstatus);
    std::ranges::copy(_row_basis, rstatus);
}

double SolverPopso::get_mip_value() const
{
    return _objective;
}

double SolverPopso::get_lp_value() const
{
    return _objective;
}

int SolverPopso::get_splex_num_of_ite_last() const
{
    return _iterations;
}

void SolverPopso::get_lp_sol(double* primals, double* duals, double* reduced_costs) const
{
    if (primals != NULL)
    {
        std::ranges::copy(_primals, primals);
    }

    if ((duals != NULL || reduced_costs != NULL) && !_has_duals)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : get_lp_sol, popso returned no duals.");
    }

    if (duals != NULL)
    {
        std::ranges::copy(_duals, duals);
    }

    if (reduced_costs != NULL)
    {
        std::ranges::copy(_reduced_costs, reduced_costs);
    }
}

void SolverPopso::get_mip_sol(double* primals)
{
    if (primals != NULL)
    {
        std::ranges::copy(_primals, primals);
    }
}

/*************************************************************************************************
------------------------    Methods to set algorithm or logs levels
---------------------------
*************************************************************************************************/
void SolverPopso::set_output_log_level(int loglevel)
{
    // popso logs to stdout only, not to the log file
    _verbosity = loglevel > 1 ? 2 : 0;
}

void SolverPopso::set_algorithm(const std::string& algo)
{
    if (algo == "DUAL")
    {
        _lp_method = 1;
    }
    else if (algo == "BARRIER")
    {
        _lp_method = 2;
    }
    else
    {
        // popso's barrier always runs crossover
        throw InvalidSolverOptionException("set_algorithm : " + algo, LOGLOCATION);
    }
}

void SolverPopso::set_threads(int n_threads)
{
    _threads = n_threads;
}

void SolverPopso::set_optimality_gap(double gap)
{
    // popso has no reduced cost tolerance: this is its relative MIP gap
    _gap = gap;
}

void SolverPopso::set_simplex_iter(int)
{
}
