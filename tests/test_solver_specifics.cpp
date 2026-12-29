// Behaviour of one solver that the common tests do not cover
#include <fstream>

#include "solver_test_common.h"

namespace
{
std::shared_ptr<SolverAbstract> create_or_skip(const std::string& name)
{
    if (!is_available(name))
    {
        return nullptr;
    }
    auto solver = SolverFactory().create_solver(name, SOLVER_TYPE::CONTINUOUS);
    solver->set_output_log_level(0);
    return solver;
}
} // namespace

#define CREATE_OR_SKIP(var, name)                         \
    auto var = create_or_skip(name);                      \
    if (!var)                                             \
    {                                                     \
        GTEST_SKIP() << name << " is not available here"; \
    }

TEST(SolverHighs, NoBasisBeforeASolve)
{
    CREATE_OR_SKIP(solver, "HIGHS");
    small_lp::build(*solver);
    std::vector<int> rstatus(3);
    std::vector<int> cstatus(3);
    EXPECT_THROW(solver->get_basis(rstatus.data(), cstatus.data()), GenericSolverException);
}

TEST(SolverPopso, NoBasisBeforeASolve)
{
    CREATE_OR_SKIP(solver, "POPSO");
    small_lp::build(*solver);
    std::vector<int> rstatus(3);
    std::vector<int> cstatus(3);
    EXPECT_THROW(solver->get_basis(rstatus.data(), cstatus.data()), GenericSolverException);
}

TEST(SolverPopso, NoDualsAfterAMip)
{
    CREATE_OR_SKIP(solver, "POPSO");
    knapsack::build(*solver);
    ASSERT_EQ(solver->solve_mip(), OPTIMAL);
    std::vector<double> x(4);
    std::vector<double> duals(1);
    EXPECT_NO_THROW(solver->get_lp_sol(x.data(), nullptr, nullptr));
    EXPECT_THROW(solver->get_lp_sol(x.data(), duals.data(), nullptr), GenericSolverException);
    EXPECT_THROW(solver->get_lp_sol(nullptr, nullptr, x.data()), GenericSolverException);
}

TEST(SolverPopso, SolveReadsTheLatestModel)
{
    // Each solve copies the HiGHS model into a new popso model
    CREATE_OR_SKIP(solver, "POPSO");
    small_lp::build(*solver);
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver->get_lp_value(), small_lp::optimum, 1e-6);
    solver->chg_obj({2}, {2.0}); // z now costs 2: same point, objective 12
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver->get_lp_value(), 12.0, 1e-6);
}

TEST(SolverPopso, MipRespectsTheObjectiveConstant)
{
    // A MIP read from MPS with an objective constant (RHS on the objective row)
    CREATE_OR_SKIP(solver, "POPSO");
    TempDir dir;
    {
        std::ofstream mps(dir / "offset.mps");
        mps << "NAME offset\nROWS\n N obj\n L cap\nCOLUMNS\n"
               "    MARKER 'MARKER' 'INTORG'\n"
               "    a obj -1 cap 1\n"
               "    MARKER 'MARKER' 'INTEND'\n"
               "RHS\n    rhs obj -10 cap 3.5\nBOUNDS\n UP bnd a 10\nENDATA\n";
    }
    solver->read_prob_mps(dir / "offset.mps");
    auto highs = create_or_skip("HIGHS");
    ASSERT_NE(highs, nullptr);
    highs->read_prob_mps(dir / "offset.mps");

    ASSERT_EQ(solver->solve_mip(), OPTIMAL);
    ASSERT_EQ(highs->solve_mip(), OPTIMAL);
    EXPECT_NEAR(solver->get_mip_value(), highs->get_mip_value(), 1e-9);
}

TEST(SolverPdlpGpu, IsOnlyAnLpSolver)
{
    CREATE_OR_SKIP(solver, "PDLP_GPU");
    knapsack::build(*solver);
    EXPECT_THROW(solver->solve_mip(), NotImplementedFeatureSolverException);
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    std::vector<int> rstatus(1);
    std::vector<int> cstatus(4);
    EXPECT_THROW(solver->get_basis(rstatus.data(), cstatus.data()),
                 NotImplementedFeatureSolverException);
    EXPECT_GT(solver->get_splex_num_of_ite_last(), 0);
}

TEST(SolverSirius, NoBasisBeforeASolve)
{
    CREATE_OR_SKIP(solver, "SIRIUS");
    small_lp::build(*solver);
    std::vector<int> rstatus(3);
    std::vector<int> cstatus(3);
    EXPECT_THROW(solver->get_basis(rstatus.data(), cstatus.data()), GenericSolverException);
}

TEST(SolverSirius, NoDualsAfterAMip)
{
    CREATE_OR_SKIP(solver, "SIRIUS");
    knapsack::build(*solver);
    ASSERT_EQ(solver->solve_mip(), OPTIMAL);
    std::vector<double> x(4);
    std::vector<double> duals(1);
    EXPECT_NO_THROW(solver->get_lp_sol(x.data(), nullptr, nullptr));
    EXPECT_THROW(solver->get_lp_sol(x.data(), duals.data(), nullptr), GenericSolverException);
}

TEST(SolverSirius, SolveReadsTheLatestModel)
{
    // Each solve copies the HiGHS model into a new Sirius problem
    CREATE_OR_SKIP(solver, "SIRIUS");
    small_lp::build(*solver);
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver->get_lp_value(), small_lp::optimum, 1e-6);
    solver->chg_obj({2}, {2.0}); // z now costs 2: same point, objective 12
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver->get_lp_value(), 12.0, 1e-6);
}

TEST(SolverSirius, MipRejectsGeneralIntegers)
{
    // The Sirius branch-and-bound only takes binary variables
    CREATE_OR_SKIP(solver, "SIRIUS");
    small_lp::build(*solver);
    solver->chg_col_type({0}, {'I'}); // x in [0, 10]
    EXPECT_THROW(solver->solve_mip(), NotImplementedFeatureSolverException);
    EXPECT_EQ(solver->solve_lp(), OPTIMAL); // the relaxation still solves
}

TEST(SolverSirius, FreeRowIsKept)
{
    // A free row becomes an equality with a free slack column: it must not constrain the LP
    CREATE_OR_SKIP(solver, "SIRIUS");
    small_lp::build(*solver);
    std::vector<char> sense{'L'};
    std::vector<double> rhs{1e20};
    std::vector<int> start{0, 1};
    std::vector<int> cols{0};
    std::vector<double> vals{1.0};
    solver->add_rows(1, 1, sense.data(), rhs.data(), nullptr, start.data(), cols.data(),
                     vals.data(), {"free"});
    ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver->get_lp_value(), small_lp::optimum, 1e-6);
    std::vector<double> x(3), duals(4), reduced_costs(3);
    solver->get_lp_sol(x.data(), duals.data(), reduced_costs.data());
    EXPECT_NEAR(duals[3], 0.0, 1e-9);
}
