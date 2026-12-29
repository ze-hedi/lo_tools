#pragma once

#include <vector>

#include "SolverHighs.h"

/*!
 * \class class SolverPopso
 * \brief Daughter class of SolverHighs solving LPs and MIPs with popso
 *
 * HiGHS keeps storing and editing the model, so every non-solve method is
 * inherited. Each solve copies the current model into a new popso model:
 * popso takes no starting basis, so set_basis and read_basis have no effect
 * on its solves, and every LP is solved from scratch.
 * popso has no iteration limit: set_simplex_iter is ignored.
 */
class SolverPopso: public SolverHighs
{
public:
    const std::string name_ = "POPSO";

private:
    double _gap = 1e-4;
    int _threads = 0; // 0: all cores
    int _lp_method = 0; // 0: auto, 1: dual simplex, 2: barrier
    int _verbosity = 0;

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
    SolverPopso() = default;
    explicit SolverPopso(const SolverLogManager& log_manager);

    [[nodiscard]] SolverPopso* clone() const override;
    SolverPopso(const SolverPopso& copy) = default;
    SolverPopso& operator=(const SolverPopso& other) = delete;

    ~SolverPopso() override = default;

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
    int run_popso(bool integer);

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
