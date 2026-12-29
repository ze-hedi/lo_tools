// C interface of the multisolver interface, see include/lo_tools_c.h
#include "lo_tools_c.h"

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

struct lo_solver
{
    std::shared_ptr<SolverAbstract> solver;
};

struct lo_factory
{
    SolverFactory factory;
};

struct lo_config
{
    SolverConfig config;
};

struct lo_strings
{
    std::vector<std::string> items;
};

namespace
{
thread_local std::string last_error;

struct InvalidArgument: std::invalid_argument
{
    using std::invalid_argument::invalid_argument;
};

int fail(lo_error code, const char* message)
{
    last_error = message;
    return code;
}

// Runs f, turning every exception into an error code; derived classes are caught first
template<typename F>
int guard(F&& f)
{
    try
    {
        f();
        return LO_OK;
    }
    catch (const InvalidStatusException& e)
    {
        return fail(LO_ERR_INVALID_STATUS, e.what());
    }
    catch (const InvalidRowSizeException& e)
    {
        return fail(LO_ERR_INVALID_ROW_SIZE, e.what());
    }
    catch (const InvalidColSizeException& e)
    {
        return fail(LO_ERR_INVALID_COL_SIZE, e.what());
    }
    catch (const InvalidBoundTypeException& e)
    {
        return fail(LO_ERR_INVALID_BOUND_TYPE, e.what());
    }
    catch (const InvalidColTypeException& e)
    {
        return fail(LO_ERR_INVALID_COL_TYPE, e.what());
    }
    catch (const InvalidSolverOptionException& e)
    {
        return fail(LO_ERR_INVALID_SOLVER_OPTION, e.what());
    }
    catch (const InvalidSolverForCopyException& e)
    {
        return fail(LO_ERR_INVALID_SOLVER_FOR_COPY, e.what());
    }
    catch (const InvalidSolverNameException& e)
    {
        return fail(LO_ERR_INVALID_SOLVER_NAME, e.what());
    }
    catch (const LogUtils::XpansionError<std::runtime_error>& e)
    {
        return fail(LO_ERR_SOLVER, e.what());
    }
    catch (const GenericSolverException& e)
    {
        return fail(LO_ERR_GENERIC_SOLVER, e.what());
    }
    catch (const NotImplementedFeatureSolverException& e)
    {
        return fail(LO_ERR_NOT_IMPLEMENTED, e.what());
    }
    catch (const std::invalid_argument& e)
    {
        return fail(LO_ERR_INVALID_ARGUMENT, e.what());
    }
    catch (const std::exception& e)
    {
        return fail(LO_ERR_RUNTIME, e.what());
    }
    catch (...)
    {
        return fail(LO_ERR_UNKNOWN, "unknown C++ exception");
    }
}

template<typename T>
T& checked(T* p, const char* what)
{
    if (p == nullptr)
    {
        throw InvalidArgument(std::string(what) + " is NULL");
    }
    return *p;
}

// Strings are used as pointers
const char* checked(const char* p, const char* what)
{
    return &checked<const char>(p, what);
}

#define SOLVER(s) (*checked(s, "solver").solver)

void check_count(int n, const char* what)
{
    if (n < 0)
    {
        throw InvalidArgument(std::string(what) + " must be >= 0");
    }
}

char* copy_string(const std::string& s)
{
    auto* out = static_cast<char*>(std::malloc(s.size() + 1));
    std::memcpy(out, s.c_str(), s.size() + 1);
    return out;
}

std::vector<std::string> to_strings(const char* const* names, int n)
{
    check_count(n, "the number of names");
    if (n > 0 && names == nullptr)
    {
        throw InvalidArgument("names is NULL");
    }
    std::vector<std::string> out;
    out.reserve(n);
    for (int i = 0; i < n; ++i)
    {
        out.emplace_back(names[i] ? names[i] : "");
    }
    return out;
}

template<typename T>
std::vector<T> to_vector(const T* p, int n, const char* what)
{
    check_count(n, what);
    if (n == 0)
    {
        return {};
    }
    if (p == nullptr)
    {
        throw InvalidArgument(std::string(what) + " is NULL");
    }
    return {p, p + n};
}

void set_strings(lo_strings** out, std::vector<std::string> items)
{
    checked(out, "out");
    *out = new lo_strings{std::move(items)};
}

std::shared_ptr<SolverAbstract> create(const lo_factory* f,
                                       const auto& key,
                                       int solver_type,
                                       const char* log_file)
{
    const auto& factory = checked(f, "factory").factory;
    const bool typed = solver_type != LO_DEFAULT_TYPE;
    if (typed && solver_type != LO_INTEGER && solver_type != LO_CONTINUOUS)
    {
        throw InvalidArgument("invalid solver type " + std::to_string(solver_type));
    }
    const auto type = static_cast<SOLVER_TYPE>(solver_type);
    if (log_file == nullptr)
    {
        return typed ? factory.create_solver(key, type) : factory.create_solver(key);
    }
    const SolverLogManager log_manager(log_file);
    return typed ? factory.create_solver(key, type, log_manager)
                 : factory.create_solver(key, log_manager);
}

void set_solver(lo_solver** out, std::shared_ptr<SolverAbstract> solver)
{
    checked(out, "out");
    *out = new lo_solver{std::move(solver)};
}
} // namespace

extern "C"
{
const char* lo_last_error(void)
{
    return last_error.c_str();
}

void lo_string_free(char* s)
{
    std::free(s);
}

int lo_strings_size(const lo_strings* l)
{
    return l == nullptr ? 0 : static_cast<int>(l->items.size());
}

const char* lo_strings_get(const lo_strings* l, int i)
{
    if (l == nullptr || i < 0 || i >= static_cast<int>(l->items.size()))
    {
        return nullptr;
    }
    return l->items[i].c_str();
}

void lo_strings_free(lo_strings* l)
{
    delete l;
}

int lo_available_solvers(lo_strings** out)
{
    return guard(
      [&]
      { set_strings(out, SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>())); });
}

int lo_supported_solvers(lo_strings** out)
{
    return guard([&] { set_strings(out, SolverLoader::GetSupportedSolvers()); });
}

int lo_config_new(const char* name, lo_config** out)
{
    return guard(
      [&]
      {
          checked(out, "out");
          *out = new lo_config{SolverConfig(checked(name, "name"))};
      });
}

void lo_config_free(lo_config* c)
{
    delete c;
}

int lo_config_name(const lo_config* c, char** out)
{
    return guard([&] { checked(out, "out") = copy_string(checked(c, "config").config.Name()); });
}

int lo_config_file_name(lo_config* c, const char* problem_name, char** out)
{
    return guard(
      [&]
      {
          checked(out, "out") = copy_string(
            checked(c, "config").config.FileName(checked(problem_name, "problem_name")).string());
      });
}

int lo_config_equals(const lo_config* c, const char* name, int* out)
{
    return guard([&]
                 { checked(out, "out") = checked(c, "config").config == checked(name, "name"); });
}

int lo_factory_new(lo_factory** out)
{
    return guard(
      [&]
      {
          checked(out, "out");
          *out = new lo_factory{};
      });
}

void lo_factory_free(lo_factory* f)
{
    delete f;
}

int lo_factory_solvers_list(const lo_factory* f, lo_strings** out)
{
    return guard([&] { set_strings(out, checked(f, "factory").factory.get_solvers_list()); });
}

int lo_factory_is_xpress_available(const lo_factory* f, int* out)
{
    return guard([&]
                 { checked(out, "out") = checked(f, "factory").factory.is_xpress_available(); });
}

int lo_factory_create_solver(const lo_factory* f,
                             const char* name,
                             int solver_type,
                             const char* log_file,
                             lo_solver** out)
{
    return guard(
      [&]
      {
          const std::string key = checked(name, "name");
          set_solver(out, create(f, key, solver_type, log_file));
      });
}

int lo_factory_create_solver_from_config(const lo_factory* f,
                                         const lo_config* config,
                                         int solver_type,
                                         const char* log_file,
                                         lo_solver** out)
{
    return guard(
      [&]
      { set_solver(out, create(f, checked(config, "config").config, solver_type, log_file)); });
}

int lo_copy_solver(const lo_solver* s, lo_solver** out)
{
    return guard([&] { set_solver(out, SolverFactory::copy_solver(SOLVER(s))); });
}

void lo_solver_free(lo_solver* s)
{
    delete s;
}

int lo_solver_clone(const lo_solver* s, lo_solver** out)
{
    return guard([&] { set_solver(out, std::shared_ptr<SolverAbstract>(SOLVER(s).clone())); });
}

int lo_solver_equals(const lo_solver* a, const lo_solver* b, int* out)
{
    return guard([&] { checked(out, "out") = SOLVER(a) == SOLVER(b); });
}

int lo_solver_get_number_of_instances(lo_solver* s, int* out)
{
    return guard([&] { checked(out, "out") = SOLVER(s).get_number_of_instances(); });
}

int lo_solver_get_solver_name(const lo_solver* s, char** out)
{
    return guard([&] { checked(out, "out") = copy_string(SOLVER(s).get_solver_name()); });
}

int lo_solver_get_problem_name(const lo_solver* s, char** out)
{
    return guard([&] { checked(out, "out") = copy_string(SOLVER(s)._name); });
}

int lo_solver_set_problem_name(lo_solver* s, const char* name)
{
    return guard([&] { SOLVER(s)._name = checked(name, "name"); });
}

int lo_zero_status_check(int status, const char* action_failed, const char* log_location)
{
    return guard(
      [&]
      {
          SolverAbstract::zero_status_check(status,
                                            checked(action_failed, "action_failed"),
                                            checked(log_location, "log_location"));
      });
}

int lo_solver_init(lo_solver* s)
{
    return guard([&] { SOLVER(s).init(); });
}

int lo_solver_free_problem(lo_solver* s)
{
    return guard([&] { SOLVER(s).free(); });
}

#define LO_PATH_METHOD(method)                                            \
    int lo_solver_##method(lo_solver* s, const char* filename)            \
    {                                                                     \
        return guard([&] { SOLVER(s).method(checked(filename, "filename")); }); \
    }

LO_PATH_METHOD(write_prob_mps)
LO_PATH_METHOD(write_prob_lp)
LO_PATH_METHOD(save_prob)
LO_PATH_METHOD(write_basis)
LO_PATH_METHOD(read_prob_mps)
LO_PATH_METHOD(read_prob_lp)
LO_PATH_METHOD(restore_prob)
LO_PATH_METHOD(read_basis)

int lo_solver_set_basis(lo_solver* s, int* rstatus, int nrows, int* cstatus, int ncols)
{
    return guard(
      [&]
      {
          check_count(nrows, "nrows");
          check_count(ncols, "ncols");
          SOLVER(s).set_basis({rstatus, static_cast<size_t>(nrows)},
                              {cstatus, static_cast<size_t>(ncols)});
      });
}

#define LO_INT_GETTER(method)                                                \
    int lo_solver_##method(const lo_solver* s, int* out)                     \
    {                                                                        \
        return guard([&] { checked(out, "out") = SOLVER(s).method(); });     \
    }

LO_INT_GETTER(get_ncols)
LO_INT_GETTER(get_nrows)
LO_INT_GETTER(get_nelems)
LO_INT_GETTER(get_n_integer_vars)
LO_INT_GETTER(get_splex_num_of_ite_last)

#define LO_RANGE_GETTER(method, T)                                                    \
    int lo_solver_##method(const lo_solver* s, T* out, int first, int last)          \
    {                                                                                 \
        return guard([&] { SOLVER(s).method(&checked(out, "out"), first, last); });    \
    }

LO_RANGE_GETTER(get_obj, double)
LO_RANGE_GETTER(get_row_type, char)
LO_RANGE_GETTER(get_rhs, double)
LO_RANGE_GETTER(get_rhs_range, double)
LO_RANGE_GETTER(get_col_type, char)
LO_RANGE_GETTER(get_lb, double)
LO_RANGE_GETTER(get_ub, double)

int lo_solver_get_rows(const lo_solver* s,
                       int* mstart,
                       int* mclind,
                       double* dmatval,
                       int size,
                       int* nels,
                       int first,
                       int last)
{
    return guard([&]
                 { SOLVER(s).get_rows(mstart, mclind, dmatval, size, nels, first, last); });
}

int lo_solver_get_cols(const lo_solver* s,
                       int* mstart,
                       int* mrwind,
                       double* dmatval,
                       int size,
                       int* nels,
                       int first,
                       int last)
{
    return guard([&]
                 { SOLVER(s).get_cols(mstart, mrwind, dmatval, size, nels, first, last); });
}

int lo_solver_get_row_index(lo_solver* s, const char* name, int* out)
{
    return guard([&] { checked(out, "out") = SOLVER(s).get_row_index(checked(name, "name")); });
}

int lo_solver_get_col_index(lo_solver* s, const char* name, int* out)
{
    return guard([&] { checked(out, "out") = SOLVER(s).get_col_index(checked(name, "name")); });
}

int lo_solver_get_row_names(lo_solver* s, lo_strings** out)
{
    return guard([&] { set_strings(out, SOLVER(s).get_row_names()); });
}

int lo_solver_get_row_names_range(const lo_solver* s, int first, int last, lo_strings** out)
{
    return guard([&] { set_strings(out, SOLVER(s).get_row_names(first, last)); });
}

int lo_solver_get_col_names(lo_solver* s, lo_strings** out)
{
    return guard([&] { set_strings(out, SOLVER(s).get_col_names()); });
}

int lo_solver_get_col_names_range(const lo_solver* s, int first, int last, lo_strings** out)
{
    return guard([&] { set_strings(out, SOLVER(s).get_col_names(first, last)); });
}

int lo_solver_set_obj_to_zero(lo_solver* s)
{
    return guard([&] { SOLVER(s).set_obj_to_zero(); });
}

int lo_solver_set_obj(lo_solver* s, const double* obj, int first, int last)
{
    return guard([&] { SOLVER(s).set_obj(&checked(obj, "obj"), first, last); });
}

int lo_solver_del_rows(lo_solver* s, int first, int last)
{
    return guard([&] { SOLVER(s).del_rows(first, last); });
}

int lo_solver_del_cols(lo_solver* s, int first, int last)
{
    return guard([&] { SOLVER(s).del_cols(first, last); });
}

int lo_solver_add_rows(lo_solver* s,
                       int newrows,
                       int newnz,
                       const char* qrtype,
                       const double* rhs,
                       const double* range,
                       const int* mstart,
                       const int* mclind,
                       const double* dmatval,
                       const char* const* row_names,
                       int n_names)
{
    return guard(
      [&]
      {
          SOLVER(s).add_rows(newrows,
                             newnz,
                             qrtype,
                             rhs,
                             range,
                             mstart,
                             mclind,
                             dmatval,
                             to_strings(row_names, n_names));
      });
}

int lo_solver_add_cols(lo_solver* s,
                       int newcol,
                       int newnz,
                       const double* objx,
                       const int* mstart,
                       const int* mrwind,
                       const double* dmatval,
                       const double* bdl,
                       const double* bdu,
                       const char* const* col_names,
                       int n_names)
{
    return guard(
      [&]
      {
          SOLVER(s).add_cols(newcol,
                             newnz,
                             objx,
                             mstart,
                             mrwind,
                             dmatval,
                             bdl,
                             bdu,
                             to_strings(col_names, n_names));
      });
}

int lo_solver_add_name(lo_solver* s, int type, const char* name, int indice)
{
    return guard([&] { SOLVER(s).add_name(type, checked(name, "name"), indice); });
}

int lo_solver_add_names(lo_solver* s,
                        int type,
                        const char* const* names,
                        int n_names,
                        int first,
                        int end)
{
    return guard([&] { SOLVER(s).add_names(type, to_strings(names, n_names), first, end); });
}

int lo_solver_chg_obj(lo_solver* s, const int* mindex, const double* obj, int n)
{
    return guard([&]
                 { SOLVER(s).chg_obj(to_vector(mindex, n, "mindex"), to_vector(obj, n, "obj")); });
}

int lo_solver_chg_obj_direction(lo_solver* s, int minimize)
{
    return guard([&] { SOLVER(s).chg_obj_direction(minimize != 0); });
}

int lo_solver_chg_bounds(lo_solver* s,
                         const int* mindex,
                         const char* qbtype,
                         const double* bnd,
                         int n)
{
    return guard(
      [&]
      {
          SOLVER(s).chg_bounds(to_vector(mindex, n, "mindex"),
                               to_vector(qbtype, n, "qbtype"),
                               to_vector(bnd, n, "bnd"));
      });
}

int lo_solver_chg_col_type(lo_solver* s, const int* mindex, const char* qctype, int n)
{
    return guard(
      [&]
      {
          SOLVER(s).chg_col_type(to_vector(mindex, n, "mindex"), to_vector(qctype, n, "qctype"));
      });
}

int lo_solver_chg_rhs(lo_solver* s, int id_row, double val)
{
    return guard([&] { SOLVER(s).chg_rhs(id_row, val); });
}

int lo_solver_chg_rhs_values(lo_solver* s, const int* id_rows, const double* vals, int n)
{
    return guard(
      [&]
      {
          auto rows = to_vector(id_rows, n, "id_rows");
          auto values = to_vector(vals, n, "vals");
          SOLVER(s).chg_rhs_values(rows, values);
      });
}

int lo_solver_chg_coef(lo_solver* s, int id_row, int id_col, double val)
{
    return guard([&] { SOLVER(s).chg_coef(id_row, id_col, val); });
}

int lo_solver_chg_coefs(lo_solver* s,
                        const int* id_rows,
                        const int* id_cols,
                        const double* vals,
                        int n)
{
    return guard(
      [&]
      {
          SOLVER(s).chg_coefs(to_vector(id_rows, n, "id_rows"),
                              to_vector(id_cols, n, "id_cols"),
                              to_vector(vals, n, "vals"));
      });
}

int lo_solver_chg_row_name(lo_solver* s, int id_row, const char* name)
{
    return guard([&] { SOLVER(s).chg_row_name(id_row, checked(name, "name")); });
}

int lo_solver_chg_col_name(lo_solver* s, int id_col, const char* name)
{
    return guard([&] { SOLVER(s).chg_col_name(id_col, checked(name, "name")); });
}

int lo_solver_solve_lp(lo_solver* s, int* status)
{
    return guard([&] { checked(status, "status") = SOLVER(s).solve_lp(); });
}

int lo_solver_solve_mip(lo_solver* s, int* status)
{
    return guard([&] { checked(status, "status") = SOLVER(s).solve_mip(); });
}

int lo_solver_get_basis(const lo_solver* s, int* rstatus, int* cstatus)
{
    return guard([&] { SOLVER(s).get_basis(rstatus, cstatus); });
}

int lo_solver_get_mip_value(const lo_solver* s, double* out)
{
    return guard([&] { checked(out, "out") = SOLVER(s).get_mip_value(); });
}

int lo_solver_get_lp_value(const lo_solver* s, double* out)
{
    return guard([&] { checked(out, "out") = SOLVER(s).get_lp_value(); });
}

int lo_solver_get_lp_sol(const lo_solver* s, double* primals, double* duals, double* reduced_costs)
{
    return guard([&] { SOLVER(s).get_lp_sol(primals, duals, reduced_costs); });
}

int lo_solver_get_mip_sol(lo_solver* s, double* primals)
{
    return guard([&] { SOLVER(s).get_mip_sol(primals); });
}

int lo_solver_set_output_log_level(lo_solver* s, int loglevel)
{
    return guard([&] { SOLVER(s).set_output_log_level(loglevel); });
}

int lo_solver_set_algorithm(lo_solver* s, const char* algo)
{
    return guard([&] { SOLVER(s).set_algorithm(checked(algo, "algo")); });
}

int lo_solver_set_threads(lo_solver* s, int n_threads)
{
    return guard([&] { SOLVER(s).set_threads(n_threads); });
}

int lo_solver_set_optimality_gap(lo_solver* s, double gap)
{
    return guard([&] { SOLVER(s).set_optimality_gap(gap); });
}

int lo_solver_set_simplex_iter(lo_solver* s, int iter)
{
    return guard([&] { SOLVER(s).set_simplex_iter(iter); });
}

int lo_solver_mark_indices_to_keep_presolve(lo_solver* s,
                                            int nrows,
                                            int ncols,
                                            int* rowind,
                                            int* colind)
{
    return guard([&] { SOLVER(s).mark_indices_to_keep_presolve(nrows, ncols, rowind, colind); });
}

int lo_solver_presolve_only(lo_solver* s)
{
    return guard([&] { SOLVER(s).presolve_only(); });
}

int lo_solver_get_presolve_map(const lo_solver* s, int* rowmap, int* colmap)
{
    return guard([&] { SOLVER(s).get_presolve_map(rowmap, colmap); });
}
}
