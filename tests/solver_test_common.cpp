#include "solver_test_common.h"

#include <algorithm>
#include <limits>
#include <map>
#include <random>

namespace
{
constexpr double inf = std::numeric_limits<double>::infinity();

std::map<std::string, SolverTraits> make_traits()
{
    std::map<std::string, SolverTraits> traits;

    traits["XPRESS"] = {.name = "XPRESS",
                        .highs_model = false,
                        .algorithms = {"DUAL", "BARRIER", "BARRIER_WO_CROSSOVER"}};
    traits["HIGHS"] = {.name = "HIGHS", .algorithms = {"DUAL", "BARRIER", "BARRIER_WO_CROSSOVER"}};
    // First-order method: solutions to its tolerance only, no basis
    traits["PDLP"] = {.name = "PDLP",
                      .tol = 1e-3,
                      .basis = false,
                      .warm_start = false,
                      .algorithms = {"PDLP"}};
    traits["PDLP_GPU"] = {.name = "PDLP_GPU",
                          .tol = 1e-3,
                          .mip = false,
                          .basis = false,
                          .warm_start = false,
                          .log_to_file = false,
                          .algorithms = {"PDLP"}};
    // popso takes no starting basis, has no iteration limit and logs to stdout
    traits["POPSO"] = {.name = "POPSO",
                       .warm_start = false,
                       .iteration_limit = false,
                       .log_to_file = false,
                       .algorithms = {"DUAL", "BARRIER"}};
    // Sirius: dual simplex only, no iteration limit, logs to stdout
    traits["SIRIUS"] = {.name = "SIRIUS",
                        .iteration_limit = false,
                        .log_to_file = false,
                        .algorithms = {"DUAL"}};
    return traits;
}
} // namespace

const SolverTraits& traits_of(const std::string& solver_name)
{
    static const auto traits = make_traits();
    return traits.at(solver_name);
}

std::vector<std::string> supported_solvers()
{
    // The order of SolverLoader, keeping only the solvers these tests know
    std::vector<std::string> solvers;
    for (const auto& name: SolverLoader::GetSupportedSolvers())
    {
        if (name != "CLP" && name != "CBC")
        {
            solvers.push_back(name);
        }
    }
    return solvers;
}

bool is_available(const std::string& solver_name)
{
    const auto solvers = SolverLoader::GetAvailableSolvers(std::make_shared<EmptyLogger>());
    return std::ranges::find(solvers, solver_name) != solvers.end();
}

std::string solver_param_name(const testing::TestParamInfo<std::string>& info)
{
    return info.param;
}

std::filesystem::path data_file(const std::string& name)
{
    return std::filesystem::path(TEST_DATA_DIR) / name;
}

TempDir::TempDir()
{
    std::random_device device;
    const auto base = std::filesystem::temp_directory_path();
    do
    {
        path_ = base / ("lo_tools_tests_" + std::to_string(device()));
    } while (std::filesystem::exists(path_));
    std::filesystem::create_directories(path_);
}

TempDir::~TempDir()
{
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

namespace small_lp
{
void build(SolverAbstract& solver)
{
    const std::vector<double> obj{2.0, 3.0, 1.0};
    const std::vector<double> lb{0.0, 0.0, 1.0};
    const std::vector<double> ub{10.0, 5.0, inf};
    const std::vector<int> col_start{0, 0, 0, 0};
    solver.add_cols(3,
                    0,
                    obj.data(),
                    col_start.data(),
                    nullptr,
                    nullptr,
                    lb.data(),
                    ub.data(),
                    {"x", "y", "z"});

    const std::vector<char> types{'G', 'E', 'R'};
    const std::vector<double> rhs{6.0, 1.0, 8.0};
    const std::vector<double> range{0.0, 0.0, 6.0};
    const std::vector<int> row_start{0, 3, 5, 7};
    const std::vector<int> cols{0, 1, 2, 0, 1, 1, 2};
    const std::vector<double> vals{1.0, 1.0, 1.0, 1.0, -1.0, 1.0, 1.0};
    solver.add_rows(3,
                    7,
                    types.data(),
                    rhs.data(),
                    range.data(),
                    row_start.data(),
                    cols.data(),
                    vals.data(),
                    {"c1", "c2", "c3"});
}
} // namespace small_lp

namespace knapsack
{
void build(SolverAbstract& solver, bool continuous)
{
    const std::vector<double> obj{-8.0, -11.0, -6.0, -4.0};
    const std::vector<double> lb(4, 0.0);
    const std::vector<double> ub(4, 1.0);
    const std::vector<int> col_start{0, 0, 0, 0, 0};
    solver.add_cols(4,
                    0,
                    obj.data(),
                    col_start.data(),
                    nullptr,
                    nullptr,
                    lb.data(),
                    ub.data(),
                    {"a", "b", "c", "d"});

    const char type = 'L';
    const double rhs = 14.0;
    const std::vector<int> row_start{0, 4};
    const std::vector<int> cols{0, 1, 2, 3};
    const std::vector<double> vals{5.0, 7.0, 4.0, 3.0};
    solver.add_rows(1,
                    4,
                    &type,
                    &rhs,
                    nullptr,
                    row_start.data(),
                    cols.data(),
                    vals.data(),
                    {"cap"});

    if (!continuous)
    {
        solver.chg_col_type({0, 1, 2, 3}, {'B', 'B', 'B', 'B'});
    }
}
} // namespace knapsack

void build_transportation(SolverAbstract& solver, int n)
{
    const int ncols = n * n;
    std::vector<double> obj(ncols);
    for (int i = 0; i < n; i++)
    {
        for (int j = 0; j < n; j++)
        {
            obj[i * n + j] = 1.0 + (3 * i + 7 * j) % 11;
        }
    }
    const std::vector<double> lb(ncols, 0.0);
    const std::vector<double> ub(ncols, inf);
    const std::vector<int> col_start(ncols + 1, 0);
    solver.add_cols(ncols,
                    0,
                    obj.data(),
                    col_start.data(),
                    nullptr,
                    nullptr,
                    lb.data(),
                    ub.data(),
                    {});

    // Supply rows i: sum_j x_ij <= n + i, demand rows j: sum_i x_ij >= n + (n - 1) / 2
    std::vector<char> types;
    std::vector<double> rhs;
    std::vector<int> row_start{0};
    std::vector<int> cols;
    std::vector<double> vals;
    for (int i = 0; i < n; i++)
    {
        types.push_back('L');
        rhs.push_back(n + i);
        for (int j = 0; j < n; j++)
        {
            cols.push_back(i * n + j);
            vals.push_back(1.0);
        }
        row_start.push_back(static_cast<int>(cols.size()));
    }
    for (int j = 0; j < n; j++)
    {
        types.push_back('G');
        rhs.push_back(n + (n - 1) / 2.0);
        for (int i = 0; i < n; i++)
        {
            cols.push_back(i * n + j);
            vals.push_back(1.0);
        }
        row_start.push_back(static_cast<int>(cols.size()));
    }
    solver.add_rows(2 * n,
                    static_cast<int>(cols.size()),
                    types.data(),
                    rhs.data(),
                    nullptr,
                    row_start.data(),
                    cols.data(),
                    vals.data(),
                    {});
}

void build_infeasible(SolverAbstract& solver)
{
    const std::vector<double> obj{1.0, 1.0};
    const std::vector<double> lb{0.0, 0.0};
    const std::vector<double> ub{inf, inf};
    const std::vector<int> col_start{0, 0, 0};
    solver.add_cols(2,
                    0,
                    obj.data(),
                    col_start.data(),
                    nullptr,
                    nullptr,
                    lb.data(),
                    ub.data(),
                    {"x", "y"});
    const char type = 'L';
    const double rhs = -1.0;
    const std::vector<int> row_start{0, 2};
    const std::vector<int> cols{0, 1};
    const std::vector<double> vals{1.0, 1.0};
    solver.add_rows(1,
                    2,
                    &type,
                    &rhs,
                    nullptr,
                    row_start.data(),
                    cols.data(),
                    vals.data(),
                    {"neg"});
}

void build_unbounded(SolverAbstract& solver)
{
    const std::vector<double> obj{-1.0, 0.0};
    const std::vector<double> lb{0.0, 0.0};
    const std::vector<double> ub{inf, inf};
    const std::vector<int> col_start{0, 0, 0};
    solver.add_cols(2,
                    0,
                    obj.data(),
                    col_start.data(),
                    nullptr,
                    nullptr,
                    lb.data(),
                    ub.data(),
                    {"x", "y"});
    const char type = 'L';
    const double rhs = 1.0;
    const std::vector<int> row_start{0, 2};
    const std::vector<int> cols{0, 1};
    const std::vector<double> vals{1.0, -1.0};
    solver.add_rows(1,
                    2,
                    &type,
                    &rhs,
                    nullptr,
                    row_start.data(),
                    cols.data(),
                    vals.data(),
                    {"r"});
}

std::vector<std::vector<double>> dense_rows(const SolverAbstract& solver)
{
    const int nrows = solver.get_nrows();
    const int ncols = solver.get_ncols();
    std::vector<std::vector<double>> dense(nrows, std::vector<double>(ncols, 0.0));
    if (nrows == 0)
    {
        return dense;
    }
    const int nelems = solver.get_nelems();
    std::vector<int> mstart(nrows + 1);
    std::vector<int> mclind(std::max(nelems, 1));
    std::vector<double> dmatval(std::max(nelems, 1));
    int nels = -1;
    solver.get_rows(mstart.data(), mclind.data(), dmatval.data(), nelems, &nels, 0, nrows - 1);
    EXPECT_EQ(nels, nelems);
    for (int i = 0; i < nrows; i++)
    {
        for (int k = mstart[i]; k < mstart[i + 1]; k++)
        {
            dense[i][mclind[k]] = dmatval[k];
        }
    }
    return dense;
}

void SolverTest::SetUp()
{
    if (!is_available(GetParam()))
    {
        GTEST_SKIP() << GetParam() << " is not available here";
    }
    solver_ = make_solver();
    ASSERT_NE(solver_, nullptr);
    solver_->set_output_log_level(0);
}

std::shared_ptr<SolverAbstract> SolverTest::make_solver() const
{
    return factory_.create_solver(GetParam(), SOLVER_TYPE::CONTINUOUS);
}
