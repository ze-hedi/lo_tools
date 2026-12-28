#pragma once

#include "SolverHighs.h"

/*!
 * \class class SolverPdlp
 * \brief Daughter class of SolverHighs running the HiGHS PDLP first-order LP solver on CPU
 *
 * The model is stored and edited by HiGHS, only the LP algorithm changes.
 * PDLP gives no simplex basis: get_basis throws.
 */
class SolverPdlp: public SolverHighs
{
public:
    const std::string name_ = "PDLP";

    /*************************************************************************************************
    -----------------------------------    Constructor/Desctructor
    --------------------------------
    *************************************************************************************************/

public:
    SolverPdlp();
    explicit SolverPdlp(const SolverLogManager& log_manager);

    [[nodiscard]] SolverPdlp* clone() const override;
    SolverPdlp(const SolverPdlp& copy) = default;
    SolverPdlp& operator=(const SolverPdlp& other) = delete;

    ~SolverPdlp() override = default;

    std::string get_solver_name() const override
    {
        return name_;
    }

    /*************************************************************************************************
    -------------------------    Methods to get solutions information
    -----------------------------
    *************************************************************************************************/

public:
    int get_splex_num_of_ite_last() const override;

    /*************************************************************************************************
    ------------------------    Methods to set algorithm or logs levels
    ---------------------------
    *************************************************************************************************/

public:
    void set_algorithm(const std::string& algo) override;
    void set_simplex_iter(int iter) override;
};
