package io.lotools;

/** SOLVER_STATUS, returned by the solves. */
public enum SolverStatus {
    OPTIMAL,
    INFEASIBLE,
    UNBOUNDED,
    INForUNBOUND,
    UNKNOWN;

    static SolverStatus of(int status) {
        SolverStatus[] values = values();
        return status >= 0 && status < values.length ? values[status] : UNKNOWN;
    }
}
