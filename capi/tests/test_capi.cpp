// The C interface on HiGHS: handles, error codes and a few calls of each kind
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "lo_tools_c.h"

namespace
{
bool highs_available()
{
    lo_strings* solvers = nullptr;
    if (lo_available_solvers(&solvers) != LO_OK)
    {
        return false;
    }
    bool found = false;
    for (int i = 0; i < lo_strings_size(solvers); ++i)
    {
        found |= std::string(lo_strings_get(solvers, i)) == "HIGHS";
    }
    lo_strings_free(solvers);
    return found;
}

class CApi: public ::testing::Test
{
protected:
    lo_factory* factory = nullptr;
    lo_solver* solver = nullptr;

    void SetUp() override
    {
        if (!highs_available())
        {
            GTEST_SKIP() << "HIGHS is not available here";
        }
        ASSERT_EQ(lo_factory_new(&factory), LO_OK);
        ASSERT_EQ(lo_factory_create_solver(factory, "HIGHS", LO_INTEGER, nullptr, &solver), LO_OK);
        ASSERT_EQ(lo_solver_set_output_log_level(solver, 0), LO_OK);
    }

    void TearDown() override
    {
        lo_solver_free(solver);
        lo_factory_free(factory);
    }
};

std::string take(char* s)
{
    std::string out(s);
    lo_string_free(s);
    return out;
}
} // namespace

TEST_F(CApi, ReadsAndSolvesSmallLp)
{
    ASSERT_EQ(lo_solver_read_prob_mps(solver, TEST_DATA_DIR "/small_lp.mps"), LO_OK);
    int n = 0;
    ASSERT_EQ(lo_solver_get_ncols(solver, &n), LO_OK);
    EXPECT_EQ(n, 3);
    char* name = nullptr;
    ASSERT_EQ(lo_solver_get_solver_name(solver, &name), LO_OK);
    EXPECT_EQ(take(name), "HIGHS");

    int status = -1;
    ASSERT_EQ(lo_solver_solve_lp(solver, &status), LO_OK);
    EXPECT_EQ(status, LO_OPTIMAL);
    double value = 0;
    ASSERT_EQ(lo_solver_get_lp_value(solver, &value), LO_OK);
    EXPECT_NEAR(value, 7.0, 1e-6);
    std::vector<double> x(3), duals(3);
    ASSERT_EQ(lo_solver_get_lp_sol(solver, x.data(), duals.data(), nullptr), LO_OK);
    EXPECT_NEAR(x[2], 5.0, 1e-6);
    EXPECT_NEAR(duals[0], 1.0, 1e-6);
}

TEST_F(CApi, BuildsAModel)
{
    const double obj[] = {2, 3, 1}, lb[] = {0, 0, 1}, ub[] = {10, 5, 1e20};
    const int col_start[] = {0, 0, 0};
    const char* col_names[] = {"x", "y", "z"};
    ASSERT_EQ(lo_solver_add_cols(solver, 3, 0, obj, col_start, nullptr, nullptr, lb, ub,
                                 col_names, 3),
              LO_OK)
      << lo_last_error();
    const double rhs[] = {6, 1, 8}, range[] = {0, 0, 6}, vals[] = {1, 1, 1, 1, -1, 1, 1};
    const int start[] = {0, 3, 5}, cols[] = {0, 1, 2, 0, 1, 1, 2};
    ASSERT_EQ(lo_solver_add_rows(solver, 3, 7, "GER", rhs, range, start, cols, vals, nullptr, 0),
              LO_OK)
      << lo_last_error();

    int nels = 0;
    std::vector<int> mstart(4), idx(7);
    std::vector<double> values(7);
    ASSERT_EQ(lo_solver_get_rows(solver, mstart.data(), idx.data(), values.data(), 7, &nels, 0, 2),
              LO_OK);
    EXPECT_EQ(nels, 7);
    EXPECT_EQ(mstart, (std::vector<int>{0, 3, 5, 7}));

    lo_strings* names = nullptr;
    ASSERT_EQ(lo_solver_get_col_names_range(solver, 1, 2, &names), LO_OK);
    ASSERT_EQ(lo_strings_size(names), 2);
    EXPECT_STREQ(lo_strings_get(names, 1), "z");
    EXPECT_EQ(lo_strings_get(names, 2), nullptr);
    lo_strings_free(names);

    const int index[] = {0};
    ASSERT_EQ(lo_solver_chg_bounds(solver, index, "L", (const double[]){1.0}, 1), LO_OK);
    std::vector<double> got(1);
    ASSERT_EQ(lo_solver_get_lb(solver, got.data(), 0, 0), LO_OK);
    EXPECT_EQ(got[0], 1.0);
}

TEST_F(CApi, CopiesAndCompares)
{
    ASSERT_EQ(lo_solver_read_prob_mps(solver, TEST_DATA_DIR "/small_lp.mps"), LO_OK);
    lo_solver* copy = nullptr;
    ASSERT_EQ(lo_copy_solver(solver, &copy), LO_OK);
    int equal = 0;
    ASSERT_EQ(lo_solver_equals(solver, copy, &equal), LO_OK);
    EXPECT_TRUE(equal);
    ASSERT_EQ(lo_solver_chg_rhs(copy, 0, 100.0), LO_OK);
    ASSERT_EQ(lo_solver_equals(solver, copy, &equal), LO_OK);
    EXPECT_FALSE(equal);
    lo_solver_free(copy);
}

TEST_F(CApi, ErrorsBecomeCodes)
{
    lo_solver* other = nullptr;
    EXPECT_EQ(lo_factory_create_solver(factory, "GUROBI", LO_DEFAULT_TYPE, nullptr, &other),
              LO_ERR_INVALID_SOLVER_NAME);
    EXPECT_EQ(other, nullptr);
    EXPECT_NE(std::string(lo_last_error()).find("GUROBI"), std::string::npos);

    EXPECT_EQ(lo_solver_set_algorithm(solver, "SIMPLEX_PLEASE"), LO_ERR_INVALID_SOLVER_OPTION);
    EXPECT_EQ(lo_solver_presolve_only(solver), LO_ERR_NOT_IMPLEMENTED);
    std::vector<int> basis(3);
    EXPECT_EQ(lo_solver_get_basis(solver, basis.data(), basis.data()), LO_ERR_GENERIC_SOLVER);
    EXPECT_EQ(lo_zero_status_check(3, "do something", "here"), LO_ERR_INVALID_STATUS);
    EXPECT_EQ(lo_zero_status_check(0, "nothing", "here"), LO_OK);

    int n = 0;
    EXPECT_EQ(lo_solver_get_ncols(nullptr, &n), LO_ERR_INVALID_ARGUMENT);
    EXPECT_EQ(lo_solver_get_ncols(solver, nullptr), LO_ERR_INVALID_ARGUMENT);
    EXPECT_EQ(lo_factory_create_solver(factory, "HIGHS", 7, nullptr, &other),
              LO_ERR_INVALID_ARGUMENT);
}

TEST_F(CApi, Config)
{
    lo_config* config = nullptr;
    ASSERT_EQ(lo_config_new("HIGHS", &config), LO_OK);
    char* name = nullptr;
    ASSERT_EQ(lo_config_name(config, &name), LO_OK);
    EXPECT_EQ(take(name), "highs");
    int equal = 0;
    ASSERT_EQ(lo_config_equals(config, "highs", &equal), LO_OK);
    EXPECT_TRUE(equal);
    lo_solver* other = nullptr;
    ASSERT_EQ(lo_factory_create_solver_from_config(factory, config, LO_CONTINUOUS, nullptr, &other),
              LO_OK);
    lo_solver_free(other);
    lo_config_free(config);
}
