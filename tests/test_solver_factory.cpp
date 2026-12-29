#include <algorithm>

#include "solver_test_common.h"

namespace
{
std::vector<std::string> compiled_solvers()
{
    std::vector<std::string> solvers{"XPRESS"};
#ifdef WITH_COIN_OR
    solvers.insert(solvers.end(), {"CLP", "CBC"});
#endif
#ifdef WITH_HIGHS
    solvers.insert(solvers.end(), {"HIGHS", "PDLP"});
#endif
#ifdef WITH_PDLP_GPU
    solvers.emplace_back("PDLP_GPU");
#endif
#ifdef WITH_POPSO
    solvers.emplace_back("POPSO");
#endif
#ifdef WITH_SIRIUS
    solvers.emplace_back("SIRIUS");
#endif
    return solvers;
}

bool contains(const std::vector<std::string>& names, const std::string& name)
{
    return std::ranges::find(names, name) != names.end();
}
} // namespace

TEST(SolverLoader, SupportedSolversAreTheCompiledOnes)
{
    EXPECT_EQ(SolverLoader::GetSupportedSolvers(), compiled_solvers());
}

TEST(SolverLoader, AvailableSolversAreSupported)
{
    const auto supported = SolverLoader::GetSupportedSolvers();
    const auto available = SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>());
    EXPECT_FALSE(available.empty());
    for (const auto& name: available)
    {
        EXPECT_TRUE(contains(supported, name)) << name;
    }
}

TEST(SolverLoader, CpuSolversAreAlwaysAvailable)
{
    const auto available = SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>());
#ifdef WITH_HIGHS
    EXPECT_TRUE(contains(available, "HIGHS"));
    EXPECT_TRUE(contains(available, "PDLP"));
#endif
#ifdef WITH_POPSO
    EXPECT_TRUE(contains(available, "POPSO"));
#endif
#ifdef WITH_SIRIUS
    EXPECT_TRUE(contains(available, "SIRIUS"));
#endif
}

TEST(SolverFactory, ListAndXpressFlagAgree)
{
    SolverFactory factory;
    const auto& list = factory.get_solvers_list();
    EXPECT_EQ(list, SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>()));
    EXPECT_EQ(factory.is_xpress_available(), contains(list, "XPRESS"));
}

class SolverFactoryTest: public testing::TestWithParam<std::string>
{
protected:
    void SetUp() override
    {
        if (!is_available(GetParam()))
        {
            GTEST_SKIP() << GetParam() << " is not available here";
        }
    }

    SolverFactory factory_;
};

TEST_P(SolverFactoryTest, EveryOverloadCreatesTheSolver)
{
    const auto& name = GetParam();
    SolverLogManager log_manager;
    const SolverConfig config(name);

    std::vector<std::shared_ptr<SolverAbstract>> solvers{
      factory_.create_solver(name),
      factory_.create_solver(name, log_manager),
      factory_.create_solver(name, SOLVER_TYPE::CONTINUOUS),
      factory_.create_solver(name, SOLVER_TYPE::INTEGER),
      factory_.create_solver(name, SOLVER_TYPE::CONTINUOUS, log_manager),
      factory_.create_solver(config),
      factory_.create_solver(config, log_manager),
      factory_.create_solver(config, SOLVER_TYPE::INTEGER),
      factory_.create_solver(config, SOLVER_TYPE::CONTINUOUS, log_manager)};
    for (const auto& solver: solvers)
    {
        ASSERT_NE(solver, nullptr);
        EXPECT_EQ(solver->get_solver_name(), name);
        EXPECT_EQ(solver->get_ncols(), 0);
        EXPECT_EQ(solver->get_nrows(), 0);
    }
}

TEST_P(SolverFactoryTest, NamesAreCaseInsensitive)
{
    std::string lower = GetParam();
    std::ranges::transform(lower, lower.begin(), ::tolower);
    EXPECT_EQ(factory_.create_solver(lower)->get_solver_name(), GetParam());
}

TEST_P(SolverFactoryTest, CopySolverKeepsTheImplementation)
{
    auto solver = factory_.create_solver(GetParam());
    solver->set_output_log_level(0);
    small_lp::build(*solver);
    auto copy = SolverFactory::copy_solver(*solver);
    EXPECT_EQ(copy->get_solver_name(), GetParam());
    EXPECT_TRUE(*copy == *solver);
}

INSTANTIATE_TEST_SUITE_P(Solvers,
                         SolverFactoryTest,
                         testing::ValuesIn(supported_solvers()),
                         solver_param_name);

TEST(SolverFactory, UnknownNameThrows)
{
    SolverFactory factory;
    SolverLogManager log_manager;
    EXPECT_THROW(auto s = factory.create_solver("GUROBI"), InvalidSolverNameException);
    EXPECT_THROW(auto s = factory.create_solver(""), InvalidSolverNameException);
    EXPECT_THROW(auto s = factory.create_solver("GUROBI", log_manager), InvalidSolverNameException);
    EXPECT_THROW(auto s = factory.create_solver("GUROBI", SOLVER_TYPE::INTEGER),
                 InvalidSolverNameException);
    EXPECT_THROW(auto s = factory.create_solver("GUROBI", SOLVER_TYPE::INTEGER, log_manager),
                 InvalidSolverNameException);
}

TEST(SolverFactory, UnavailableXpressThrows)
{
    SolverFactory factory;
    if (factory.is_xpress_available())
    {
        GTEST_SKIP() << "XPRESS is available here";
    }
    EXPECT_THROW(auto s = factory.create_solver("XPRESS"), InvalidSolverNameException);
}

TEST(SolverFactory, ErrorNamesTheSolver)
{
    SolverFactory factory;
    try
    {
        auto s = factory.create_solver("GUROBI");
        FAIL() << "no exception";
    }
    catch (const InvalidSolverNameException& ex)
    {
        EXPECT_EQ(ex.ErrorMessage(), "Solver 'GUROBI' not supported");
    }
}
