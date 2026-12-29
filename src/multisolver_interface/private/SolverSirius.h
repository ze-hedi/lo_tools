#pragma once

#include <vector>

#include "SolverHighs.h"

/*!
 * \class class SolverSirius
 * \brief Daughter class of SolverHighs solving LPs and MIPs with RTE's Sirius
 *
 * HiGHS keeps storing and editing the model, so every non-solve method is
 * inherited. Each solve copies the current model into a new Sirius problem:
 * - Sirius rows are '<', '>' or '=' only: a ranged or free row becomes the
 *   equality ax - s = 0 with a slack column lower <= s <= upper;
 * - the Sirius MIP only takes binary variables: solve_mip throws on general integers;
 * - the dual simplex is the only algorithm, it has no thread or iteration limit
 *   (set_threads and set_simplex_iter are ignored);
 * - the basis of the last LP solve, or the one given by set_basis or read_basis,
 *   warm starts the next LP solve.
 */
class SolverSirius: public SolverHighs
{
public:
    const std::string name_ = "SIRIUS";

private:
    double _gap = 1e-4;
    int _verbosity = 0;
    bool _feasibility_check = false; // a solve of is_feasible, which must not recurse

    double _objective = 0;
    int _iterations = 0;
    bool _has_duals = false;
    bool _has_basis = false;
    std::vector<double> _primals;
    std::vector<double> _duals;
    std::vector<double> _reduced_costs;
    std::vector<int> _col_basis;
    std::vector<int> _row_basis;

    /*************************************************************************************************
    -----------------------------------    Constructor/Desctructor
    --------------------------------
    *************************************************************************************************/

public:
    SolverSirius() = default;
    explicit SolverSirius(const SolverLogManager& log_manager);

    [[nodiscard]] SolverSirius* clone() const override;
    SolverSirius(const SolverSirius& copy) = default;
    SolverSirius& operator=(const SolverSirius& other) = delete;

    ~SolverSirius() override = default;

    std::string get_solver_name() const override
    {
        return name_;
    }

    /*************************************************************************************************
    -----------------------------    Methods to solve the problem
    ---------------------------------
    *************************************************************************************************/

public:
    int solve_lp() override;
    int solve_mip() override;

private:
    int run_sirius(bool integer);
    [[nodiscard]] bool is_feasible(const HighsLp& lp) const;

    /*************************************************************************************************
    -------------------------    Methods to get solutions information
    -----------------------------
    *************************************************************************************************/

public:
    void get_basis(int* rstatus, int* cstatus) const override;
    double get_mip_value() const override;
    double get_lp_value() const override;
    int get_splex_num_of_ite_last() const override;
    void get_lp_sol(double* primals, double* duals, double* reduced_costs) const override;
    void get_mip_sol(double* primals) override;

    /*************************************************************************************************
    ------------------------    Methods to set algorithm or logs levels
    ---------------------------
    *************************************************************************************************/

public:
    void set_output_log_level(int loglevel) override;
    void set_algorithm(const std::string& algo) override;
    void set_threads(int n_threads) override;
    void set_optimality_gap(double gap) override;
    void set_simplex_iter(int iter) override;
};
