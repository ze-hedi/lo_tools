#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "antares-xpansion/multisolver_interface/SolverFactory.h"

/**
 * What each solver of the multisolver interface supports, so that one
 * parameterized test runs on all of them.
 */
struct SolverTraits
{
    std::string name;
    double tol = 1e-6;                 // accuracy of objective, primals and duals (relative above 1)
    bool mip = true;                   // solve_mip works
    bool basis = true;                 // get_basis after an LP solve
    bool warm_start = true;            // set_basis / read_basis shortens the next solve
    bool iteration_limit = true;       // set_simplex_iter stops the solve
    bool highs_model = true;           // HiGHS stores the model (all but XPRESS)
    bool log_to_file = true;           // writes its log to the SolverLogManager file
    std::vector<std::string> algorithms;
};

const SolverTraits& traits_of(const std::string& solver_name);

// Solvers compiled in: the parameters of the solver tests, which skip an unavailable one
std::vector<std::string> supported_solvers();
// Solvers available on this machine (XPRESS needs its library and a license)
bool is_available(const std::string& solver_name);

std::string solver_param_name(const testing::TestParamInfo<std::string>& info);

std::filesystem::path data_file(const std::string& name);

// Fresh directory under the system temp directory, removed by the destructor
class TempDir
{
public:
    TempDir();
    ~TempDir();
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    std::filesystem::path operator/(const std::string& name) const
    {
        return path_ / name;
    }

    const std::filesystem::path& path() const
    {
        return path_;
    }

private:
    std::filesystem::path path_;
};

/*
 * The models of tests/data, built through the interface.
 *
 * small_lp: min 2x + 3y + z
 *           c1: x + y + z >= 6
 *           c2: x - y      = 1
 *           c3: 2 <= y + z <= 8   (R row, rhs 8, range 6)
 *           0 <= x <= 10, 0 <= y <= 5, z >= 1
 *           optimum 7 at (1, 0, 5), duals (1, 1, 0), reduced costs (0, 3, 0)
 */
namespace small_lp
{
inline constexpr double optimum = 7.0;
inline const std::vector<double> primals{1.0, 0.0, 5.0};
inline const std::vector<double> duals{1.0, 1.0, 0.0};
inline const std::vector<double> reduced_costs{0.0, 3.0, 0.0};
void build(SolverAbstract& solver);
} // namespace small_lp

/*
 * knapsack: min -8a - 11b - 6c - 4d
 *           cap: 5a + 7b + 4c + 3d <= 14, a, b, c, d binary
 *           MIP optimum -21 at (0, 1, 1, 1), LP relaxation -22 at (1, 1, 0.5, 0)
 */
namespace knapsack
{
inline constexpr double mip_optimum = -21.0;
inline constexpr double lp_optimum = -22.0;
inline const std::vector<double> mip_primals{0.0, 1.0, 1.0, 1.0};
inline const std::vector<double> lp_primals{1.0, 1.0, 0.5, 0.0};
// continuous = true leaves a, b, c, d continuous in [0, 1]
void build(SolverAbstract& solver, bool continuous = false);
} // namespace knapsack

/*
 * Transportation problem with n sources and n sinks: supply i = n + i, demand
 * j = n + (n - 1) / 2 (total supply = total demand), cost (i, j) = 1 + (3i + 7j) mod 11.
 * Large enough that presolve does not solve it.
 */
void build_transportation(SolverAbstract& solver, int n);

// x >= 0, y >= 0, x + y <= -1
void build_infeasible(SolverAbstract& solver);

// min -x  s.t.  x - y <= 1, x, y >= 0
void build_unbounded(SolverAbstract& solver);

// All coefficients of the rows, as a dense matrix (row-major)
std::vector<std::vector<double>> dense_rows(const SolverAbstract& solver);

// Base fixture of the parameterized solver tests: a fresh solver named by the parameter,
// the test is skipped if that solver is not available
class SolverTest: public testing::TestWithParam<std::string>
{
protected:
    void SetUp() override;

    const SolverTraits& traits() const
    {
        return traits_of(GetParam());
    }

    std::shared_ptr<SolverAbstract> make_solver() const;

    // Tolerance on a value close to expected
    double tol(double expected) const
    {
        return traits().tol * std::max(1.0, std::abs(expected));
    }

    SolverFactory factory_;
    std::shared_ptr<SolverAbstract> solver_;
};
