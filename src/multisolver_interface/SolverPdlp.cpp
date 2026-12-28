#include "SolverPdlp.h"

/*************************************************************************************************
-----------------------------------    Constructor/Desctructor
--------------------------------
*************************************************************************************************/

SolverPdlp::SolverPdlp()
{
    _highs.setOptionValue("solver", "pdlp");
}

SolverPdlp::SolverPdlp(const SolverLogManager& log_manager):
    SolverHighs(log_manager)
{
    _highs.setOptionValue("solver", "pdlp");
}

SolverPdlp* SolverPdlp::clone() const
{
    return new SolverPdlp(*this);
}

/*************************************************************************************************
-------------------------    Methods to get solutions information
-----------------------------
*************************************************************************************************/
int SolverPdlp::get_splex_num_of_ite_last() const
{
    // No simplex: report the PDLP iterations
    return _highs.getInfo().pdlp_iteration_count;
}

/*************************************************************************************************
------------------------    Methods to set algorithm or logs levels
---------------------------
*************************************************************************************************/
void SolverPdlp::set_algorithm(const std::string& algo)
{
    if (algo != "PDLP")
    {
        throw InvalidSolverOptionException("set_algorithm : " + algo, LOGLOCATION);
    }
}

void SolverPdlp::set_simplex_iter(int iter)
{
    _highs.setOptionValue("pdlp_iteration_limit", iter);
}
