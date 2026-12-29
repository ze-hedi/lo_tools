// Solves a small LP (Xpress by default, or the solver given as first argument) through the multisolver interface:
//   max  3x + 2y
//   s.t. x +  y <= 4
//        x + 3y <= 6
//        0 <= x <= 3, y >= 0
// Expected optimum: x = 3, y = 1, objective = 11.

#include <iostream>
#include <string>
#include <vector>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

int main(int argc, char** argv)
{
    const std::string solver_name = argc > 1 ? argv[1] : "XPRESS";
    SolverFactory factory;
    std::shared_ptr<SolverAbstract> solver;
    try
    {
        solver = factory.create_solver(solver_name, SOLVER_TYPE::CONTINUOUS);
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
    solver->set_output_log_level(0);

    // Columns (Xpress minimizes by default: negate the objective)
    std::vector<double> obj{-3.0, -2.0};
    std::vector<double> lb{0.0, 0.0};
    std::vector<double> ub{3.0, 1e20};
    std::vector<int> col_start{0, 0};
    solver->add_cols(2, 0, obj.data(), col_start.data(), nullptr, nullptr, lb.data(), ub.data(),
                     {"x", "y"});

    // Rows in CSR format
    std::vector<char> sense{'L', 'L'};
    std::vector<double> rhs{4.0, 6.0};
    std::vector<int> row_start{0, 2};
    std::vector<int> cols{0, 1, 0, 1};
    std::vector<double> vals{1.0, 1.0, 1.0, 3.0};
    solver->add_rows(2, 4, sense.data(), rhs.data(), nullptr, row_start.data(), cols.data(),
                     vals.data(), {"c1", "c2"});

    int status = solver->solve_lp();
    if (status != SOLVER_STATUS::OPTIMAL)
    {
        std::cerr << "Solve failed, status = " << status << '\n';
        return 1;
    }

    std::vector<double> primals(2), duals(2), reduced_costs(2);
    solver->get_lp_sol(primals.data(), duals.data(), reduced_costs.data());

    std::cout << "solver = " << solver->get_solver_name() << '\n'
              << "objective = " << -solver->get_lp_value() << '\n'
              << "x = " << primals[0] << '\n'
              << "y = " << primals[1] << '\n';
    return 0;
}
