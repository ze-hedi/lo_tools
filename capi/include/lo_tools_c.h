/*
 * C interface of the lo_tools multisolver interface: the whole SolverAbstract and SolverFactory
 * API behind opaque handles, for foreign function interfaces (the Java binding uses it).
 *
 * Conventions:
 * - every function returns an lo_error code, LO_OK on success; no C++ exception crosses the ABI,
 *   lo_last_error() gives the message of the last failure of the calling thread;
 * - results are written to the out parameters, which are left untouched on failure;
 * - index ranges [first, last] are inclusive, as in C++;
 * - row/column/bound types are char arrays with one character per entry (not '\0' terminated);
 * - lists of names go in as (const char* const* names, int count) and come out as lo_strings,
 *   single strings come out as char* to release with lo_string_free;
 * - optional pointers (range, dmatval, the outputs of get_lp_sol...) may be NULL as in C++.
 */
#ifndef LO_TOOLS_C_H
#define LO_TOOLS_C_H

#if defined(LO_TOOLS_C_BUILD)
#define LO_API __attribute__((visibility("default")))
#else
#define LO_API
#endif

#ifdef __cplusplus
extern "C"
{
#endif

typedef enum
{
    LO_OK = 0,
    LO_ERR_INVALID_STATUS = 1,
    LO_ERR_INVALID_ROW_SIZE = 2,
    LO_ERR_INVALID_COL_SIZE = 3,
    LO_ERR_INVALID_BOUND_TYPE = 4,
    LO_ERR_INVALID_COL_TYPE = 5,
    LO_ERR_INVALID_SOLVER_OPTION = 6,
    LO_ERR_INVALID_SOLVER_FOR_COPY = 7,
    LO_ERR_INVALID_SOLVER_NAME = 8,
    LO_ERR_SOLVER = 9, /* any other XpansionError */
    LO_ERR_GENERIC_SOLVER = 10,
    LO_ERR_NOT_IMPLEMENTED = 11,
    LO_ERR_INVALID_ARGUMENT = 12, /* a NULL handle or an invalid argument */
    LO_ERR_RUNTIME = 13,          /* any other std::exception */
    LO_ERR_UNKNOWN = 14
} lo_error;

/* Same values as SOLVER_TYPE and SOLVER_STATUS; LO_DEFAULT_TYPE calls the overload without type */
enum
{
    LO_INTEGER = 0,
    LO_CONTINUOUS = 1,
    LO_DEFAULT_TYPE = -1
};
enum
{
    LO_OPTIMAL = 0,
    LO_INFEASIBLE = 1,
    LO_UNBOUNDED = 2,
    LO_INF_OR_UNBOUND = 3,
    LO_UNKNOWN = 4
};

typedef struct lo_solver lo_solver;
typedef struct lo_factory lo_factory;
typedef struct lo_config lo_config;
typedef struct lo_strings lo_strings;

LO_API const char* lo_last_error(void);

/* Strings returned by the library */
LO_API void lo_string_free(char* s);
LO_API int lo_strings_size(const lo_strings* l);
LO_API const char* lo_strings_get(const lo_strings* l, int i);
LO_API void lo_strings_free(lo_strings* l);

/* SolverLoader */
LO_API int lo_available_solvers(lo_strings** out);
LO_API int lo_supported_solvers(lo_strings** out);

/* SolverConfig */
LO_API int lo_config_new(const char* name, lo_config** out);
LO_API void lo_config_free(lo_config* c);
LO_API int lo_config_name(const lo_config* c, char** out);
LO_API int lo_config_file_name(lo_config* c, const char* problem_name, char** out);
LO_API int lo_config_equals(const lo_config* c, const char* name, int* out);

/* SolverFactory; log_file NULL calls the overloads without SolverLogManager */
LO_API int lo_factory_new(lo_factory** out);
LO_API void lo_factory_free(lo_factory* f);
LO_API int lo_factory_solvers_list(const lo_factory* f, lo_strings** out);
LO_API int lo_factory_is_xpress_available(const lo_factory* f, int* out);
LO_API int lo_factory_create_solver(const lo_factory* f,
                             const char* name,
                             int solver_type,
                             const char* log_file,
                             lo_solver** out);
LO_API int lo_factory_create_solver_from_config(const lo_factory* f,
                                         const lo_config* config,
                                         int solver_type,
                                         const char* log_file,
                                         lo_solver** out);
LO_API int lo_copy_solver(const lo_solver* s, lo_solver** out);

/* SolverAbstract: lifetime and identity */
LO_API void lo_solver_free(lo_solver* s);
LO_API int lo_solver_clone(const lo_solver* s, lo_solver** out);
LO_API int lo_solver_equals(const lo_solver* a, const lo_solver* b, int* out);
LO_API int lo_solver_get_number_of_instances(lo_solver* s, int* out);
LO_API int lo_solver_get_solver_name(const lo_solver* s, char** out);
LO_API int lo_solver_get_problem_name(const lo_solver* s, char** out);
LO_API int lo_solver_set_problem_name(lo_solver* s, const char* name);
LO_API int lo_zero_status_check(int status, const char* action_failed, const char* log_location);

/* Inner structures */
LO_API int lo_solver_init(lo_solver* s);
LO_API int lo_solver_free_problem(lo_solver* s); /* SolverAbstract::free */

/* Reading and writing */
LO_API int lo_solver_write_prob_mps(lo_solver* s, const char* filename);
LO_API int lo_solver_write_prob_lp(lo_solver* s, const char* filename);
LO_API int lo_solver_save_prob(lo_solver* s, const char* filename);
LO_API int lo_solver_write_basis(lo_solver* s, const char* filename);
LO_API int lo_solver_read_prob_mps(lo_solver* s, const char* filename);
LO_API int lo_solver_read_prob_lp(lo_solver* s, const char* filename);
LO_API int lo_solver_restore_prob(lo_solver* s, const char* filename);
LO_API int lo_solver_read_basis(lo_solver* s, const char* filename);
LO_API int lo_solver_set_basis(lo_solver* s, int* rstatus, int nrows, int* cstatus, int ncols);

/* Reading the model */
LO_API int lo_solver_get_ncols(const lo_solver* s, int* out);
LO_API int lo_solver_get_nrows(const lo_solver* s, int* out);
LO_API int lo_solver_get_nelems(const lo_solver* s, int* out);
LO_API int lo_solver_get_n_integer_vars(const lo_solver* s, int* out);
LO_API int lo_solver_get_obj(const lo_solver* s, double* obj, int first, int last);
LO_API int lo_solver_get_rows(const lo_solver* s,
                       int* mstart,
                       int* mclind,
                       double* dmatval,
                       int size,
                       int* nels,
                       int first,
                       int last);
LO_API int lo_solver_get_row_type(const lo_solver* s, char* qrtype, int first, int last);
LO_API int lo_solver_get_rhs(const lo_solver* s, double* rhs, int first, int last);
LO_API int lo_solver_get_rhs_range(const lo_solver* s, double* range, int first, int last);
LO_API int lo_solver_get_cols(const lo_solver* s,
                       int* mstart,
                       int* mrwind,
                       double* dmatval,
                       int size,
                       int* nels,
                       int first,
                       int last);
LO_API int lo_solver_get_col_type(const lo_solver* s, char* coltype, int first, int last);
LO_API int lo_solver_get_lb(const lo_solver* s, double* lb, int first, int last);
LO_API int lo_solver_get_ub(const lo_solver* s, double* ub, int first, int last);
LO_API int lo_solver_get_row_index(lo_solver* s, const char* name, int* out);
LO_API int lo_solver_get_col_index(lo_solver* s, const char* name, int* out);
LO_API int lo_solver_get_row_names(lo_solver* s, lo_strings** out);
LO_API int lo_solver_get_row_names_range(const lo_solver* s, int first, int last, lo_strings** out);
LO_API int lo_solver_get_col_names(lo_solver* s, lo_strings** out);
LO_API int lo_solver_get_col_names_range(const lo_solver* s, int first, int last, lo_strings** out);

/* Modifying the model */
LO_API int lo_solver_set_obj_to_zero(lo_solver* s);
LO_API int lo_solver_set_obj(lo_solver* s, const double* obj, int first, int last);
LO_API int lo_solver_del_rows(lo_solver* s, int first, int last);
LO_API int lo_solver_del_cols(lo_solver* s, int first, int last);
LO_API int lo_solver_add_rows(lo_solver* s,
                       int newrows,
                       int newnz,
                       const char* qrtype,
                       const double* rhs,
                       const double* range,
                       const int* mstart,
                       const int* mclind,
                       const double* dmatval,
                       const char* const* row_names,
                       int n_names);
LO_API int lo_solver_add_cols(lo_solver* s,
                       int newcol,
                       int newnz,
                       const double* objx,
                       const int* mstart,
                       const int* mrwind,
                       const double* dmatval,
                       const double* bdl,
                       const double* bdu,
                       const char* const* col_names,
                       int n_names);
LO_API int lo_solver_add_name(lo_solver* s, int type, const char* name, int indice);
LO_API int lo_solver_add_names(lo_solver* s,
                        int type,
                        const char* const* names,
                        int n_names,
                        int first,
                        int end);
LO_API int lo_solver_chg_obj(lo_solver* s, const int* mindex, const double* obj, int n);
LO_API int lo_solver_chg_obj_direction(lo_solver* s, int minimize);
LO_API int lo_solver_chg_bounds(lo_solver* s,
                         const int* mindex,
                         const char* qbtype,
                         const double* bnd,
                         int n);
LO_API int lo_solver_chg_col_type(lo_solver* s, const int* mindex, const char* qctype, int n);
LO_API int lo_solver_chg_rhs(lo_solver* s, int id_row, double val);
LO_API int lo_solver_chg_rhs_values(lo_solver* s, const int* id_rows, const double* vals, int n);
LO_API int lo_solver_chg_coef(lo_solver* s, int id_row, int id_col, double val);
LO_API int lo_solver_chg_coefs(lo_solver* s,
                        const int* id_rows,
                        const int* id_cols,
                        const double* vals,
                        int n);
LO_API int lo_solver_chg_row_name(lo_solver* s, int id_row, const char* name);
LO_API int lo_solver_chg_col_name(lo_solver* s, int id_col, const char* name);

/* Solving and solutions */
LO_API int lo_solver_solve_lp(lo_solver* s, int* status);
LO_API int lo_solver_solve_mip(lo_solver* s, int* status);
LO_API int lo_solver_get_basis(const lo_solver* s, int* rstatus, int* cstatus);
LO_API int lo_solver_get_mip_value(const lo_solver* s, double* out);
LO_API int lo_solver_get_lp_value(const lo_solver* s, double* out);
LO_API int lo_solver_get_splex_num_of_ite_last(const lo_solver* s, int* out);
LO_API int lo_solver_get_lp_sol(const lo_solver* s, double* primals, double* duals, double* reduced_costs);
LO_API int lo_solver_get_mip_sol(lo_solver* s, double* primals);

/* Options */
LO_API int lo_solver_set_output_log_level(lo_solver* s, int loglevel);
LO_API int lo_solver_set_algorithm(lo_solver* s, const char* algo);
LO_API int lo_solver_set_threads(lo_solver* s, int n_threads);
LO_API int lo_solver_set_optimality_gap(lo_solver* s, double gap);
LO_API int lo_solver_set_simplex_iter(lo_solver* s, int iter);

/* Presolve */
LO_API int lo_solver_mark_indices_to_keep_presolve(lo_solver* s,
                                            int nrows,
                                            int ncols,
                                            int* rowind,
                                            int* colind);
LO_API int lo_solver_presolve_only(lo_solver* s);
LO_API int lo_solver_get_presolve_map(const lo_solver* s, int* rowmap, int* colmap);

#ifdef __cplusplus
}
#endif

#endif /* LO_TOOLS_C_H */
