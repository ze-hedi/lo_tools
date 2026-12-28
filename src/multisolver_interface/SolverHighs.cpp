#include "SolverHighs.h"

#include <atomic>
#include <cstdio>

using namespace std::literals;

static_assert(sizeof(HighsInt) == sizeof(int), "HiGHS must be built with 32 bits HighsInt");

namespace
{
std::atomic<int>& number_of_problems_counter()
{
    static std::atomic<int> counter{0};
    return counter;
}

// HighsStatus::kWarning is not an error, only kError is
void highs_status_check(HighsStatus status,
                        const std::string& action_failed,
                        const std::string& log_location)
{
    if (status == HighsStatus::kError)
    {
        throw InvalidStatusException(static_cast<int>(status), action_failed, log_location);
    }
}

bool is_neg_inf(double val)
{
    return val <= -kHighsInf;
}

bool is_pos_inf(double val)
{
    return val >= kHighsInf;
}

char row_type_from_bounds(double lower, double upper)
{
    if (lower == upper)
    {
        return 'E';
    }
    if (is_neg_inf(lower) && is_pos_inf(upper))
    {
        return 'N';
    }
    if (is_neg_inf(lower))
    {
        return 'L';
    }
    if (is_pos_inf(upper))
    {
        return 'G';
    }
    return 'R';
}
} // namespace

/*************************************************************************************************
-----------------------------------    Constructor/Desctructor
--------------------------------
*************************************************************************************************/

SolverHighs::SolverHighs(const SolverLogManager& log_manager):
    SolverHighs()
{
    _fp = log_manager.log_file_ptr;
    attach_log_file();
}

SolverHighs* SolverHighs::clone() const
{
    return new SolverHighs(*this);
}

SolverHighs::SolverHighs()
{
    number_of_problems_counter() += 1;
    set_output_log_level(0);
}

SolverHighs::SolverHighs(const SolverHighs& toCopy):
    SolverHighs()
{
    highs_status_check(_highs.passOptions(toCopy._highs.getOptions()),
                       "copy options",
                       LOGLOCATION);
    highs_status_check(_highs.passModel(toCopy._highs.getLp()), "copy model", LOGLOCATION);
    _fp = toCopy._fp;
    attach_log_file();
}

SolverHighs::~SolverHighs()
{
    number_of_problems_counter() -= 1;
    SolverHighs::free();
}

int SolverHighs::get_number_of_instances()
{
    return number_of_problems_counter();
}

/*************************************************************************************************
-----------------------------------    Output stream management
------------------------------
*************************************************************************************************/
void SolverHighs::attach_log_file()
{
    if (!_fp)
    {
        return;
    }
    _highs.setOptionValue("log_to_console", false);
    _highs.setCallback(
      [](int, const std::string& message, const auto*, auto*, void* user_data)
      { std::fputs(message.c_str(), static_cast<FILE*>(user_data)); },
      _fp);
    _highs.startCallback(kCallbackLogging);
}

/*************************************************************************************************
------------    Destruction of inner strctures and datas, closing environments
---------------
*************************************************************************************************/
void SolverHighs::init()
{
    _highs.clearModel();
}

void SolverHighs::free()
{
}

/*************************************************************************************************
-------------------------------    Reading & Writing problems
-------------------------------
*************************************************************************************************/
void SolverHighs::write_prob_mps(const std::filesystem::path& filename)
{
    auto filename_to_use = filename;
    if (filename_to_use.extension() != ".mps")
    {
        filename_to_use.replace_extension(".mps");
    }
    highs_status_check(_highs.writeModel(filename_to_use.string()),
                       "write problem as MPS",
                       LOGLOCATION);
}

void SolverHighs::write_prob_lp(const std::filesystem::path& filename)
{
    auto filename_to_use = filename;
    if (filename_to_use.extension() != ".lp")
    {
        filename_to_use.replace_extension(".lp");
    }
    highs_status_check(_highs.writeModel(filename_to_use.string()),
                       "write problem as LP",
                       LOGLOCATION);
}

void SolverHighs::write_basis(const std::filesystem::path& filename)
{
    highs_status_check(_highs.writeBasis(filename.string()), "write basis", LOGLOCATION);
}

void SolverHighs::read_prob_mps(const std::filesystem::path& filename)
{
    auto filename_to_use = filename;
    if (filename_to_use.extension() != ".mps")
    {
        filename_to_use.replace_extension(".mps");
    }
    highs_status_check(_highs.readModel(filename_to_use.string()),
                       " HiGHS readModel "s + filename_to_use.string(),
                       LOGLOCATION);
}

void SolverHighs::read_prob_lp(const std::filesystem::path& filename)
{
    highs_status_check(_highs.readModel(filename.string()),
                       " HiGHS readModel "s + filename.string(),
                       LOGLOCATION);
}

void SolverHighs::read_basis(const std::filesystem::path& filename)
{
    highs_status_check(_highs.readBasis(filename.string()), "read basis", LOGLOCATION);
}

void SolverHighs::set_basis(std::span<int> rstatus, std::span<int> cstatus)
{
    HighsBasis basis;
    basis.valid = true;
    basis.alien = false;
    basis.row_status.reserve(rstatus.size());
    for (int status: rstatus)
    {
        basis.row_status.push_back(static_cast<HighsBasisStatus>(status));
    }
    basis.col_status.reserve(cstatus.size());
    for (int status: cstatus)
    {
        basis.col_status.push_back(static_cast<HighsBasisStatus>(status));
    }
    highs_status_check(_highs.setBasis(basis), "set basis", LOGLOCATION);
}

/*************************************************************************************************
-----------------------    Get general informations about problem
----------------------------
*************************************************************************************************/
int SolverHighs::get_ncols() const
{
    return _highs.getNumCol();
}

int SolverHighs::get_nrows() const
{
    return _highs.getNumRow();
}

int SolverHighs::get_nelems() const
{
    return _highs.getNumNz();
}

int SolverHighs::get_n_integer_vars() const
{
    const auto& integrality = _highs.getLp().integrality_;
    return static_cast<int>(
      std::count(integrality.cbegin(), integrality.cend(), HighsVarType::kInteger));
}

void SolverHighs::get_obj(double* obj, int first, int last) const
{
    const auto& cost = _highs.getLp().col_cost_;
    for (int i = first; i < last + 1; i++)
    {
        obj[i - first] = cost[i];
    }
}

void SolverHighs::set_obj_to_zero()
{
    auto ncols = get_ncols();
    if (ncols == 0)
    {
        return;
    }
    std::vector<double> zeros_val(ncols, 0.0);
    highs_status_check(_highs.changeColsCost(0, ncols - 1, zeros_val.data()),
                       "set objective to zero",
                       LOGLOCATION);
}

void SolverHighs::set_obj(const double* obj, int first, int last)
{
    highs_status_check(_highs.changeColsCost(first, last, obj), "set objective", LOGLOCATION);
}

void SolverHighs::get_rows(int* mstart,
                           int* mclind,
                           double* dmatval,
                           int size,
                           int* nels,
                           int first,
                           int last) const
{
    HighsInt num_row = 0;
    HighsInt num_nz = 0;
    std::vector<double> lower(last - first + 1);
    std::vector<double> upper(last - first + 1);
    highs_status_check(_highs.getRows(first,
                                      last,
                                      num_row,
                                      lower.data(),
                                      upper.data(),
                                      num_nz,
                                      mstart,
                                      mclind,
                                      dmatval),
                       "get rows",
                       LOGLOCATION);
    mstart[num_row] = num_nz;
    *nels = num_nz;
}

void SolverHighs::get_row_type(char* qrtype, int first, int last) const
{
    const auto& lp = _highs.getLp();
    for (int i = first; i < last + 1; i++)
    {
        qrtype[i - first] = row_type_from_bounds(lp.row_lower_[i], lp.row_upper_[i]);
    }
}

void SolverHighs::get_rhs(double* rhs, int first, int last) const
{
    const auto& lp = _highs.getLp();
    for (int i = first; i < last + 1; i++)
    {
        switch (row_type_from_bounds(lp.row_lower_[i], lp.row_upper_[i]))
        {
        case 'E':
        case 'G':
            rhs[i - first] = lp.row_lower_[i];
            break;
        case 'L':
        case 'R':
            rhs[i - first] = lp.row_upper_[i];
            break;
        default:
            rhs[i - first] = 0.0;
        }
    }
}

void SolverHighs::get_rhs_range(double* range, int first, int last) const
{
    const auto& lp = _highs.getLp();
    for (int i = first; i < last + 1; i++)
    {
        switch (row_type_from_bounds(lp.row_lower_[i], lp.row_upper_[i]))
        {
        case 'R':
            range[i - first] = lp.row_upper_[i] - lp.row_lower_[i];
            break;
        case 'E':
            range[i - first] = 0.0;
            break;
        default:
            range[i - first] = kHighsInf;
        }
    }
}

void SolverHighs::get_cols(int* mstart,
                           int* mrwind,
                           double* dmatval,
                           int size,
                           int* nels,
                           int first,
                           int last) const
{
    HighsInt num_col = 0;
    HighsInt num_nz = 0;
    std::vector<double> costs(last - first + 1);
    std::vector<double> lower(last - first + 1);
    std::vector<double> upper(last - first + 1);
    highs_status_check(_highs.getCols(first,
                                      last,
                                      num_col,
                                      costs.data(),
                                      lower.data(),
                                      upper.data(),
                                      num_nz,
                                      mstart,
                                      mrwind,
                                      dmatval),
                       "get columns",
                       LOGLOCATION);
    mstart[num_col] = num_nz;
    *nels = num_nz;
}

void SolverHighs::get_col_type(char* coltype, int first, int last) const
{
    const auto& lp = _highs.getLp();
    for (int i = first; i < last + 1; i++)
    {
        bool is_integer = !lp.integrality_.empty()
                          && lp.integrality_[i] == HighsVarType::kInteger;
        if (is_integer)
        {
            if (lp.col_lower_[i] == 0 && lp.col_upper_[i] == 1)
            {
                coltype[i - first] = 'B';
            }
            else
            {
                coltype[i - first] = 'I';
            }
        }
        else
        {
            coltype[i - first] = 'C';
        }
    }
}

void SolverHighs::get_lb(double* lb, int first, int last) const
{
    const auto& colLower = _highs.getLp().col_lower_;
    for (int i = first; i < last + 1; i++)
    {
        lb[i - first] = colLower[i];
    }
}

void SolverHighs::get_ub(double* ub, int first, int last) const
{
    const auto& colUpper = _highs.getLp().col_upper_;
    for (int i = first; i < last + 1; i++)
    {
        ub[i - first] = colUpper[i];
    }
}

int SolverHighs::get_row_index(const std::string& name)
{
    HighsInt index = -1;
    if (_highs.getRowByName(name, index) != HighsStatus::kOk)
    {
        return -1;
    }
    return index;
}

int SolverHighs::get_col_index(const std::string& name)
{
    HighsInt index = -1;
    if (_highs.getColByName(name, index) != HighsStatus::kOk)
    {
        return -1;
    }
    return index;
}

std::vector<std::string> SolverHighs::get_row_names(int first, int last) const
{
    std::vector<std::string> names;
    names.reserve(1 + last - first);

    for (int i = first; i < last + 1; i++)
    {
        std::string name;
        _highs.getRowName(i, name);
        names.push_back(name);
    }
    return names;
}

std::vector<std::string> SolverHighs::get_row_names()
{
    return get_row_names(0, get_nrows() - 1);
}

std::vector<std::string> SolverHighs::get_col_names(int first, int last) const
{
    std::vector<std::string> names;
    names.reserve(1 + last - first);

    for (int i = first; i < last + 1; i++)
    {
        std::string name;
        _highs.getColName(i, name);
        names.push_back(name);
    }
    return names;
}

std::vector<std::string> SolverHighs::get_col_names()
{
    return get_col_names(0, get_ncols() - 1);
}

/*************************************************************************************************
------------------------------    Methods to modify problem
----------------------------------
*************************************************************************************************/

void SolverHighs::del_rows(int first, int last)
{
    highs_status_check(_highs.deleteRows(first, last), "delete rows", LOGLOCATION);
}

void SolverHighs::del_cols(int first, int last)
{
    highs_status_check(_highs.deleteCols(first, last), "delete columns", LOGLOCATION);
}

void SolverHighs::add_rows(int newrows,
                           int newnz,
                           const char* qrtype,
                           const double* rhs,
                           const double* range,
                           const int* mstart,
                           const int* mclind,
                           const double* dmatval,
                           const std::vector<std::string>& row_names)
{
    std::vector<double> rowLower(newrows);
    std::vector<double> rowUpper(newrows);
    for (int i(0); i < newrows; i++)
    {
        switch (qrtype[i])
        {
        case 'L':
            rowLower[i] = -kHighsInf;
            rowUpper[i] = rhs[i];
            break;
        case 'G':
            rowLower[i] = rhs[i];
            rowUpper[i] = kHighsInf;
            break;
        case 'E':
            rowLower[i] = rhs[i];
            rowUpper[i] = rhs[i];
            break;
        case 'R':
            if (range == nullptr)
            {
                throw GenericSolverException(LOGLOCATION + "ERROR : add rows, range row "
                                             + std::to_string(i) + " without range values.");
            }
            rowLower[i] = rhs[i] - range[i];
            rowUpper[i] = rhs[i];
            break;
        case 'N':
            rowLower[i] = -kHighsInf;
            rowUpper[i] = kHighsInf;
            break;
        default:
            std::stringstream buffer;
            buffer << LOGLOCATION << "ERROR : add rows, qrtype " << qrtype[i] << " of row " << i
                   << " to add unknown.";
            throw GenericSolverException(buffer.str());
        }
    }

    int nrowInit = get_nrows();
    highs_status_check(
      _highs
        .addRows(newrows, rowLower.data(), rowUpper.data(), newnz, mstart, mclind, dmatval),
      "add rows",
      LOGLOCATION);
    if (row_names.size() > 0)
    {
        int nrowFinal = get_nrows();
        for (int i = nrowInit; i < nrowFinal; i++)
        {
            chg_row_name(i, row_names[i - nrowInit]);
        }
    }
}

void SolverHighs::add_cols(int newcol,
                           int newnz,
                           const double* objx,
                           const int* mstart,
                           const int* mrwind,
                           const double* dmatval,
                           const double* bdl,
                           const double* bdu,
                           const std::vector<std::string>& col_names)
{
    int ncolInit = get_ncols();
    highs_status_check(_highs.addCols(newcol, objx, bdl, bdu, newnz, mstart, mrwind, dmatval),
                       "add columns",
                       LOGLOCATION);
    if (col_names.size() > 0)
    {
        int ncolFinal = get_ncols();
        for (int i = ncolInit; i < ncolFinal; i++)
        {
            chg_col_name(i, col_names[i - ncolInit]);
        }
    }
}

void SolverHighs::add_name(int type, const char* cnames, int indice)
{
    if (type == 1)
    {
        chg_row_name(indice, cnames);
    }
    else if (type == 2)
    {
        chg_col_name(indice, cnames);
    }
    else
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : add_name, unknown type "
                                     + std::to_string(type));
    }
}

void SolverHighs::add_names(int type, const std::vector<std::string>& cnames, int first, int end)
{
    for (int i = first; i < end + 1; i++)
    {
        add_name(type, cnames[i - first].c_str(), i);
    }
}

void SolverHighs::chg_obj(const std::vector<int>& mindex, const std::vector<double>& obj)
{
    assert(obj.size() == mindex.size());
    highs_status_check(
      _highs.changeColsCost(static_cast<HighsInt>(mindex.size()), mindex.data(), obj.data()),
      "change objective",
      LOGLOCATION);
}

void SolverHighs::chg_obj_direction(const bool minimize)
{
    highs_status_check(
      _highs.changeObjectiveSense(minimize ? ObjSense::kMinimize : ObjSense::kMaximize),
      "change objective direction",
      LOGLOCATION);
}

void SolverHighs::chg_bounds(const std::vector<int>& mindex,
                             const std::vector<char>& qbtype,
                             const std::vector<double>& bnd)
{
    assert(qbtype.size() == mindex.size());
    assert(bnd.size() == mindex.size());
    const auto& lp = _highs.getLp();
    for (int i(0); i < mindex.size(); i++)
    {
        double lower = lp.col_lower_[mindex[i]];
        double upper = lp.col_upper_[mindex[i]];
        if (qbtype[i] == 'L')
        {
            lower = bnd[i];
        }
        else if (qbtype[i] == 'U')
        {
            upper = bnd[i];
        }
        else if (qbtype[i] == 'B')
        {
            lower = bnd[i];
            upper = bnd[i];
        }
        else
        {
            throw InvalidBoundTypeException(qbtype[i], LOGLOCATION);
        }
        highs_status_check(_highs.changeColBounds(mindex[i], lower, upper),
                           "change bounds",
                           LOGLOCATION);
    }
}

void SolverHighs::chg_col_type(const std::vector<int>& mindex, const std::vector<char>& qctype)
{
    assert(qctype.size() == mindex.size());
    for (int i = 0; i < mindex.size(); i++)
    {
        switch (qctype[i])
        {
        case 'C':
            highs_status_check(_highs.changeColIntegrality(mindex[i], HighsVarType::kContinuous),
                               "change column type",
                               LOGLOCATION);
            break;
        case 'B':
            highs_status_check(_highs.changeColIntegrality(mindex[i], HighsVarType::kInteger),
                               "change column type",
                               LOGLOCATION);
            highs_status_check(_highs.changeColBounds(mindex[i], 0.0, 1.0),
                               "change binary bounds",
                               LOGLOCATION);
            break;
        case 'I':
            highs_status_check(_highs.changeColIntegrality(mindex[i], HighsVarType::kInteger),
                               "change column type",
                               LOGLOCATION);
            break;
        default:
            throw InvalidColTypeException(qctype[i], LOGLOCATION);
        }
    }
}

void SolverHighs::chg_rhs(int id_row, double val)
{
    const auto& lp = _highs.getLp();
    double lower = lp.row_lower_[id_row];
    double upper = lp.row_upper_[id_row];

    switch (row_type_from_bounds(lower, upper))
    {
    case 'E':
        lower = val;
        upper = val;
        break;
    case 'L':
        upper = val;
        break;
    case 'G':
        lower = val;
        break;
    case 'R':
        // Keep the range, shift the row
        lower = val - (upper - lower);
        upper = val;
        break;
    default:
        std::stringstream buffer;
        buffer << LOGLOCATION << "ERROR : unconstrained constraint " << id_row << " in chg_rhs.";
        throw GenericSolverException(buffer.str());
    }
    highs_status_check(_highs.changeRowBounds(id_row, lower, upper), "change rhs", LOGLOCATION);
}

void SolverHighs::chg_coef(int id_row, int id_col, double val)
{
    highs_status_check(_highs.changeCoeff(id_row, id_col, val),
                       "change matrix coefficient",
                       LOGLOCATION);
}

void SolverHighs::chg_coefs(const std::vector<int>& id_rows,
                            const std::vector<int>& id_cols,
                            const std::vector<double>& vals)
{
    for (size_t i = 0; i < id_rows.size(); i++)
    {
        chg_coef(id_rows[i], id_cols[i], vals[i]);
    }
}

void SolverHighs::chg_rhs_values(std::vector<int>& rhs_indices, std::vector<double>& rhs_values)
{
    for (int i = 0; i < rhs_indices.size(); ++i)
    {
        chg_rhs(rhs_indices[i], rhs_values[i]);
    }
}

void SolverHighs::chg_row_name(int id_row, const std::string& name)
{
    highs_status_check(_highs.passRowName(id_row, name), "change row name", LOGLOCATION);
}

void SolverHighs::chg_col_name(int id_col, const std::string& name)
{
    highs_status_check(_highs.passColName(id_col, name), "change column name", LOGLOCATION);
}

/*************************************************************************************************
-----------------------------    Methods to solve the problem
---------------------------------
*************************************************************************************************/
int SolverHighs::run_and_get_status()
{
    highs_status_check(_highs.run(), "solve problem", LOGLOCATION);

    int lp_status;
    HighsModelStatus model_status = _highs.getModelStatus();
    if (model_status == HighsModelStatus::kOptimal)
    {
        lp_status = OPTIMAL;
    }
    else if (model_status == HighsModelStatus::kInfeasible)
    {
        lp_status = INFEASIBLE;
    }
    else if (model_status == HighsModelStatus::kUnbounded)
    {
        lp_status = UNBOUNDED;
    }
    else if (model_status == HighsModelStatus::kUnboundedOrInfeasible)
    {
        lp_status = INForUNBOUND;
    }
    else
    {
        lp_status = UNKNOWN;
        std::cout << "Error : UNKNOWN HIGHS STATUS IS : " << _highs.modelStatusToString(model_status)
                  << std::endl;
    }
    return lp_status;
}

int SolverHighs::solve_lp()
{
    // Solve the continuous relaxation, as XPRSlpoptimize does on a MIP
    _highs.setOptionValue("solve_relaxation", true);
    int lp_status = run_and_get_status();
    _highs.setOptionValue("solve_relaxation", false);
    return lp_status;
}

int SolverHighs::solve_mip()
{
    return run_and_get_status();
}

/*************************************************************************************************
-------------------------    Methods to get solutions information
-----------------------------
*************************************************************************************************/
void SolverHighs::get_basis(int* rstatus, int* cstatus) const
{
    const auto& basis = _highs.getBasis();
    if (!basis.valid)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : get_basis, no valid basis.");
    }

    for (int i = 0; i < basis.col_status.size(); i++)
    {
        cstatus[i] = static_cast<int>(basis.col_status[i]);
    }
    for (int i = 0; i < basis.row_status.size(); i++)
    {
        rstatus[i] = static_cast<int>(basis.row_status[i]);
    }
}

double SolverHighs::get_mip_value() const
{
    return _highs.getInfo().objective_function_value;
}

double SolverHighs::get_lp_value() const
{
    return _highs.getInfo().objective_function_value;
}

int SolverHighs::get_splex_num_of_ite_last() const
{
    return _highs.getInfo().simplex_iteration_count;
}

void SolverHighs::get_lp_sol(double* primals, double* duals, double* reduced_costs) const
{
    const auto& solution = _highs.getSolution();

    if (primals != NULL)
    {
        std::copy(solution.col_value.cbegin(), solution.col_value.cend(), primals);
    }

    if (duals != NULL)
    {
        std::copy(solution.row_dual.cbegin(), solution.row_dual.cend(), duals);
    }

    if (reduced_costs != NULL)
    {
        std::copy(solution.col_dual.cbegin(), solution.col_dual.cend(), reduced_costs);
    }
}

void SolverHighs::get_mip_sol(double* primals)
{
    if (primals != NULL)
    {
        const auto& col_value = _highs.getSolution().col_value;
        std::copy(col_value.cbegin(), col_value.cend(), primals);
    }
}

/*************************************************************************************************
------------------------    Methods to set algorithm or logs levels
---------------------------
*************************************************************************************************/
void SolverHighs::set_output_log_level(int loglevel)
{
    _highs.setOptionValue("output_flag", loglevel > 1 && _fp);
}

void SolverHighs::set_algorithm(const std::string& algo)
{
    if (algo == "DUAL")
    {
        _highs.setOptionValue("solver", "simplex");
        _highs.setOptionValue("simplex_strategy", 1);
    }
    else if (algo == "BARRIER")
    {
        _highs.setOptionValue("solver", "ipm");
        _highs.setOptionValue("run_crossover", "on");
    }
    else if (algo == "BARRIER_WO_CROSSOVER")
    {
        _highs.setOptionValue("solver", "ipm");
        _highs.setOptionValue("run_crossover", "off");
    }
    else
    {
        throw InvalidSolverOptionException("set_algorithm : " + algo, LOGLOCATION);
    }
}

void SolverHighs::set_threads(int n_threads)
{
    _highs.setOptionValue("threads", n_threads);
}

void SolverHighs::set_optimality_gap(double gap)
{
    // Same meaning as XPRS_OPTIMALITYTOL: reduced cost tolerance
    highs_status_check(_highs.setOptionValue("dual_feasibility_tolerance", gap),
                       "set optimality gap",
                       LOGLOCATION);
}

void SolverHighs::set_simplex_iter(int iter)
{
    _highs.setOptionValue("ipm_iteration_limit", iter);
    _highs.setOptionValue("simplex_iteration_limit", iter);
}

/**
 * HiGHS default to write_prob_mps implementation
 * @param filename
 */
void SolverHighs::save_prob(const std::filesystem::path& filename)
{
    write_prob_mps(filename);
}

/**
 * HiGHS default to read_prob_mps implementation
 * @param filename
 */
void SolverHighs::restore_prob(const std::filesystem::path& filename)
{
    read_prob_mps(filename);
}

void SolverHighs::mark_indices_to_keep_presolve(int, int, int*, int*)
{
    throw NotImplementedFeatureSolverException(
      "mark_indices_to_keep_presolve is not supported for HIGHS solver");
}

void SolverHighs::presolve_only()
{
    throw NotImplementedFeatureSolverException("presolve_only is not supported for HIGHS solver");
}

void SolverHighs::get_presolve_map(int*, int*) const
{
    throw NotImplementedFeatureSolverException(
      "get_presolve_map is not supported for HIGHS solver");
}
