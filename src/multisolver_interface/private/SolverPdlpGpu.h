#pragma once

#include <vector>

#include "SolverHighs.h"

/*!
 * \class class SolverPdlpGpu
 * \brief Daughter class of SolverHighs solving LPs with cuPDLPx on a CUDA GPU
 *
 * HiGHS keeps storing and editing the model, so every non-solve method is
 * inherited. solve_lp sends the current model to cuPDLPx and keeps its solution.
 * PDLP gives no simplex basis and no MIP: get_basis and solve_mip throw.
 * The constructor throws if no CUDA device is available.
 */
class SolverPdlpGpu: public SolverHighs
{
public:
    const std::string name_ = "PDLP_GPU";

private:
    double _eps_optimal = 1e-4;
    double _eps_feasible = 1e-4;
    int _iteration_limit = 0; // 0: no limit
    bool _verbose = false;

    double _objective = 0;
    int _iterations = 0;
    std::vector<double> _primals;
    std::vector<double> _duals;
    std::vector<double> _reduced_costs;

    /*************************************************************************************************
    -----------------------------------    Constructor/Desctructor
    --------------------------------
    *************************************************************************************************/

public:
    SolverPdlpGpu();
    explicit SolverPdlpGpu(const SolverLogManager& log_manager);

    [[nodiscard]] SolverPdlpGpu* clone() const override;
    SolverPdlpGpu(const SolverPdlpGpu& copy) = default;
    SolverPdlpGpu& operator=(const SolverPdlpGpu& other) = delete;

    ~SolverPdlpGpu() override = default;

    std::string get_solver_name() const override
    {
        return name_;
    }

    /**
     * @brief Returns true if at least one CUDA device can be used
     */
    static bool is_cuda_device_available();

    /*************************************************************************************************
    -----------------------------    Methods to solve the problem
    ---------------------------------
    *************************************************************************************************/

public:
    int solve_lp() override;
    int solve_mip() override;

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
