#include "SolverPdlpGpu.h"

#include <cuda_runtime.h>

#include <algorithm>

extern "C"
{
#include "cupdlpx.h"
}

namespace
{
void check_cuda_device()
{
    if (!SolverPdlpGpu::is_cuda_device_available())
    {
        throw GenericSolverException(LOGLOCATION
                                     + "ERROR : PDLP_GPU solver requires a CUDA device, none found.");
    }
}
} // namespace

/*************************************************************************************************
-----------------------------------    Constructor/Desctructor
--------------------------------
*************************************************************************************************/

SolverPdlpGpu::SolverPdlpGpu()
{
    check_cuda_device();
}

SolverPdlpGpu::SolverPdlpGpu(const SolverLogManager& log_manager):
    SolverHighs(log_manager)
{
    check_cuda_device();
}

SolverPdlpGpu* SolverPdlpGpu::clone() const
{
    return new SolverPdlpGpu(*this);
}

bool SolverPdlpGpu::is_cuda_device_available()
{
    int count = 0;
    return cudaGetDeviceCount(&count) == cudaSuccess && count > 0;
}

/*************************************************************************************************
-----------------------------    Methods to solve the problem
---------------------------------
*************************************************************************************************/
int SolverPdlpGpu::solve_lp()
{
    // Integrality is ignored: the continuous relaxation is solved, as XPRSlpoptimize does
    HighsLp lp = _highs.getLp();
    lp.a_matrix_.ensureRowwise();

    matrix_desc_t matrix;
    matrix.m = lp.num_row_;
    matrix.n = lp.num_col_;
    matrix.fmt = matrix_csr;
    matrix.data.csr.nnz = static_cast<int>(lp.a_matrix_.value_.size());
    matrix.data.csr.row_ptr = lp.a_matrix_.start_.data();
    matrix.data.csr.col_ind = lp.a_matrix_.index_.data();
    matrix.data.csr.vals = lp.a_matrix_.value_.data();

    const objective_sense_t sense = lp.sense_ == ObjSense::kMaximize ? OBJECTIVE_SENSE_MAXIMIZE
                                                                     : OBJECTIVE_SENSE_MINIMIZE;
    lp_problem_t* problem = create_lp_problem(lp.col_cost_.data(),
                                              &matrix,
                                              lp.row_lower_.data(),
                                              lp.row_upper_.data(),
                                              lp.col_lower_.data(),
                                              lp.col_upper_.data(),
                                              &lp.offset_,
                                              &sense);
    if (problem == nullptr)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : cuPDLPx could not build the problem.");
    }

    pdhg_parameters_t params;
    set_default_parameters(&params);
    params.verbose = _verbose;
    params.termination_criteria.eps_optimal_relative = _eps_optimal;
    params.termination_criteria.eps_feasible_relative = _eps_feasible;
    if (_iteration_limit > 0)
    {
        params.termination_criteria.iteration_limit = _iteration_limit;
    }

    cupdlpx_result_t* result = solve_lp_problem(problem, &params);
    lp_problem_free(problem);
    if (result == nullptr)
    {
        throw GenericSolverException(LOGLOCATION + "ERROR : cuPDLPx solve failed.");
    }

    _objective = result->primal_objective_value;
    _iterations = result->total_count;
    _primals.assign(result->primal_solution, result->primal_solution + lp.num_col_);
    _duals.assign(result->dual_solution, result->dual_solution + lp.num_row_);
    _reduced_costs.assign(result->reduced_cost, result->reduced_cost + lp.num_col_);

    int lp_status;
    switch (result->termination_reason)
    {
    case TERMINATION_REASON_OPTIMAL:
    case TERMINATION_REASON_FEAS_POLISH_SUCCESS:
        lp_status = OPTIMAL;
        break;
    case TERMINATION_REASON_PRIMAL_INFEASIBLE:
        lp_status = INFEASIBLE;
        break;
    case TERMINATION_REASON_DUAL_INFEASIBLE:
        lp_status = UNBOUNDED;
        break;
    case TERMINATION_REASON_INFEASIBLE_OR_UNBOUNDED:
        lp_status = INForUNBOUND;
        break;
    default:
        lp_status = UNKNOWN;
        std::cout << "Error : UNKNOWN PDLP_GPU STATUS IS : " << result->termination_reason
                  << std::endl;
    }
    cupdlpx_result_free(result);
    return lp_status;
}

int SolverPdlpGpu::solve_mip()
{
    throw NotImplementedFeatureSolverException("solve_mip: PDLP_GPU only solves LPs");
}

/*************************************************************************************************
-------------------------    Methods to get solutions information
-----------------------------
*************************************************************************************************/
void SolverPdlpGpu::get_basis(int*, int*) const
{
    throw NotImplementedFeatureSolverException("get_basis: PDLP_GPU computes no basis");
}

double SolverPdlpGpu::get_mip_value() const
{
    throw NotImplementedFeatureSolverException("get_mip_value: PDLP_GPU only solves LPs");
}

double SolverPdlpGpu::get_lp_value() const
{
    return _objective;
}

int SolverPdlpGpu::get_splex_num_of_ite_last() const
{
    // No simplex: report the PDHG iterations
    return _iterations;
}

void SolverPdlpGpu::get_lp_sol(double* primals, double* duals, double* reduced_costs) const
{
    if (primals != NULL)
    {
        std::ranges::copy(_primals, primals);
    }

    if (duals != NULL)
    {
        std::ranges::copy(_duals, duals);
    }

    if (reduced_costs != NULL)
    {
        std::ranges::copy(_reduced_costs, reduced_costs);
    }
}

void SolverPdlpGpu::get_mip_sol(double*)
{
    throw NotImplementedFeatureSolverException("get_mip_sol: PDLP_GPU only solves LPs");
}

/*************************************************************************************************
------------------------    Methods to set algorithm or logs levels
---------------------------
*************************************************************************************************/
void SolverPdlpGpu::set_output_log_level(int loglevel)
{
    _verbose = loglevel > 1;
}

void SolverPdlpGpu::set_algorithm(const std::string& algo)
{
    if (algo != "PDLP")
    {
        throw InvalidSolverOptionException("set_algorithm : " + algo, LOGLOCATION);
    }
}

void SolverPdlpGpu::set_threads(int)
{
}

void SolverPdlpGpu::set_optimality_gap(double gap)
{
    _eps_optimal = gap;
}

void SolverPdlpGpu::set_simplex_iter(int iter)
{
    _iteration_limit = iter;
}
