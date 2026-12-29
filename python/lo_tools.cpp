// Python bindings of the multisolver interface: the whole SolverAbstract and SolverFactory API.
// Methods keep their C++ names. Pointer arguments become numpy arrays (anything convertible is
// accepted), outputs are returned as numpy arrays, and the char arrays of row/column/bound types
// are strings with one character per entry. Index ranges [first, last] are inclusive like in C++.

#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

namespace py = pybind11;

namespace
{
using DoubleArray = py::array_t<double, py::array::c_style | py::array::forcecast>;
using IntArray = py::array_t<int, py::array::c_style | py::array::forcecast>;

std::vector<char> to_chars(const std::string& s)
{
    return {s.begin(), s.end()};
}

template<typename T>
const T* data_or_null(const py::array_t<T, py::array::c_style | py::array::forcecast>& a)
{
    return a.size() == 0 ? nullptr : a.data();
}

template<typename T>
std::vector<T> to_vector(const py::array_t<T, py::array::c_style | py::array::forcecast>& a)
{
    return {a.data(), a.data() + a.size()};
}

void check_size(py::ssize_t size, py::ssize_t expected, const char* what)
{
    if (size != expected)
    {
        throw std::invalid_argument(std::string(what) + ": expected " + std::to_string(expected)
                                    + " entries, got " + std::to_string(size));
    }
}

void check_range(int first, int last)
{
    if (last < first)
    {
        throw std::invalid_argument("last must be >= first");
    }
}

// Fills a [first, last] range of per-column or per-row doubles
template<void (SolverAbstract::*Getter)(double*, int, int) const>
py::array_t<double> get_range(const SolverAbstract& s, int first, int last)
{
    check_range(first, last);
    py::array_t<double> out(last - first + 1);
    (s.*Getter)(out.mutable_data(), first, last);
    return out;
}

template<void (SolverAbstract::*Getter)(char*, int, int) const>
std::string get_types(const SolverAbstract& s, int first, int last)
{
    check_range(first, last);
    std::string out(last - first + 1, '\0');
    (s.*Getter)(out.data(), first, last);
    return out;
}

// get_rows / get_cols: returns (mstart, indices, values) of the [first, last] slice
template<void (SolverAbstract::*Getter)(int*, int*, double*, int, int*, int, int) const>
py::tuple get_matrix(const SolverAbstract& s, int first, int last)
{
    check_range(first, last);
    const int size = s.get_nelems();
    py::array_t<int> mstart(last - first + 2);
    std::vector<int> indices(size);
    std::vector<double> values(size);
    int nels = 0;
    (s.*Getter)(mstart.mutable_data(), indices.data(), values.data(), size, &nels, first, last);
    indices.resize(nels);
    values.resize(nels);
    return py::make_tuple(mstart, py::array_t<int>(nels, indices.data()),
                          py::array_t<double>(nels, values.data()));
}
} // namespace

PYBIND11_MODULE(lo_tools, m)
{
    m.doc() = "Python interface to the lo_tools multisolver interface";

    // Exceptions, all derived from std::runtime_error in C++
    auto solver_error = py::register_exception<LogUtils::XpansionError<std::runtime_error>>(
      m, "SolverError", PyExc_RuntimeError);
    py::register_exception<InvalidStatusException>(m, "InvalidStatusError", solver_error);
    py::register_exception<InvalidRowSizeException>(m, "InvalidRowSizeError", solver_error);
    py::register_exception<InvalidColSizeException>(m, "InvalidColSizeError", solver_error);
    py::register_exception<InvalidBoundTypeException>(m, "InvalidBoundTypeError", solver_error);
    py::register_exception<InvalidColTypeException>(m, "InvalidColTypeError", solver_error);
    py::register_exception<InvalidSolverOptionException>(m, "InvalidSolverOptionError",
                                                         solver_error);
    py::register_exception<InvalidSolverForCopyException>(m, "InvalidSolverForCopyError",
                                                          solver_error);
    py::register_exception<InvalidSolverNameException>(m, "InvalidSolverNameError", solver_error);
    py::register_exception<GenericSolverException>(m, "GenericSolverError", PyExc_RuntimeError);
    py::register_exception<NotImplementedFeatureSolverException>(m, "NotImplementedFeatureError",
                                                                 PyExc_NotImplementedError);

    py::enum_<SOLVER_TYPE>(m, "SolverType")
      .value("INTEGER", SOLVER_TYPE::INTEGER)
      .value("CONTINUOUS", SOLVER_TYPE::CONTINUOUS);

    py::enum_<SOLVER_STATUS>(m, "SolverStatus")
      .value("OPTIMAL", SOLVER_STATUS::OPTIMAL)
      .value("INFEASIBLE", SOLVER_STATUS::INFEASIBLE)
      .value("UNBOUNDED", SOLVER_STATUS::UNBOUNDED)
      .value("INForUNBOUND", SOLVER_STATUS::INForUNBOUND)
      .value("UNKNOWN", SOLVER_STATUS::UNKNOWN);

    py::class_<SolverLogManager>(m, "SolverLogManager")
      .def(py::init<>())
      .def(py::init<const std::filesystem::path&>(), py::arg("log_file"))
      .def_readonly("log_file_path", &SolverLogManager::log_file_path);

    py::class_<SolverConfig>(m, "SolverConfig")
      .def(py::init<std::string>(), py::arg("name"))
      .def("Name", &SolverConfig::Name)
      .def("FileName", &SolverConfig::FileName, py::arg("problem_name"))
      .def("__eq__", [](const SolverConfig& c, const std::string& s) { return c == s; })
      .def("__repr__", [](const SolverConfig& c) { return "SolverConfig('" + c.Name() + "')"; });

    py::class_<SolverLoader>(m, "SolverLoader")
      .def_static("GetAvailableSolvers",
                  [] { return SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>()); })
      .def_static("GetSupportedSolvers", &SolverLoader::GetSupportedSolvers);

    py::class_<SolverAbstract, std::shared_ptr<SolverAbstract>>(m, "SolverAbstract")
      .def_readonly("SOLVER_STRING_STATUS", &SolverAbstract::SOLVER_STRING_STATUS)
      .def_readwrite("_name", &SolverAbstract::_name)
      .def("clone",
           [](const SolverAbstract& s) { return std::shared_ptr<SolverAbstract>(s.clone()); })
      .def("get_number_of_instances", &SolverAbstract::get_number_of_instances)
      .def("get_solver_name", &SolverAbstract::get_solver_name)
      .def("__eq__",
           [](const SolverAbstract& a, const SolverAbstract& b) { return a == b; },
           py::is_operator())
      .def_static("zero_status_check",
                  &SolverAbstract::zero_status_check,
                  py::arg("status"),
                  py::arg("action_failed"),
                  py::arg("log_location"))
      // Inner structures
      .def("init", &SolverAbstract::init)
      .def("free", &SolverAbstract::free)
      // Reading and writing problems
      .def("write_prob_mps", &SolverAbstract::write_prob_mps, py::arg("filename"))
      .def("write_prob_lp", &SolverAbstract::write_prob_lp, py::arg("filename"))
      .def("save_prob", &SolverAbstract::save_prob, py::arg("filename"))
      .def("write_basis", &SolverAbstract::write_basis, py::arg("filename"))
      .def("read_prob_mps", &SolverAbstract::read_prob_mps, py::arg("filename"))
      .def("read_prob_lp", &SolverAbstract::read_prob_lp, py::arg("filename"))
      .def("restore_prob", &SolverAbstract::restore_prob, py::arg("filename"))
      .def("read_basis", &SolverAbstract::read_basis, py::arg("filename"))
      .def(
        "set_basis",
        [](SolverAbstract& s, const IntArray& rstatus, const IntArray& cstatus)
        {
            auto r = to_vector(rstatus);
            auto c = to_vector(cstatus);
            s.set_basis(r, c);
        },
        py::arg("rstatus"),
        py::arg("cstatus"))
      // Problem information
      .def("get_ncols", &SolverAbstract::get_ncols)
      .def("get_nrows", &SolverAbstract::get_nrows)
      .def("get_nelems", &SolverAbstract::get_nelems)
      .def("get_n_integer_vars", &SolverAbstract::get_n_integer_vars)
      .def("get_obj",
           &get_range<&SolverAbstract::get_obj>,
           py::arg("first"),
           py::arg("last"))
      .def("set_obj_to_zero", &SolverAbstract::set_obj_to_zero)
      .def(
        "set_obj",
        [](SolverAbstract& s, const DoubleArray& obj, int first, int last)
        {
            check_range(first, last);
            check_size(obj.size(), last - first + 1, "obj");
            s.set_obj(obj.data(), first, last);
        },
        py::arg("obj"),
        py::arg("first"),
        py::arg("last"))
      .def("get_rows",
           &get_matrix<&SolverAbstract::get_rows>,
           py::arg("first"),
           py::arg("last"),
           "Returns (mstart, mclind, dmatval) of rows [first, last]")
      .def("get_row_type",
           &get_types<&SolverAbstract::get_row_type>,
           py::arg("first"),
           py::arg("last"))
      .def("get_rhs",
           &get_range<&SolverAbstract::get_rhs>,
           py::arg("first"),
           py::arg("last"))
      .def("get_rhs_range",
           &get_range<&SolverAbstract::get_rhs_range>,
           py::arg("first"),
           py::arg("last"))
      .def("get_cols",
           &get_matrix<&SolverAbstract::get_cols>,
           py::arg("first"),
           py::arg("last"),
           "Returns (mstart, mrwind, dmatval) of columns [first, last]")
      .def("get_col_type",
           &get_types<&SolverAbstract::get_col_type>,
           py::arg("first"),
           py::arg("last"))
      .def("get_lb", &get_range<&SolverAbstract::get_lb>, py::arg("first"), py::arg("last"))
      .def("get_ub", &get_range<&SolverAbstract::get_ub>, py::arg("first"), py::arg("last"))
      .def("get_row_index", &SolverAbstract::get_row_index, py::arg("name"))
      .def("get_col_index", &SolverAbstract::get_col_index, py::arg("name"))
      .def("get_row_names",
           py::overload_cast<int, int>(&SolverAbstract::get_row_names, py::const_),
           py::arg("first"),
           py::arg("last"))
      .def("get_row_names", py::overload_cast<>(&SolverAbstract::get_row_names))
      .def("get_col_names",
           py::overload_cast<int, int>(&SolverAbstract::get_col_names, py::const_),
           py::arg("first"),
           py::arg("last"))
      .def("get_col_names", py::overload_cast<>(&SolverAbstract::get_col_names))
      // Modifying the problem
      .def("del_rows", &SolverAbstract::del_rows, py::arg("first"), py::arg("last"))
      .def("del_cols", &SolverAbstract::del_cols, py::arg("first"), py::arg("last"))
      .def(
        "add_rows",
        [](SolverAbstract& s,
           int newrows,
           int newnz,
           const std::string& qrtype,
           const DoubleArray& rhs,
           const DoubleArray& range,
           const IntArray& mstart,
           const IntArray& mclind,
           const DoubleArray& dmatval,
           const std::vector<std::string>& row_names)
        {
            check_size(static_cast<py::ssize_t>(qrtype.size()), newrows, "qrtype");
            check_size(rhs.size(), newrows, "rhs");
            if (range.size() != 0)
            {
                check_size(range.size(), newrows, "range");
            }
            if (mstart.size() != newrows && mstart.size() != newrows + 1)
            {
                throw std::invalid_argument("mstart: expected newrows or newrows + 1 entries");
            }
            check_size(mclind.size(), newnz, "mclind");
            check_size(dmatval.size(), newnz, "dmatval");
            const auto types = to_chars(qrtype);
            s.add_rows(newrows,
                       newnz,
                       types.data(),
                       rhs.data(),
                       data_or_null(range),
                       mstart.data(),
                       data_or_null(mclind),
                       data_or_null(dmatval),
                       row_names);
        },
        py::arg("newrows"),
        py::arg("newnz"),
        py::arg("qrtype"),
        py::arg("rhs"),
        py::arg("range"),
        py::arg("mstart"),
        py::arg("mclind"),
        py::arg("dmatval"),
        py::arg("row_names") = std::vector<std::string>{},
        "Adds rows in CSR format; qrtype is a string of 'L', 'G', 'E', 'R', 'N'; range may be "
        "empty")
      .def(
        "add_cols",
        [](SolverAbstract& s,
           int newcol,
           int newnz,
           const DoubleArray& objx,
           const IntArray& mstart,
           const IntArray& mrwind,
           const DoubleArray& dmatval,
           const DoubleArray& bdl,
           const DoubleArray& bdu,
           const std::vector<std::string>& col_names)
        {
            check_size(objx.size(), newcol, "objx");
            check_size(bdl.size(), newcol, "bdl");
            check_size(bdu.size(), newcol, "bdu");
            if (mstart.size() != newcol && mstart.size() != newcol + 1)
            {
                throw std::invalid_argument("mstart: expected newcol or newcol + 1 entries");
            }
            check_size(mrwind.size(), newnz, "mrwind");
            check_size(dmatval.size(), newnz, "dmatval");
            s.add_cols(newcol,
                       newnz,
                       objx.data(),
                       mstart.data(),
                       data_or_null(mrwind),
                       data_or_null(dmatval),
                       bdl.data(),
                       bdu.data(),
                       col_names);
        },
        py::arg("newcol"),
        py::arg("newnz"),
        py::arg("objx"),
        py::arg("mstart"),
        py::arg("mrwind"),
        py::arg("dmatval"),
        py::arg("bdl"),
        py::arg("bdu"),
        py::arg("col_names") = std::vector<std::string>{},
        "Adds columns in CSC format")
      .def(
        "add_name",
        [](SolverAbstract& s, int type, const std::string& name, int indice)
        { s.add_name(type, name.c_str(), indice); },
        py::arg("type"),
        py::arg("name"),
        py::arg("indice"),
        "type: 1 for a row, 2 for a column")
      .def("add_names",
           &SolverAbstract::add_names,
           py::arg("type"),
           py::arg("cnames"),
           py::arg("first"),
           py::arg("end"))
      .def("chg_obj", &SolverAbstract::chg_obj, py::arg("mindex"), py::arg("obj"))
      .def("chg_obj_direction", &SolverAbstract::chg_obj_direction, py::arg("minimize"))
      .def(
        "chg_bounds",
        [](SolverAbstract& s,
           const std::vector<int>& mindex,
           const std::string& qbtype,
           const std::vector<double>& bnd) { s.chg_bounds(mindex, to_chars(qbtype), bnd); },
        py::arg("mindex"),
        py::arg("qbtype"),
        py::arg("bnd"),
        "qbtype is a string of 'L', 'U', 'B' (one per index)")
      .def(
        "chg_col_type",
        [](SolverAbstract& s, const std::vector<int>& mindex, const std::string& qctype)
        { s.chg_col_type(mindex, to_chars(qctype)); },
        py::arg("mindex"),
        py::arg("qctype"),
        "qctype is a string of 'C', 'I', 'B' (one per index)")
      .def("chg_rhs", &SolverAbstract::chg_rhs, py::arg("id_row"), py::arg("val"))
      .def(
        "chg_rhs_values",
        [](SolverAbstract& s, std::vector<int> id_rows, std::vector<double> vals)
        { s.chg_rhs_values(id_rows, vals); },
        py::arg("id_rows"),
        py::arg("vals"))
      .def("chg_coef",
           &SolverAbstract::chg_coef,
           py::arg("id_row"),
           py::arg("id_col"),
           py::arg("val"))
      .def("chg_coefs",
           &SolverAbstract::chg_coefs,
           py::arg("id_rows"),
           py::arg("id_cols"),
           py::arg("vals"))
      .def("chg_row_name", &SolverAbstract::chg_row_name, py::arg("id_row"), py::arg("name"))
      .def("chg_col_name", &SolverAbstract::chg_col_name, py::arg("id_col"), py::arg("name"))
      // Solving
      .def("solve_lp",
           [](SolverAbstract& s) { return static_cast<SOLVER_STATUS>(s.solve_lp()); })
      .def("solve_mip",
           [](SolverAbstract& s) { return static_cast<SOLVER_STATUS>(s.solve_mip()); })
      // Solution information
      .def(
        "get_basis",
        [](const SolverAbstract& s)
        {
            py::array_t<int> rstatus(s.get_nrows()), cstatus(s.get_ncols());
            s.get_basis(rstatus.mutable_data(), cstatus.mutable_data());
            return py::make_tuple(rstatus, cstatus);
        },
        "Returns (rstatus, cstatus)")
      .def("get_mip_value", &SolverAbstract::get_mip_value)
      .def("get_lp_value", &SolverAbstract::get_lp_value)
      .def("get_splex_num_of_ite_last", &SolverAbstract::get_splex_num_of_ite_last)
      .def(
        "get_lp_sol",
        [](const SolverAbstract& s)
        {
            py::array_t<double> primals(s.get_ncols()), duals(s.get_nrows()),
              reduced_costs(s.get_ncols());
            s.get_lp_sol(primals.mutable_data(), duals.mutable_data(),
                         reduced_costs.mutable_data());
            return py::make_tuple(primals, duals, reduced_costs);
        },
        "Returns (primals, duals, reduced_costs)")
      .def("get_mip_sol",
           [](SolverAbstract& s)
           {
               py::array_t<double> primals(s.get_ncols());
               s.get_mip_sol(primals.mutable_data());
               return primals;
           })
      // Options
      .def("set_output_log_level", &SolverAbstract::set_output_log_level, py::arg("loglevel"))
      .def("set_algorithm", &SolverAbstract::set_algorithm, py::arg("algo"))
      .def("set_threads", &SolverAbstract::set_threads, py::arg("n_threads"))
      .def("set_optimality_gap", &SolverAbstract::set_optimality_gap, py::arg("gap"))
      .def("set_simplex_iter", &SolverAbstract::set_simplex_iter, py::arg("iter"))
      // Presolve
      .def(
        "mark_indices_to_keep_presolve",
        [](SolverAbstract& s, const IntArray& rowind, const IntArray& colind)
        {
            auto r = to_vector(rowind);
            auto c = to_vector(colind);
            s.mark_indices_to_keep_presolve(static_cast<int>(r.size()),
                                            static_cast<int>(c.size()),
                                            r.data(),
                                            c.data());
        },
        py::arg("rowind"),
        py::arg("colind"))
      .def("presolve_only", &SolverAbstract::presolve_only)
      .def(
        "get_presolve_map",
        [](const SolverAbstract& s)
        {
            py::array_t<int> rowmap(s.get_nrows()), colmap(s.get_ncols());
            s.get_presolve_map(rowmap.mutable_data(), colmap.mutable_data());
            return py::make_tuple(rowmap, colmap);
        },
        "Returns (rowmap, colmap) of the presolved problem");

    py::class_<SolverFactory>(m, "SolverFactory")
      .def(py::init<>())
      .def("create_solver",
           py::overload_cast<const std::string&>(&SolverFactory::create_solver, py::const_),
           py::arg("solver_name"))
      .def("create_solver",
           py::overload_cast<const std::string&, const SolverLogManager&>(
             &SolverFactory::create_solver, py::const_),
           py::arg("solver_name"),
           py::arg("log_manager"))
      .def("create_solver",
           py::overload_cast<const std::string&, SOLVER_TYPE>(&SolverFactory::create_solver,
                                                              py::const_),
           py::arg("solver_name"),
           py::arg("solver_type"))
      .def("create_solver",
           py::overload_cast<const std::string&, SOLVER_TYPE, const SolverLogManager&>(
             &SolverFactory::create_solver, py::const_),
           py::arg("solver_name"),
           py::arg("solver_type"),
           py::arg("log_manager"))
      .def("create_solver",
           py::overload_cast<const SolverConfig&>(&SolverFactory::create_solver, py::const_),
           py::arg("solver_config"))
      .def("create_solver",
           py::overload_cast<const SolverConfig&, SOLVER_TYPE>(&SolverFactory::create_solver,
                                                               py::const_),
           py::arg("solver_config"),
           py::arg("solver_type"))
      .def("create_solver",
           py::overload_cast<const SolverConfig&, const SolverLogManager&>(
             &SolverFactory::create_solver, py::const_),
           py::arg("solver_config"),
           py::arg("log_manager"))
      .def("create_solver",
           py::overload_cast<const SolverConfig&, SOLVER_TYPE, const SolverLogManager&>(
             &SolverFactory::create_solver, py::const_),
           py::arg("solver_config"),
           py::arg("solver_type"),
           py::arg("log_manager"))
      .def_static("copy_solver", &SolverFactory::copy_solver, py::arg("to_copy"))
      .def("get_solvers_list", &SolverFactory::get_solvers_list)
      .def("is_xpress_available", &SolverFactory::is_xpress_available);
}
