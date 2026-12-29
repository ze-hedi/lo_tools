// Python bindings of the multisolver interface: SolverFactory and SolverAbstract.
// Arrays are passed as Python lists (or anything convertible to a list), index ranges
// [first, last] are inclusive like in the C++ API.

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

namespace py = pybind11;

namespace
{
std::vector<char> to_chars(const std::string& s)
{
    return {s.begin(), s.end()};
}

// Adds columns from a column-wise sparse matrix (mstart has one entry per column)
void add_cols(SolverAbstract& solver,
              const std::vector<double>& obj,
              const std::vector<double>& lb,
              const std::vector<double>& ub,
              const std::vector<int>& mstart,
              const std::vector<int>& rows,
              const std::vector<double>& vals,
              const std::vector<std::string>& names)
{
    const auto n = static_cast<int>(obj.size());
    if (lb.size() != obj.size() || ub.size() != obj.size())
    {
        throw std::invalid_argument("obj, lb and ub must have the same size");
    }
    if (rows.size() != vals.size())
    {
        throw std::invalid_argument("rows and vals must have the same size");
    }
    const std::vector<int> start = mstart.empty() ? std::vector<int>(n, 0) : mstart;
    solver.add_cols(n,
                    static_cast<int>(vals.size()),
                    obj.data(),
                    start.data(),
                    rows.data(),
                    vals.data(),
                    lb.data(),
                    ub.data(),
                    names);
}

// Adds rows from a row-wise sparse matrix (CSR, mstart has one entry per row)
void add_rows(SolverAbstract& solver,
              const std::string& sense,
              const std::vector<double>& rhs,
              const std::vector<int>& mstart,
              const std::vector<int>& cols,
              const std::vector<double>& vals,
              const std::vector<std::string>& names,
              const std::vector<double>& range)
{
    const auto n = static_cast<int>(rhs.size());
    if (sense.size() != rhs.size() || mstart.size() != rhs.size())
    {
        throw std::invalid_argument("sense, rhs and mstart must have the same size");
    }
    if (cols.size() != vals.size())
    {
        throw std::invalid_argument("cols and vals must have the same size");
    }
    const auto qrtype = to_chars(sense);
    solver.add_rows(n,
                    static_cast<int>(vals.size()),
                    qrtype.data(),
                    rhs.data(),
                    range.empty() ? nullptr : range.data(),
                    mstart.data(),
                    cols.data(),
                    vals.data(),
                    names);
}

template<auto Getter>
std::vector<double> get_col_values(const SolverAbstract& solver)
{
    std::vector<double> v(solver.get_ncols());
    if (!v.empty())
    {
        (solver.*Getter)(v.data(), 0, static_cast<int>(v.size()) - 1);
    }
    return v;
}
} // namespace

PYBIND11_MODULE(lo_tools, m)
{
    m.doc() = "Python interface to the lo_tools multisolver interface";

    py::enum_<SOLVER_TYPE>(m, "SolverType")
      .value("INTEGER", SOLVER_TYPE::INTEGER)
      .value("CONTINUOUS", SOLVER_TYPE::CONTINUOUS);

    py::enum_<SOLVER_STATUS>(m, "SolverStatus")
      .value("OPTIMAL", SOLVER_STATUS::OPTIMAL)
      .value("INFEASIBLE", SOLVER_STATUS::INFEASIBLE)
      .value("UNBOUNDED", SOLVER_STATUS::UNBOUNDED)
      .value("INForUNBOUND", SOLVER_STATUS::INForUNBOUND)
      .value("UNKNOWN", SOLVER_STATUS::UNKNOWN);

    m.def("available_solvers",
          [] { return SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>()); },
          "Solvers usable on this machine (licence and device checked)");
    m.def("supported_solvers",
          &SolverLoader::GetSupportedSolvers,
          "Solvers compiled in, available or not");

    py::class_<SolverAbstract, std::shared_ptr<SolverAbstract>>(m, "Solver")
      .def_property_readonly("name", &SolverAbstract::get_solver_name)
      .def("clone",
           [](const SolverAbstract& s) { return std::shared_ptr<SolverAbstract>(s.clone()); })
      // IO
      .def("read_mps", &SolverAbstract::read_prob_mps, py::arg("path"))
      .def("read_lp", &SolverAbstract::read_prob_lp, py::arg("path"))
      .def("write_mps", &SolverAbstract::write_prob_mps, py::arg("path"))
      .def("write_lp", &SolverAbstract::write_prob_lp, py::arg("path"))
      // Sizes
      .def_property_readonly("ncols", &SolverAbstract::get_ncols)
      .def_property_readonly("nrows", &SolverAbstract::get_nrows)
      .def_property_readonly("nelems", &SolverAbstract::get_nelems)
      .def_property_readonly("n_integer_vars", &SolverAbstract::get_n_integer_vars)
      // Model building
      .def("add_cols",
           &add_cols,
           py::arg("obj"),
           py::arg("lb"),
           py::arg("ub"),
           py::arg("mstart") = std::vector<int>{},
           py::arg("rows") = std::vector<int>{},
           py::arg("vals") = std::vector<double>{},
           py::arg("names") = std::vector<std::string>{},
           "Adds columns; the matrix part (mstart, rows, vals) is column-wise and optional")
      .def("add_rows",
           &add_rows,
           py::arg("sense"),
           py::arg("rhs"),
           py::arg("mstart"),
           py::arg("cols"),
           py::arg("vals"),
           py::arg("names") = std::vector<std::string>{},
           py::arg("range") = std::vector<double>{},
           "Adds rows in CSR format; sense is a string of 'L', 'G', 'E', 'R' (one per row)")
      .def("del_rows", &SolverAbstract::del_rows, py::arg("first"), py::arg("last"))
      .def("del_cols", &SolverAbstract::del_cols, py::arg("first"), py::arg("last"))
      .def("chg_obj", &SolverAbstract::chg_obj, py::arg("indices"), py::arg("values"))
      .def("chg_obj_direction", &SolverAbstract::chg_obj_direction, py::arg("minimize"))
      .def(
        "chg_bounds",
        [](SolverAbstract& s,
           const std::vector<int>& indices,
           const std::string& types,
           const std::vector<double>& values)
        { s.chg_bounds(indices, to_chars(types), values); },
        py::arg("indices"),
        py::arg("types"),
        py::arg("values"),
        "types is a string of 'L', 'U', 'B' (one per index)")
      .def(
        "chg_col_type",
        [](SolverAbstract& s, const std::vector<int>& indices, const std::string& types)
        { s.chg_col_type(indices, to_chars(types)); },
        py::arg("indices"),
        py::arg("types"),
        "types is a string of 'C', 'I', 'B' (one per index)")
      .def("chg_rhs", &SolverAbstract::chg_rhs, py::arg("row"), py::arg("value"))
      .def("chg_coef", &SolverAbstract::chg_coef, py::arg("row"), py::arg("col"), py::arg("value"))
      .def("chg_coefs",
           &SolverAbstract::chg_coefs,
           py::arg("rows"),
           py::arg("cols"),
           py::arg("values"))
      // Model reading
      .def("get_obj", &get_col_values<&SolverAbstract::get_obj>)
      .def("get_lb", &get_col_values<&SolverAbstract::get_lb>)
      .def("get_ub", &get_col_values<&SolverAbstract::get_ub>)
      .def("get_row_names", py::overload_cast<>(&SolverAbstract::get_row_names))
      .def("get_col_names", py::overload_cast<>(&SolverAbstract::get_col_names))
      .def("get_row_index", &SolverAbstract::get_row_index, py::arg("name"))
      .def("get_col_index", &SolverAbstract::get_col_index, py::arg("name"))
      // Solve
      .def("solve_lp",
           [](SolverAbstract& s) { return static_cast<SOLVER_STATUS>(s.solve_lp()); })
      .def("solve_mip",
           [](SolverAbstract& s) { return static_cast<SOLVER_STATUS>(s.solve_mip()); })
      .def_property_readonly("lp_value", &SolverAbstract::get_lp_value)
      .def_property_readonly("mip_value", &SolverAbstract::get_mip_value)
      .def_property_readonly("simplex_iterations", &SolverAbstract::get_splex_num_of_ite_last)
      .def(
        "get_lp_sol",
        [](const SolverAbstract& s)
        {
            std::vector<double> primals(s.get_ncols()), duals(s.get_nrows()),
              reduced_costs(s.get_ncols());
            s.get_lp_sol(primals.data(), duals.data(), reduced_costs.data());
            return py::make_tuple(primals, duals, reduced_costs);
        },
        "Returns (primals, duals, reduced_costs)")
      .def("get_mip_sol",
           [](SolverAbstract& s)
           {
               std::vector<double> primals(s.get_ncols());
               s.get_mip_sol(primals.data());
               return primals;
           })
      // Parameters
      .def("set_output_log_level", &SolverAbstract::set_output_log_level, py::arg("level"))
      .def("set_algorithm", &SolverAbstract::set_algorithm, py::arg("algo"))
      .def("set_threads", &SolverAbstract::set_threads, py::arg("n"))
      .def("set_optimality_gap", &SolverAbstract::set_optimality_gap, py::arg("gap"))
      .def("set_simplex_iter", &SolverAbstract::set_simplex_iter, py::arg("iter"));

    py::class_<SolverFactory>(m, "SolverFactory")
      .def(py::init<>())
      .def(
        "create_solver",
        [](const SolverFactory& f, const std::string& name, SOLVER_TYPE type)
        { return f.create_solver(name, type); },
        py::arg("name"),
        py::arg("type") = SOLVER_TYPE::CONTINUOUS,
        "Creates a solver by key: XPRESS, CLP, CBC, COIN, HIGHS, PDLP, PDLP_GPU, POPSO");
}
