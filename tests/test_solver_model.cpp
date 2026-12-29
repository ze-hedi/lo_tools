// Building, querying and changing a problem through SolverAbstract, on every available solver
#include <limits>
#include <sstream>

#include "solver_test_common.h"

namespace
{
constexpr double inf = std::numeric_limits<double>::infinity();

// Solvers do not agree on the value of an infinite bound (IEEE inf for HiGHS, 1e20 for Xpress)
bool is_infinite(double value)
{
    return value >= 1e20;
}

std::vector<double> get_obj(const SolverAbstract& solver)
{
    std::vector<double> obj(solver.get_ncols());
    solver.get_obj(obj.data(), 0, solver.get_ncols() - 1);
    return obj;
}

std::vector<double> get_lb(const SolverAbstract& solver)
{
    std::vector<double> lb(solver.get_ncols());
    solver.get_lb(lb.data(), 0, solver.get_ncols() - 1);
    return lb;
}

std::vector<double> get_ub(const SolverAbstract& solver)
{
    std::vector<double> ub(solver.get_ncols());
    solver.get_ub(ub.data(), 0, solver.get_ncols() - 1);
    return ub;
}

std::vector<double> get_rhs(const SolverAbstract& solver)
{
    std::vector<double> rhs(solver.get_nrows());
    solver.get_rhs(rhs.data(), 0, solver.get_nrows() - 1);
    return rhs;
}

std::string get_row_types(const SolverAbstract& solver)
{
    std::string types(solver.get_nrows(), ' ');
    solver.get_row_type(types.data(), 0, solver.get_nrows() - 1);
    return types;
}

std::string get_col_types(const SolverAbstract& solver)
{
    std::string types(solver.get_ncols(), ' ');
    solver.get_col_type(types.data(), 0, solver.get_ncols() - 1);
    return types;
}

using Dense = std::vector<std::vector<double>>;
} // namespace

class SolverModelTest: public SolverTest
{
};

TEST_P(SolverModelTest, NewSolverIsEmpty)
{
    EXPECT_EQ(solver_->get_solver_name(), GetParam());
    EXPECT_EQ(solver_->get_ncols(), 0);
    EXPECT_EQ(solver_->get_nrows(), 0);
    EXPECT_EQ(solver_->get_nelems(), 0);
    EXPECT_EQ(solver_->get_n_integer_vars(), 0);
}

TEST_P(SolverModelTest, AddColsAndRowsBuildTheModel)
{
    small_lp::build(*solver_);

    EXPECT_EQ(solver_->get_ncols(), 3);
    EXPECT_EQ(solver_->get_nrows(), 3);
    EXPECT_EQ(solver_->get_nelems(), 7);
    EXPECT_EQ(solver_->get_n_integer_vars(), 0);

    EXPECT_EQ(get_obj(*solver_), (std::vector<double>{2.0, 3.0, 1.0}));
    EXPECT_EQ(get_lb(*solver_), (std::vector<double>{0.0, 0.0, 1.0}));
    const auto ub = get_ub(*solver_);
    EXPECT_DOUBLE_EQ(ub[0], 10.0);
    EXPECT_DOUBLE_EQ(ub[1], 5.0);
    EXPECT_TRUE(is_infinite(ub[2])) << ub[2];

    EXPECT_EQ(get_row_types(*solver_), "GER");
    EXPECT_EQ(get_rhs(*solver_), (std::vector<double>{6.0, 1.0, 8.0}));
    double range = 0.0;
    solver_->get_rhs_range(&range, 2, 2);
    EXPECT_DOUBLE_EQ(range, 6.0);
    EXPECT_EQ(get_col_types(*solver_), "CCC");

    EXPECT_EQ(dense_rows(*solver_), (Dense{{1, 1, 1}, {1, -1, 0}, {0, 1, 1}}));
}

TEST_P(SolverModelTest, GetRowsAndColsOfASubrange)
{
    small_lp::build(*solver_);

    // Rows 1..2: c2 = x - y, c3 = y + z
    std::vector<int> mstart(3);
    std::vector<int> mclind(7);
    std::vector<double> dmatval(7);
    int nels = 0;
    solver_->get_rows(mstart.data(), mclind.data(), dmatval.data(), 7, &nels, 1, 2);
    EXPECT_EQ(nels, 4);
    EXPECT_EQ(mstart, (std::vector<int>{0, 2, 4}));
    EXPECT_EQ(std::vector<int>(mclind.begin(), mclind.begin() + 4), (std::vector<int>{0, 1, 1, 2}));
    EXPECT_EQ(std::vector<double>(dmatval.begin(), dmatval.begin() + 4),
              (std::vector<double>{1, -1, 1, 1}));

    // Column y: c1 1, c2 -1, c3 1
    std::vector<int> cstart(2);
    std::vector<int> mrwind(7);
    solver_->get_cols(cstart.data(), mrwind.data(), dmatval.data(), 7, &nels, 1, 1);
    EXPECT_EQ(nels, 3);
    EXPECT_EQ(cstart, (std::vector<int>{0, 3}));
    EXPECT_EQ(std::vector<int>(mrwind.begin(), mrwind.begin() + 3), (std::vector<int>{0, 1, 2}));
    EXPECT_EQ(std::vector<double>(dmatval.begin(), dmatval.begin() + 3),
              (std::vector<double>{1, -1, 1}));
}

TEST_P(SolverModelTest, AddColsWithCoefficientsInExistingRows)
{
    small_lp::build(*solver_);

    // w with 2 in c1 and 4 in c3, cost 5, bounds [0, 7]
    const double obj = 5.0;
    const double lb = 0.0;
    const double ub = 7.0;
    const std::vector<int> start{0, 2};
    const std::vector<int> rows{0, 2};
    const std::vector<double> vals{2.0, 4.0};
    solver_->add_cols(1, 2, &obj, start.data(), rows.data(), vals.data(), &lb, &ub, {"w"});

    EXPECT_EQ(solver_->get_ncols(), 4);
    EXPECT_EQ(solver_->get_nelems(), 9);
    EXPECT_EQ(solver_->get_col_index("w"), 3);
    EXPECT_DOUBLE_EQ(get_obj(*solver_)[3], 5.0);
    EXPECT_DOUBLE_EQ(get_ub(*solver_)[3], 7.0);
    EXPECT_EQ(dense_rows(*solver_), (Dense{{1, 1, 1, 2}, {1, -1, 0, 0}, {0, 1, 1, 4}}));
}

TEST_P(SolverModelTest, AddRowsOfEveryType)
{
    small_lp::build(*solver_);

    const std::vector<char> types{'L', 'G', 'E', 'R'};
    const std::vector<double> rhs{3.0, 4.0, 5.0, 9.0};
    const std::vector<double> range{0.0, 0.0, 0.0, 2.5};
    const std::vector<int> start{0, 1, 2, 3, 4};
    const std::vector<int> cols{0, 1, 2, 0};
    const std::vector<double> vals{1.0, 1.0, 1.0, 2.0};
    solver_->add_rows(4,
                      4,
                      types.data(),
                      rhs.data(),
                      range.data(),
                      start.data(),
                      cols.data(),
                      vals.data(),
                      {"l", "g", "e", "r"});

    EXPECT_EQ(solver_->get_nrows(), 7);
    EXPECT_EQ(get_row_types(*solver_), "GERLGER");
    EXPECT_EQ(get_rhs(*solver_), (std::vector<double>{6, 1, 8, 3, 4, 5, 9}));
    double r = 0.0;
    solver_->get_rhs_range(&r, 6, 6);
    EXPECT_DOUBLE_EQ(r, 2.5);
}

TEST_P(SolverModelTest, AddRowsWithUnknownTypeThrows)
{
    small_lp::build(*solver_);
    const char type = 'X';
    const double rhs = 1.0;
    const std::vector<int> start{0, 1};
    const int col = 0;
    const double val = 1.0;
    EXPECT_ANY_THROW(
      solver_->add_rows(1, 1, &type, &rhs, nullptr, start.data(), &col, &val, {"bad"}));
}

TEST_P(SolverModelTest, AddRangeRowWithoutRangesThrows)
{
    if (!traits().highs_model)
    {
        GTEST_SKIP() << "only the HiGHS based solvers check the range array";
    }
    small_lp::build(*solver_);
    const char type = 'R';
    const double rhs = 1.0;
    const std::vector<int> start{0, 1};
    const int col = 0;
    const double val = 1.0;
    EXPECT_THROW(solver_->add_rows(1, 1, &type, &rhs, nullptr, start.data(), &col, &val, {}),
                 GenericSolverException);
}

TEST_P(SolverModelTest, NamesAndIndices)
{
    small_lp::build(*solver_);

    EXPECT_EQ(solver_->get_col_names(), (std::vector<std::string>{"x", "y", "z"}));
    EXPECT_EQ(solver_->get_row_names(), (std::vector<std::string>{"c1", "c2", "c3"}));
    EXPECT_EQ(solver_->get_col_names(1, 2), (std::vector<std::string>{"y", "z"}));
    EXPECT_EQ(solver_->get_row_names(0, 0), (std::vector<std::string>{"c1"}));
    EXPECT_EQ(solver_->get_col_index("z"), 2);
    EXPECT_EQ(solver_->get_row_index("c2"), 1);
}

TEST_P(SolverModelTest, IndexOfAnUnknownName)
{
    small_lp::build(*solver_);
    EXPECT_EQ(solver_->get_col_index("nope"), -1);
    EXPECT_EQ(solver_->get_row_index("nope"), -1);
}

TEST_P(SolverModelTest, ChangeNames)
{
    small_lp::build(*solver_);

    solver_->chg_row_name(0, "demand");
    solver_->chg_col_name(1, "flow");
    EXPECT_EQ(solver_->get_row_index("demand"), 0);
    EXPECT_EQ(solver_->get_col_index("flow"), 1);

    solver_->add_name(1, "balance", 1); // type 1: row
    solver_->add_name(2, "stock", 2);   // type 2: column
    EXPECT_EQ(solver_->get_row_names(1, 1), (std::vector<std::string>{"balance"}));
    EXPECT_EQ(solver_->get_col_names(2, 2), (std::vector<std::string>{"stock"}));

    solver_->add_names(2, {"a", "b"}, 0, 1);
    solver_->add_names(1, {"r1", "r2", "r3"}, 0, 2);
    EXPECT_EQ(solver_->get_col_names(), (std::vector<std::string>{"a", "b", "stock"}));
    EXPECT_EQ(solver_->get_row_names(), (std::vector<std::string>{"r1", "r2", "r3"}));
}

TEST_P(SolverModelTest, AddNameOfUnknownTypeThrows)
{
    small_lp::build(*solver_);
    EXPECT_ANY_THROW(solver_->add_name(3, "what", 0));
}

TEST_P(SolverModelTest, ObjectiveChanges)
{
    small_lp::build(*solver_);

    solver_->chg_obj({0, 2}, {-1.0, 4.0});
    EXPECT_EQ(get_obj(*solver_), (std::vector<double>{-1.0, 3.0, 4.0}));

    const std::vector<double> obj{7.0, 8.0};
    solver_->set_obj(obj.data(), 1, 2);
    EXPECT_EQ(get_obj(*solver_), (std::vector<double>{-1.0, 7.0, 8.0}));

    solver_->set_obj_to_zero();
    EXPECT_EQ(get_obj(*solver_), (std::vector<double>{0.0, 0.0, 0.0}));
}

TEST_P(SolverModelTest, SetObjToZeroOnEmptyModel)
{
    EXPECT_NO_THROW(solver_->set_obj_to_zero());
}

TEST_P(SolverModelTest, ChangeBounds)
{
    small_lp::build(*solver_);

    solver_->chg_bounds({0, 1, 2}, {'L', 'U', 'B'}, {2.0, 4.0, 3.0});
    EXPECT_EQ(get_lb(*solver_), (std::vector<double>{2.0, 0.0, 3.0}));
    EXPECT_EQ(get_ub(*solver_), (std::vector<double>{10.0, 4.0, 3.0}));

    solver_->chg_bounds({2}, {'U'}, {inf});
    EXPECT_TRUE(is_infinite(get_ub(*solver_)[2]));
}

TEST_P(SolverModelTest, ChangeBoundsOfUnknownTypeThrows)
{
    small_lp::build(*solver_);
    EXPECT_THROW(solver_->chg_bounds({0}, {'X'}, {1.0}), std::runtime_error);
}

TEST_P(SolverModelTest, ChangeColumnTypes)
{
    small_lp::build(*solver_);

    solver_->chg_col_type({0, 1}, {'I', 'B'});
    EXPECT_EQ(get_col_types(*solver_), "IBC");
    EXPECT_EQ(solver_->get_n_integer_vars(), 2);
    // A binary has bounds [0, 1]
    EXPECT_DOUBLE_EQ(get_lb(*solver_)[1], 0.0);
    EXPECT_DOUBLE_EQ(get_ub(*solver_)[1], 1.0);

    solver_->chg_col_type({0, 1}, {'C', 'C'});
    EXPECT_EQ(get_col_types(*solver_), "CCC");
    EXPECT_EQ(solver_->get_n_integer_vars(), 0);
}

TEST_P(SolverModelTest, ChangeColumnTypeToUnknownThrows)
{
    small_lp::build(*solver_);
    EXPECT_THROW(solver_->chg_col_type({0}, {'X'}), std::runtime_error);
}

TEST_P(SolverModelTest, ChangeRhsOfEveryRowType)
{
    small_lp::build(*solver_);

    solver_->chg_rhs(0, 9.0); // G
    solver_->chg_rhs(1, 2.0); // E
    solver_->chg_rhs(2, 7.0); // R: the range stays
    EXPECT_EQ(get_rhs(*solver_), (std::vector<double>{9.0, 2.0, 7.0}));
    EXPECT_EQ(get_row_types(*solver_), "GER");
    double range = 0.0;
    solver_->get_rhs_range(&range, 2, 2);
    EXPECT_DOUBLE_EQ(range, 6.0);

    std::vector<int> rows{0, 1};
    std::vector<double> values{3.0, -4.0};
    solver_->chg_rhs_values(rows, values);
    EXPECT_EQ(get_rhs(*solver_), (std::vector<double>{3.0, -4.0, 7.0}));
}

TEST_P(SolverModelTest, ChangeCoefficients)
{
    small_lp::build(*solver_);

    solver_->chg_coef(0, 1, 5.0); // existing entry
    solver_->chg_coef(1, 2, 3.0); // new entry
    EXPECT_EQ(solver_->get_nelems(), 8);
    EXPECT_EQ(dense_rows(*solver_), (Dense{{1, 5, 1}, {1, -1, 3}, {0, 1, 1}}));

    solver_->chg_coefs({2, 2}, {0, 1}, {-2.0, 6.0});
    EXPECT_EQ(dense_rows(*solver_), (Dense{{1, 5, 1}, {1, -1, 3}, {-2, 6, 1}}));
}

TEST_P(SolverModelTest, DeleteRows)
{
    small_lp::build(*solver_);

    solver_->del_rows(0, 1);
    EXPECT_EQ(solver_->get_nrows(), 1);
    EXPECT_EQ(solver_->get_nelems(), 2);
    EXPECT_EQ(solver_->get_row_names(), (std::vector<std::string>{"c3"}));
    EXPECT_EQ(dense_rows(*solver_), (Dense{{0, 1, 1}}));
    EXPECT_EQ(solver_->get_ncols(), 3);
}

TEST_P(SolverModelTest, DeleteCols)
{
    small_lp::build(*solver_);

    solver_->del_cols(1, 1);
    EXPECT_EQ(solver_->get_ncols(), 2);
    EXPECT_EQ(solver_->get_nelems(), 4);
    EXPECT_EQ(solver_->get_col_names(), (std::vector<std::string>{"x", "z"}));
    EXPECT_EQ(get_obj(*solver_), (std::vector<double>{2.0, 1.0}));
    EXPECT_EQ(dense_rows(*solver_), (Dense{{1, 1}, {1, 0}, {0, 1}}));
}

TEST_P(SolverModelTest, InitClearsTheModel)
{
    small_lp::build(*solver_);
    solver_->init();
    EXPECT_EQ(solver_->get_ncols(), 0);
    EXPECT_EQ(solver_->get_nrows(), 0);
    EXPECT_EQ(solver_->get_nelems(), 0);
}

TEST_P(SolverModelTest, CloneCopiesTheModel)
{
    small_lp::build(*solver_);
    std::unique_ptr<SolverAbstract> copy(solver_->clone());

    EXPECT_EQ(copy->get_solver_name(), GetParam());
    EXPECT_TRUE(*copy == *solver_);
    EXPECT_EQ(copy->get_col_names(), solver_->get_col_names());
    EXPECT_EQ(copy->get_row_names(), solver_->get_row_names());
}

TEST_P(SolverModelTest, CloneIsIndependent)
{
    small_lp::build(*solver_);
    auto copy = SolverFactory::copy_solver(*solver_);

    copy->chg_obj({0}, {100.0});
    copy->del_rows(0, 0);
    EXPECT_DOUBLE_EQ(get_obj(*solver_)[0], 2.0);
    EXPECT_EQ(solver_->get_nrows(), 3);
    EXPECT_FALSE(*copy == *solver_);
}

TEST_P(SolverModelTest, NumberOfInstancesCountsLiveSolvers)
{
    const int before = solver_->get_number_of_instances();
    {
        auto other = make_solver();
        EXPECT_EQ(solver_->get_number_of_instances(), before + 1);
        std::unique_ptr<SolverAbstract> copy(other->clone());
        EXPECT_EQ(solver_->get_number_of_instances(), before + 2);
    }
    EXPECT_EQ(solver_->get_number_of_instances(), before);
}

TEST_P(SolverModelTest, EqualityComparesTheWholeModel)
{
    auto other = make_solver();
    small_lp::build(*solver_);
    small_lp::build(*other);
    EXPECT_TRUE(*solver_ == *other);
    EXPECT_TRUE(*solver_ == *solver_);

    auto changed = [&](auto change)
    {
        auto copy = SolverFactory::copy_solver(*solver_);
        change(*copy);
        return !(*copy == *solver_);
    };
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.chg_obj({1}, {4.0}); }));
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.chg_rhs(0, 5.0); }));
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.chg_coef(0, 0, 2.0); }));
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.chg_bounds({0}, {'U'}, {9.0}); }));
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.chg_bounds({0}, {'L'}, {0.5}); }));
    EXPECT_TRUE(changed([](SolverAbstract& s) { s.del_cols(2, 2); }));
}

TEST_P(SolverModelTest, StreamsAndStatusCheck)
{
    std::ostringstream stream;
    solver_->add_stream(stream);
    ASSERT_EQ(solver_->get_stream().size(), 1u);
    EXPECT_EQ(solver_->get_stream().front(), &stream);

    EXPECT_NO_THROW(SolverAbstract::zero_status_check(0, "act", LOGLOCATION));
    EXPECT_THROW(SolverAbstract::zero_status_check(3, "act", LOGLOCATION), InvalidStatusException);
    try
    {
        SolverAbstract::zero_status_check(3, "act", "");
    }
    catch (const InvalidStatusException& ex)
    {
        EXPECT_EQ(ex.ErrorMessage(), "Failed to act: invalid status 3 (0 expected)");
    }
}

TEST_P(SolverModelTest, PresolveIsNotSupportedByHighsBasedSolvers)
{
    if (!traits().highs_model)
    {
        GTEST_SKIP() << "XPRESS implements presolve";
    }
    small_lp::build(*solver_);
    int rows[3] = {0, 1, 2};
    int cols[3] = {0, 1, 2};
    EXPECT_THROW(solver_->mark_indices_to_keep_presolve(3, 3, rows, cols),
                 NotImplementedFeatureSolverException);
    EXPECT_THROW(solver_->presolve_only(), NotImplementedFeatureSolverException);
    EXPECT_THROW(solver_->get_presolve_map(rows, cols), NotImplementedFeatureSolverException);
}

INSTANTIATE_TEST_SUITE_P(Solvers,
                         SolverModelTest,
                         testing::ValuesIn(supported_solvers()),
                         solver_param_name);
