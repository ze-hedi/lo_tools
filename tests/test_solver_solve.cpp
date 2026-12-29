// Solving through SolverAbstract and reading the results, on every available solver
#include <algorithm>

#include "solver_test_common.h"

namespace
{
// Basis status of a basic variable or row: the same value for HiGHS and Xpress
// (SolverPopso maps popso's statuses to the HiGHS ones)
constexpr int BASIC = 1;

// tol relative above 1
void expect_near_all(const std::vector<double>& actual,
                     const std::vector<double>& expected,
                     double tol,
                     const std::string& what)
{
    ASSERT_EQ(actual.size(), expected.size()) << what;
    for (size_t i = 0; i < expected.size(); i++)
    {
        EXPECT_NEAR(actual[i], expected[i], tol * std::max(1.0, std::abs(expected[i])))
          << what << "[" << i << "]";
    }
}
} // namespace

class SolverSolveTest: public SolverTest
{
protected:
    std::vector<double> primals() const
    {
        std::vector<double> x(solver_->get_ncols());
        solver_->get_lp_sol(x.data(), nullptr, nullptr);
        return x;
    }
};

TEST_P(SolverSolveTest, SolveLpGivesObjectivePrimalsDualsAndReducedCosts)
{
    small_lp::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);

    EXPECT_NEAR(solver_->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
    std::vector<double> x(3);
    std::vector<double> duals(3);
    std::vector<double> reduced_costs(3);
    solver_->get_lp_sol(x.data(), duals.data(), reduced_costs.data());
    expect_near_all(x, small_lp::primals, traits().tol, "primals");
    expect_near_all(duals, small_lp::duals, traits().tol, "duals");
    expect_near_all(reduced_costs, small_lp::reduced_costs, traits().tol, "reduced costs");
    EXPECT_GE(solver_->get_splex_num_of_ite_last(), 0);
}

TEST_P(SolverSolveTest, GetLpSolAcceptsNullArrays)
{
    small_lp::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NO_THROW(solver_->get_lp_sol(nullptr, nullptr, nullptr));
    std::vector<double> duals(3);
    solver_->get_lp_sol(nullptr, duals.data(), nullptr);
    expect_near_all(duals, small_lp::duals, traits().tol, "duals");
}

TEST_P(SolverSolveTest, Maximize)
{
    small_lp::build(*solver_);
    solver_->chg_obj_direction(false);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    // max 2x + 3y + z: y = 5, z = 3, x = 6
    EXPECT_NEAR(solver_->get_lp_value(), 30.0, tol(30.0));
    expect_near_all(primals(), {6.0, 5.0, 3.0}, traits().tol, "primals");

    solver_->chg_obj_direction(true);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
}

TEST_P(SolverSolveTest, ResolveAfterChangingTheModel)
{
    small_lp::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);

    // c1: x + y + z >= 10 -> the range row c3 becomes active: y = 1, z = 7, x = 2
    solver_->chg_rhs(0, 10.0);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), 14.0, tol(14.0));
    expect_near_all(primals(), {2.0, 1.0, 7.0}, traits().tol, "primals");

    // z fixed to 2: y = 1.5 (c1), x = 2.5
    solver_->chg_bounds({2}, {'B'}, {2.0});
    solver_->chg_rhs(0, 6.0);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), 2 * 2.5 + 3 * 1.5 + 2.0, tol(2 * 2.5 + 3 * 1.5 + 2.0));

    // A new cut y <= 1 makes the model infeasible: c1 needs 2y + 3 >= 6
    const char type = 'L';
    const double rhs = 1.0;
    const std::vector<int> start{0, 1};
    const int col = 1;
    const double val = 1.0;
    solver_->add_rows(1, 1, &type, &rhs, nullptr, start.data(), &col, &val, {"cut"});
    const int status = solver_->solve_lp();
    EXPECT_TRUE(status == INFEASIBLE || status == INForUNBOUND || status == UNKNOWN)
      << solver_->SOLVER_STRING_STATUS[status];

    solver_->del_rows(3, 3);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), 2 * 2.5 + 3 * 1.5 + 2.0, tol(2 * 2.5 + 3 * 1.5 + 2.0));
}

TEST_P(SolverSolveTest, SolveLpOfAMipSolvesTheRelaxation)
{
    knapsack::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), knapsack::lp_optimum, tol(knapsack::lp_optimum));
    expect_near_all(primals(), knapsack::lp_primals, traits().tol, "primals");
}

TEST_P(SolverSolveTest, SolveMip)
{
    knapsack::build(*solver_);
    if (!traits().mip)
    {
        EXPECT_THROW(solver_->solve_mip(), NotImplementedFeatureSolverException);
        EXPECT_THROW(solver_->get_mip_value(), NotImplementedFeatureSolverException);
        std::vector<double> x(4);
        EXPECT_THROW(solver_->get_mip_sol(x.data()), NotImplementedFeatureSolverException);
        return;
    }
    ASSERT_EQ(solver_->solve_mip(), OPTIMAL);
    EXPECT_NEAR(solver_->get_mip_value(), knapsack::mip_optimum, 1e-6);
    std::vector<double> x(4);
    solver_->get_mip_sol(x.data());
    expect_near_all(x, knapsack::mip_primals, 1e-6, "primals");
    EXPECT_NO_THROW(solver_->get_mip_sol(nullptr));
}

TEST_P(SolverSolveTest, MipAfterChangingColumnTypes)
{
    if (!traits().mip)
    {
        GTEST_SKIP() << GetParam() << " solves no MIP";
    }
    knapsack::build(*solver_, true);
    ASSERT_EQ(solver_->solve_mip(), OPTIMAL);
    EXPECT_NEAR(solver_->get_mip_value(), knapsack::lp_optimum, 1e-6);

    solver_->chg_col_type({0, 1, 2, 3}, {'B', 'B', 'B', 'B'});
    ASSERT_EQ(solver_->solve_mip(), OPTIMAL);
    EXPECT_NEAR(solver_->get_mip_value(), knapsack::mip_optimum, 1e-6);

    solver_->chg_col_type({2}, {'C'});
    ASSERT_EQ(solver_->solve_mip(), OPTIMAL);
    // a, b at 1 and c = 0.5
    EXPECT_NEAR(solver_->get_mip_value(), knapsack::lp_optimum, 1e-6);
}

TEST_P(SolverSolveTest, Infeasible)
{
    build_infeasible(*solver_);
    const int status = solver_->solve_lp();
    EXPECT_TRUE(status == INFEASIBLE || status == INForUNBOUND)
      << solver_->SOLVER_STRING_STATUS[status];
}

TEST_P(SolverSolveTest, Unbounded)
{
    build_unbounded(*solver_);
    const int status = solver_->solve_lp();
    EXPECT_TRUE(status == UNBOUNDED || status == INForUNBOUND)
      << solver_->SOLVER_STRING_STATUS[status];
}

TEST_P(SolverSolveTest, BasisOfAnOptimalLp)
{
    small_lp::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    std::vector<int> rstatus(3, -1);
    std::vector<int> cstatus(3, -1);
    if (!traits().basis)
    {
        EXPECT_ANY_THROW(solver_->get_basis(rstatus.data(), cstatus.data()));
        return;
    }
    solver_->get_basis(rstatus.data(), cstatus.data());
    // x and z basic, y at its lower bound; the slack of c3 is basic, c1 and c2 are active
    EXPECT_EQ(cstatus[0], BASIC);
    EXPECT_NE(cstatus[1], BASIC);
    EXPECT_EQ(cstatus[2], BASIC);
    EXPECT_NE(rstatus[0], BASIC);
    EXPECT_NE(rstatus[1], BASIC);
    EXPECT_EQ(rstatus[2], BASIC);
}

TEST_P(SolverSolveTest, SetBasisWarmStartsTheNextSolve)
{
    build_transportation(*solver_, 12);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    const double optimum = solver_->get_lp_value();
    if (!traits().basis)
    {
        GTEST_SKIP() << GetParam() << " gives no basis";
    }
    std::vector<int> rstatus(solver_->get_nrows());
    std::vector<int> cstatus(solver_->get_ncols());
    solver_->get_basis(rstatus.data(), cstatus.data());

    auto other = make_solver();
    other->set_output_log_level(0);
    build_transportation(*other, 12);
    other->set_basis(rstatus, cstatus);
    ASSERT_EQ(other->solve_lp(), OPTIMAL);
    EXPECT_NEAR(other->get_lp_value(), optimum, tol(optimum));
    if (traits().warm_start)
    {
        EXPECT_EQ(other->get_splex_num_of_ite_last(), 0);
    }
}

TEST_P(SolverSolveTest, AllSolversAgreeOnTheTransportationProblem)
{
    auto highs = factory_.create_solver("HIGHS", SOLVER_TYPE::CONTINUOUS);
    highs->set_output_log_level(0);
    build_transportation(*highs, 15);
    ASSERT_EQ(highs->solve_lp(), OPTIMAL);

    build_transportation(*solver_, 15);
    EXPECT_EQ(solver_->get_ncols(), 225);
    EXPECT_EQ(solver_->get_nrows(), 30);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(),
                highs->get_lp_value(),
                traits().tol * std::abs(highs->get_lp_value()));
}

TEST_P(SolverSolveTest, EveryAlgorithmSolvesTheLp)
{
    for (const auto& algorithm: traits().algorithms)
    {
        auto solver = make_solver();
        solver->set_output_log_level(0);
        solver->set_algorithm(algorithm);
        small_lp::build(*solver);
        ASSERT_EQ(solver->solve_lp(), OPTIMAL) << algorithm;
        EXPECT_NEAR(solver->get_lp_value(), small_lp::optimum, tol(small_lp::optimum)) << algorithm;
    }
}

TEST_P(SolverSolveTest, UnknownAlgorithmThrows)
{
    EXPECT_THROW(solver_->set_algorithm("SIMPLEX_PLEASE"), InvalidSolverOptionException);
}

TEST_P(SolverSolveTest, UnsupportedAlgorithmsThrow)
{
    for (const std::string algorithm: {"DUAL", "BARRIER", "BARRIER_WO_CROSSOVER", "PDLP"})
    {
        if (std::ranges::find(traits().algorithms, algorithm) == traits().algorithms.end())
        {
            EXPECT_THROW(solver_->set_algorithm(algorithm), InvalidSolverOptionException)
              << algorithm;
        }
    }
}

TEST_P(SolverSolveTest, SettingsKeepTheSolveCorrect)
{
    solver_->set_threads(1);
    solver_->set_optimality_gap(1e-6);
    solver_->set_output_log_level(0);
    small_lp::build(*solver_);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
}

TEST_P(SolverSolveTest, SimplexIterationLimit)
{
    auto unlimited = make_solver();
    unlimited->set_output_log_level(0);
    build_transportation(*unlimited, 15);
    ASSERT_EQ(unlimited->solve_lp(), OPTIMAL);

    build_transportation(*solver_, 15);
    solver_->set_simplex_iter(1);
    const int status = solver_->solve_lp();
    if (traits().iteration_limit)
    {
        // cuPDLPx checks the limit every 200 iterations only: compare with the unlimited solve
        EXPECT_NE(status, OPTIMAL);
        EXPECT_LT(solver_->get_splex_num_of_ite_last(), unlimited->get_splex_num_of_ite_last());
    }
    else
    {
        // Ignored: the solve goes to the optimum
        EXPECT_EQ(status, OPTIMAL);
    }
}

INSTANTIATE_TEST_SUITE_P(Solvers,
                         SolverSolveTest,
                         testing::ValuesIn(supported_solvers()),
                         solver_param_name);
