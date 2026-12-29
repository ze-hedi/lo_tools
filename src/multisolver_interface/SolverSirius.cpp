#include "SolverSirius.h"

#include <algorithm>
#include <memory>

extern "C"
{
#include "srs_api.h"
}

namespace
{
using SiriusProblem = std::unique_ptr<SRS_PROBLEM, decltype(&SRSfreeprob)>;

void sirius_check(int code, const std::string& action)
{
    if (code != 0)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : Sirius could not " + action + ".");
    }
}

// HiGHS infinite bounds (and anything from 1e20, as HiGHS reads them) to Sirius infinite bounds
double to_sirius_bound(double value)
{
    if (value >= 1e20)
    {
        return SRS_infinite;
    }
    if (value <= -1e20)
    {
        return -SRS_infinite;
    }
    return value;
}

bool is_finite(double value)
{
    return value > -1e20 && value < 1e20;
}

bool is_basic(int sirius_status)
{
    return sirius_status == EN_BASE || sirius_status == EN_BASE_LIBRE
           || sirius_status == EN_BASE_SUR_BORNE_INF || sirius_status == EN_BASE_SUR_BORNE_SUP;
}

// Column statuses of a Sirius basis as SolverHighs::get_basis returns them
int to_highs_basis_status(int sirius_status)
{
    if (is_basic(sirius_status))
    {
        return static_cast<int>(HighsBasisStatus::kBasic);
    }
    switch (sirius_status)
    {
    case HORS_BASE_SUR_BORNE_INF:
        return static_cast<int>(HighsBasisStatus::kLower);
    case HORS_BASE_SUR_BORNE_SUP:
        return static_cast<int>(HighsBasisStatus::kUpper);
    default:
        return static_cast<int>(HighsBasisStatus::kZero);
    }
}

int to_sirius_basis_status(HighsBasisStatus status)
{
    switch (status)
    {
    case HighsBasisStatus::kBasic:
        return EN_BASE;
    case HighsBasisStatus::kUpper:
        return HORS_BASE_SUR_BORNE_SUP;
    case HighsBasisStatus::kZero:
        return HORS_BASE_A_ZERO;
    default:
        return HORS_BASE_SUR_BORNE_INF;
    }
}

// The model as Sirius takes it: rows '<', '>', '=' and a slack column per ranged or free row
struct SiriusModel
{
    std::vector<double> cost, lower, upper;
    std::vector<int> types;
    std::vector<double> rhs;
    std::vector<char> sense;
    std::vector<int> start, count, index;
    std::vector<double> value;
    std::vector<int> slack_of_row; // -1, or the slack column of the row
};

SiriusModel make_sirius_model(const HighsLp& lp, bool integer)
{
    const double direction = lp.sense_ == ObjSense::kMaximize ? -1.0 : 1.0;
    SiriusModel m;
    for (int j = 0; j < lp.num_col_; ++j)
    {
        m.cost.push_back(direction * lp.col_cost_[j]);
        m.lower.push_back(to_sirius_bound(lp.col_lower_[j]));
        m.upper.push_back(to_sirius_bound(lp.col_upper_[j]));
        const bool is_integer = integer && !lp.integrality_.empty()
                                && lp.integrality_[j] != HighsVarType::kContinuous;
        if (is_integer && (lp.col_lower_[j] < 0 || lp.col_upper_[j] > 1))
        {
            throw NotImplementedFeatureSolverException(
              "solve_mip: SIRIUS only takes binary integer variables");
        }
        m.types.push_back(is_integer ? SRS_INTEGER_VAR : SRS_CONTINUOUS_VAR);
    }

    m.slack_of_row.assign(lp.num_row_, -1);
    const auto& a = lp.a_matrix_;
    for (int i = 0; i < lp.num_row_; ++i)
    {
        m.start.push_back(static_cast<int>(m.index.size()));
        for (int k = a.start_[i]; k < a.start_[i + 1]; ++k)
        {
            m.index.push_back(a.index_[k]);
            m.value.push_back(a.value_[k]);
        }

        const double lo = lp.row_lower_[i];
        const double up = lp.row_upper_[i];
        if (lo == up)
        {
            m.sense.push_back(SRS_EQUAL);
            m.rhs.push_back(lo);
        }
        else if (!is_finite(lo) && is_finite(up))
        {
            m.sense.push_back(SRS_LESSER_THAN);
            m.rhs.push_back(up);
        }
        else if (is_finite(lo) && !is_finite(up))
        {
            m.sense.push_back(SRS_GREATER_THAN);
            m.rhs.push_back(lo);
        }
        else
        {
            // Ranged or free row: ax - s = 0, lo <= s <= up
            const int slack = static_cast<int>(m.cost.size());
            m.slack_of_row[i] = slack;
            m.cost.push_back(0.0);
            m.lower.push_back(to_sirius_bound(lo));
            m.upper.push_back(to_sirius_bound(up));
            m.types.push_back(SRS_CONTINUOUS_VAR);
            m.index.push_back(slack);
            m.value.push_back(-1.0);
            m.sense.push_back(SRS_EQUAL);
            m.rhs.push_back(0.0);
        }
        m.count.push_back(static_cast<int>(m.index.size()) - m.start.back());
    }
    return m;
}
} // namespace

/*************************************************************************************************
-----------------------------------    Constructor/Desctructor
--------------------------------
*************************************************************************************************/

SolverSirius::SolverSirius(const SolverLogManager& log_manager):
    SolverHighs(log_manager)
{
}

SolverSirius* SolverSirius::clone() const
{
    return new SolverSirius(*this);
}

/*************************************************************************************************
-----------------------------    Methods to solve the problem
---------------------------------
*************************************************************************************************/
int SolverSirius::solve_lp()
{
    // Integrality is ignored: the continuous relaxation is solved, as XPRSlpoptimize does
    return run_sirius(false);
}

int SolverSirius::solve_mip()
{
    return run_sirius(true);
}

int SolverSirius::run_sirius(bool integer)
{
    HighsLp lp = _highs.getLp();
    lp.a_matrix_.ensureRowwise();
    SiriusModel m = make_sirius_model(lp, integer);
    const int ncols = static_cast<int>(m.cost.size());
    const bool is_mip = std::ranges::find(m.types, SRS_INTEGER_VAR) != m.types.end();

    SiriusProblem problem(SRScreateprob(), &SRSfreeprob);
    if (problem == nullptr)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : Sirius could not create a problem.");
    }
    SRS_PROBLEM* p = problem.get();

    sirius_check(SRScreatecols(p,
                               ncols,
                               m.cost.data(),
                               m.types.data(),
                               m.lower.data(),
                               m.upper.data(),
                               nullptr),
                 "add the columns");
    // Sirius copies the range array even if no row uses it
    std::vector<double> range(lp.num_row_, 0.0);
    sirius_check(SRScreaterows(p, lp.num_row_, m.rhs.data(), range.data(), m.sense.data(), nullptr),
                 "add the rows");
    sirius_check(SRSsetcoefs(p, m.start.data(), m.count.data(), m.index.data(), m.value.data()),
                 "set the matrix");

    sirius_check(SRSsetintparams(p, SRS_PARAM_VERBOSE_SPX, _verbosity), "set VERBOSE_SPX");
    sirius_check(SRSsetintparams(p, SRS_PARAM_VERBOSE_PNE, _verbosity), "set VERBOSE_PNE");
    sirius_check(SRSsetdoubleparams(p, SRS_PARAM_RELATIVE_GAP, _gap), "set RELATIVE_GAP");

    // Warm start from the basis given to HiGHS by set_basis or read_basis
    const HighsBasis& start = _highs.getBasis();
    if (!is_mip && start.valid && static_cast<int>(start.col_status.size()) == lp.num_col_
        && static_cast<int>(start.row_status.size()) == lp.num_row_)
    {
        std::vector<int> col_status(ncols), row_status(lp.num_row_);
        std::ranges::transform(start.col_status, col_status.begin(), to_sirius_basis_status);
        for (int i = 0; i < lp.num_row_; ++i)
        {
            // A row is basic in Sirius when its slack is: the slack column of a ranged row
            // carries the HiGHS row status and the row itself stays nonbasic
            const int sirius_status = to_sirius_basis_status(start.row_status[i]);
            if (m.slack_of_row[i] >= 0)
            {
                col_status[m.slack_of_row[i]] = sirius_status;
                row_status[i] = HORS_BASE_SUR_BORNE_INF;
            }
            else
            {
                row_status[i] = sirius_status;
            }
        }
        sirius_check(SRSoptimizewithinitialbasis(p, col_status.data(), row_status.data()),
                     "solve the problem");
    }
    else
    {
        sirius_check(SRSoptimize(p), "solve the problem");
    }

    const int sirius_status = SRSgetproblemstatus(p);
    const bool has_solution = sirius_status == SRS_STATUS_OPTIMAL
                              || sirius_status == SRS_STATUS_TIMEOUT_WITH_SOL;
    const double direction = lp.sense_ == ObjSense::kMaximize ? -1.0 : 1.0;

    std::vector<double> x(ncols, 0.0);
    double* x_ptr = x.data();
    _primals.assign(lp.num_col_, 0.0);
    _objective = 0;
    if (has_solution)
    {
        sirius_check(SRSgetx(p, &x_ptr), "get the solution");
        std::copy_n(x.begin(), lp.num_col_, _primals.begin());
        _objective = lp.offset_;
        for (int j = 0; j < lp.num_col_; ++j)
        {
            _objective += lp.col_cost_[j] * _primals[j];
        }
    }

    _iterations = 0;
    _has_duals = has_solution && !is_mip;
    _has_basis = _has_duals;
    if (_has_duals)
    {
        // Sirius counts the last pass, which only finds the basis optimal: keep the pivots
        SRSgetspxitercount(p, &_iterations);
        _iterations = std::max(0, _iterations - 1);

        // Sirius gives the duals of '>' rows with the opposite sign, and reduced costs that
        // follow them: fix the duals and compute the reduced costs c - A^T y
        _duals.resize(lp.num_row_);
        double* duals_ptr = _duals.data();
        sirius_check(SRSgetdualvalues(p, &duals_ptr), "get the duals");
        for (int i = 0; i < lp.num_row_; ++i)
        {
            // Sirius minimized the negated objective of a maximization
            _duals[i] *= (m.sense[i] == SRS_GREATER_THAN ? -1.0 : 1.0) * direction;
        }
        _reduced_costs = lp.col_cost_;
        for (int i = 0; i < lp.num_row_; ++i)
        {
            for (int k = lp.a_matrix_.start_[i]; k < lp.a_matrix_.start_[i + 1]; ++k)
            {
                _reduced_costs[lp.a_matrix_.index_[k]] -= lp.a_matrix_.value_[k] * _duals[i];
            }
        }

        std::vector<char> col_status(ncols), row_status(lp.num_row_);
        char* col_status_ptr = col_status.data();
        char* row_status_ptr = row_status.data();
        sirius_check(SRSgetcolbasisstatus(p, &col_status_ptr), "get the column basis");
        sirius_check(SRSgetrowbasisstatus(p, &row_status_ptr), "get the row basis");
        _col_basis.resize(lp.num_col_);
        std::transform(col_status.begin(),
                       col_status.begin() + lp.num_col_,
                       _col_basis.begin(),
                       to_highs_basis_status);
        _row_basis.resize(lp.num_row_);
        for (int i = 0; i < lp.num_row_; ++i)
        {
            if (m.slack_of_row[i] >= 0)
            {
                _row_basis[i] = to_highs_basis_status(col_status[m.slack_of_row[i]]);
            }
            else if (row_status[i] == EN_BASE)
            {
                _row_basis[i] = static_cast<int>(HighsBasisStatus::kBasic);
            }
            else
            {
                // A tight '<' row is at its upper bound, '>' and '=' rows at their lower bound
                _row_basis[i] = static_cast<int>(m.sense[i] == SRS_LESSER_THAN
                                                   ? HighsBasisStatus::kUpper
                                                   : HighsBasisStatus::kLower);
            }
        }
    }

    if (_has_basis)
    {
        // The basis goes to HiGHS: write_basis writes it and the next LP solve starts from it
        HighsBasis basis;
        basis.valid = true;
        basis.alien = false;
        std::ranges::transform(_col_basis,
                               std::back_inserter(basis.col_status),
                               [](int status) { return static_cast<HighsBasisStatus>(status); });
        std::ranges::transform(_row_basis,
                               std::back_inserter(basis.row_status),
                               [](int status) { return static_cast<HighsBasisStatus>(status); });
        if (_highs.setBasis(basis) == HighsStatus::kError)
        {
            throw GenericSolverException(LOGLOCATION + "ERROR : HiGHS rejected the Sirius basis.");
        }
    }

    if (!is_mip && sirius_status == SRS_STATUS_UNFEASIBLE && !_feasibility_check)
    {
        // The dual simplex only says that it found no solution. If a solve with a zero objective
        // finds the LP feasible, it is unbounded, unless every column is bounded: then the first
        // solve failed on numerics
        if (!is_feasible(lp))
        {
            return INFEASIBLE;
        }
        const bool has_unbounded_col
          = std::ranges::any_of(m.lower, [](double b) { return b <= -SRS_infinite; })
            || std::ranges::any_of(m.upper, [](double b) { return b >= SRS_infinite; });
        if (has_unbounded_col)
        {
            return UNBOUNDED;
        }
        std::cout << "Error : SIRIUS found no solution of a feasible bounded LP" << std::endl;
        return UNKNOWN;
    }

    switch (sirius_status)
    {
    case SRS_STATUS_OPTIMAL:
        return OPTIMAL;
    case SRS_STATUS_UNFEASIBLE:
        return INFEASIBLE;
    case SRS_STATUS_UNBOUNDED:
        return UNBOUNDED;
    default:
        std::cout << "Error : UNKNOWN SIRIUS STATUS IS : " << sirius_status << std::endl;
        return UNKNOWN;
    }
}

bool SolverSirius::is_feasible(const HighsLp& lp) const
{
    SolverSirius check(*this);
    check._feasibility_check = true;
    check._highs.passModel(lp);
    check._highs.changeColsCost(0, lp.num_col_ - 1, std::vector<double>(lp.num_col_, 0.0).data());
    return check.run_sirius(false) == OPTIMAL;
}

/*************************************************************************************************
-------------------------    Methods to get solutions information
-----------------------------
*************************************************************************************************/
void SolverSirius::get_basis(int* rstatus, int* cstatus) const
{
    if (!_has_basis)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : get_basis, no valid basis.");
    }
    if (cstatus != NULL)
    {
        std::ranges::copy(_col_basis, cstatus);
    }
    if (rstatus != NULL)
    {
        std::ranges::copy(_row_basis, rstatus);
    }
}

double SolverSirius::get_mip_value() const
{
    return _objective;
}

double SolverSirius::get_lp_value() const
{
    return _objective;
}

int SolverSirius::get_splex_num_of_ite_last() const
{
    return _iterations;
}

void SolverSirius::get_lp_sol(double* primals, double* duals, double* reduced_costs) const
{
    if (primals != NULL)
    {
        std::ranges::copy(_primals, primals);
    }

    if ((duals != NULL || reduced_costs != NULL) && !_has_duals)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : get_lp_sol, Sirius returned no duals.");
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

void SolverSirius::get_mip_sol(double* primals)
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
void SolverSirius::set_output_log_level(int loglevel)
{
    // Sirius logs to stdout only, not to the log file
    _verbosity = loglevel > 1 ? 1 : 0;
}

void SolverSirius::set_algorithm(const std::string& algo)
{
    if (algo != "DUAL")
    {
        throw InvalidSolverOptionException("set_algorithm : " + algo, LOGLOCATION);
    }
}

void SolverSirius::set_threads(int)
{
}

void SolverSirius::set_optimality_gap(double gap)
{
    // Sirius has no reduced cost tolerance: this is its relative MIP gap
    _gap = gap;
}

void SolverSirius::set_simplex_iter(int)
{
}
