package io.lotools;

/** The solution of the last LP solve. */
public record LpSolution(double[] primals, double[] duals, double[] reducedCosts) {
}
