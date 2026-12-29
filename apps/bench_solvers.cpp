// Benchmarks the multisolver interface solvers on one LP read from an MPS file:
//   bench_solvers <file.mps> [eps=1e-6] [solvers=XPRESS,HIGHS,PDLP,PDLP_GPU]
// eps is passed to set_optimality_gap. Prints one row per solver, relative objective
// difference against the first solver of the list.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <sstream>
#include <string>
#include <vector>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

namespace
{
struct Result
{
    std::string solver;
    std::string status;
    double load_time = 0;
    double solve_time = 0;
    double objective = NAN;
    long iterations = 0;
};

std::vector<std::string> split(const std::string& s, char sep)
{
    std::vector<std::string> out;
    std::stringstream ss(s);
    for (std::string item; std::getline(ss, item, sep);)
    {
        out.push_back(item);
    }
    return out;
}

std::string status_str(int status)
{
    switch (status)
    {
    case SOLVER_STATUS::OPTIMAL:
        return "Optimal";
    case SOLVER_STATUS::INFEASIBLE:
        return "Infeasible";
    case SOLVER_STATUS::UNBOUNDED:
        return "Unbounded";
    case SOLVER_STATUS::INForUNBOUND:
        return "InfOrUnbound";
    default:
        return "Unknown";
    }
}

double seconds_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

Result run(const SolverFactory& factory, const std::string& name, const std::string& path,
           double eps)
{
    Result r{name, "Error"};
    try
    {
        auto solver = factory.create_solver(name, SOLVER_TYPE::CONTINUOUS);
        solver->set_output_log_level(0);
        solver->set_threads(1);
        solver->set_optimality_gap(eps);

        auto start = std::chrono::steady_clock::now();
        solver->read_prob_mps(path);
        r.load_time = seconds_since(start);

        start = std::chrono::steady_clock::now();
        const int status = solver->solve_lp();
        r.solve_time = seconds_since(start);

        r.status = status_str(status);
        r.iterations = solver->get_splex_num_of_ite_last();
        if (status == SOLVER_STATUS::OPTIMAL)
        {
            r.objective = solver->get_lp_value();
        }
    }
    catch (const std::exception& ex)
    {
        std::fprintf(stderr, "%s failed: %s\n", name.c_str(), ex.what());
    }
    return r;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: %s <file.mps> [eps=1e-6] [solvers=XPRESS,HIGHS,PDLP,PDLP_GPU]\n",
                     argv[0]);
        return 1;
    }
    const std::string path = argv[1];
    const double eps = argc > 2 ? std::stod(argv[2]) : 1e-6;
    const auto solvers = split(argc > 3 ? argv[3] : "XPRESS,HIGHS,PDLP,PDLP_GPU", ',');

    SolverFactory factory;
    std::vector<Result> results;
    for (const auto& name : solvers)
    {
        std::fprintf(stderr, "running %s ...\n", name.c_str());
        results.push_back(run(factory, name, path, eps));
    }

    const double reference = results.front().objective;
    std::printf("file: %s   eps: %g   (rel. diff vs %s)\n", path.c_str(), eps,
                results.front().solver.c_str());
    std::printf("%-14s %-14s %8s %9s %18s %10s %9s %9s %9s\n", "solver", "status", "load_s",
                "solve_s", "objective", "rel_diff", "iters", "pr_res", "du_res");
    for (const auto& r : results)
    {
        const double diff = std::abs(r.objective - reference) / std::max(1.0, std::abs(reference));
        std::printf("%-14s %-14s %8.2f %9.3f %18.10e %10.2e %9ld %9s %9s\n", r.solver.c_str(),
                    r.status.c_str(), r.load_time, r.solve_time, r.objective, diff, r.iterations,
                    "-", "-");
    }
    return 0;
}
