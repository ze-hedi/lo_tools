// Reading and writing problems, bases and logs through SolverAbstract, on every available solver
#include <fstream>
#include <iterator>

#include "solver_test_common.h"

namespace
{
std::string read_file(const std::filesystem::path& path)
{
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
} // namespace

class SolverIoTest: public SolverTest
{
};

TEST_P(SolverIoTest, ReadMps)
{
    solver_->read_prob_mps(data_file("small_lp.mps"));

    EXPECT_EQ(solver_->get_ncols(), 3);
    EXPECT_EQ(solver_->get_nrows(), 3);
    EXPECT_EQ(solver_->get_nelems(), 7);
    EXPECT_EQ(solver_->get_col_names(), (std::vector<std::string>{"x", "y", "z"}));
    EXPECT_EQ(solver_->get_row_names(), (std::vector<std::string>{"c1", "c2", "c3"}));
    std::string types(3, ' ');
    solver_->get_row_type(types.data(), 0, 2);
    EXPECT_EQ(types, "GER");

    auto built = make_solver();
    small_lp::build(*built);
    EXPECT_TRUE(*solver_ == *built);

    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
}

TEST_P(SolverIoTest, ReadMpsWithIntegers)
{
    solver_->read_prob_mps(data_file("knapsack.mps"));
    EXPECT_EQ(solver_->get_ncols(), 4);
    EXPECT_EQ(solver_->get_n_integer_vars(), 4);
    if (traits().mip)
    {
        ASSERT_EQ(solver_->solve_mip(), OPTIMAL);
        EXPECT_NEAR(solver_->get_mip_value(), knapsack::mip_optimum, 1e-6);
    }
}

TEST_P(SolverIoTest, ReadLp)
{
    solver_->read_prob_lp(data_file("small_lp.lp"));
    EXPECT_EQ(solver_->get_ncols(), 3);
    EXPECT_EQ(solver_->get_nrows(), 3);
    EXPECT_EQ(solver_->get_nelems(), 7);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    EXPECT_NEAR(solver_->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
}

TEST_P(SolverIoTest, ReadMissingFileThrows)
{
    EXPECT_ANY_THROW(solver_->read_prob_mps(data_file("missing.mps")));
    EXPECT_ANY_THROW(solver_->read_prob_lp(data_file("missing.lp")));
}

TEST_P(SolverIoTest, WriteMpsThenReadItBack)
{
    TempDir dir;
    small_lp::build(*solver_);
    solver_->write_prob_mps(dir / "model.mps");
    ASSERT_TRUE(std::filesystem::exists(dir / "model.mps"));

    auto read = make_solver();
    read->read_prob_mps(dir / "model.mps");
    EXPECT_TRUE(*read == *solver_);
    EXPECT_EQ(read->get_col_names(), solver_->get_col_names());
    EXPECT_EQ(read->get_row_names(), solver_->get_row_names());
}

TEST_P(SolverIoTest, WriteLpThenReadItBack)
{
    TempDir dir;
    small_lp::build(*solver_);
    solver_->write_prob_lp(dir / "model.lp");
    ASSERT_TRUE(std::filesystem::exists(dir / "model.lp"));

    // LP writers may reorder or split rows: compare the optimum
    auto read = make_solver();
    read->set_output_log_level(0);
    read->read_prob_lp(dir / "model.lp");
    EXPECT_EQ(read->get_ncols(), 3);
    ASSERT_EQ(read->solve_lp(), OPTIMAL);
    EXPECT_NEAR(read->get_lp_value(), small_lp::optimum, tol(small_lp::optimum));
}

TEST_P(SolverIoTest, SaveThenRestore)
{
    // The path is the one SolverConfig gives (.svf for XPRESS, .mps for the others)
    TempDir dir;
    const auto path = SolverConfig(GetParam()).FileName((dir / "saved").string());
    knapsack::build(*solver_);
    solver_->save_prob(path);
    ASSERT_TRUE(std::filesystem::exists(path)) << path;

    auto restored = make_solver();
    restored->restore_prob(path);
    EXPECT_TRUE(*restored == *solver_);
    EXPECT_EQ(restored->get_n_integer_vars(), 4);
}

TEST_P(SolverIoTest, WriteBasisThenReadIt)
{
    if (!traits().basis)
    {
        GTEST_SKIP() << GetParam() << " gives no basis";
    }
    if (GetParam() == "XPRESS")
    {
        // The file is a valid basis, but after read_basis the solve takes as many iterations
        // as a cold one (25 here) and get_basis does not return it; set_basis works
        GTEST_SKIP() << "known issue: XPRESS read_basis does not warm start";
    }
    TempDir dir;
    build_transportation(*solver_, 12);
    ASSERT_EQ(solver_->solve_lp(), OPTIMAL);
    solver_->write_basis(dir / "model.bss");
    ASSERT_TRUE(std::filesystem::exists(dir / "model.bss"));

    auto other = make_solver();
    other->set_output_log_level(0);
    build_transportation(*other, 12);
    other->read_basis(dir / "model.bss");
    ASSERT_EQ(other->solve_lp(), OPTIMAL);
    EXPECT_NEAR(other->get_lp_value(), solver_->get_lp_value(), tol(solver_->get_lp_value()));
    if (traits().warm_start)
    {
        EXPECT_EQ(other->get_splex_num_of_ite_last(), 0);
    }
}

TEST_P(SolverIoTest, LogManagerReceivesTheSolverLog)
{
    TempDir dir;
    const auto log_file = dir / "solver.log";
    {
        SolverLogManager log_manager(log_file);
        ASSERT_NE(log_manager.log_file_ptr, nullptr);
        auto solver = factory_.create_solver(GetParam(), SOLVER_TYPE::CONTINUOUS, log_manager);
        solver->set_output_log_level(2);
        small_lp::build(*solver);
        ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    }
    ASSERT_TRUE(std::filesystem::exists(log_file));
    if (traits().log_to_file)
    {
        EXPECT_FALSE(read_file(log_file).empty());
    }
}

TEST_P(SolverIoTest, LogLevelZeroWritesNoLog)
{
    TempDir dir;
    const auto log_file = dir / "solver.log";
    {
        SolverLogManager log_manager(log_file);
        auto solver = factory_.create_solver(GetParam(), SOLVER_TYPE::CONTINUOUS, log_manager);
        solver->set_output_log_level(0);
        small_lp::build(*solver);
        ASSERT_EQ(solver->solve_lp(), OPTIMAL);
    }
    EXPECT_TRUE(read_file(log_file).empty()) << read_file(log_file);
}

INSTANTIATE_TEST_SUITE_P(Solvers,
                         SolverIoTest,
                         testing::ValuesIn(supported_solvers()),
                         solver_param_name);

TEST(SolverLogManager, InvalidPathLeavesNoFile)
{
    SolverLogManager log_manager(std::filesystem::path("/nonexistent/dir/solver.log"));
    EXPECT_EQ(log_manager.log_file_ptr, nullptr);
}

TEST(SolverLogManager, DefaultHasNoFile)
{
    SolverLogManager log_manager;
    EXPECT_EQ(log_manager.log_file_ptr, nullptr);
    EXPECT_TRUE(log_manager.log_file_path.empty());
}

TEST(SolverLogManager, CopyOpensTheSameFile)
{
    TempDir dir;
    SolverLogManager log_manager(dir / "a.log");
    SolverLogManager copy(log_manager);
    EXPECT_EQ(copy.log_file_path, log_manager.log_file_path);
    ASSERT_NE(copy.log_file_ptr, nullptr);
    EXPECT_NE(copy.log_file_ptr, log_manager.log_file_ptr);

    SolverLogManager assigned(dir / "b.log");
    assigned = log_manager;
    EXPECT_EQ(assigned.log_file_path, dir / "a.log");
    ASSERT_NE(assigned.log_file_ptr, nullptr);

    std::fputs("hello", copy.log_file_ptr);
    EXPECT_EQ(read_file(dir / "a.log"), "hello");
}
