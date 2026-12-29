package io.lotools;

/**
 * A slice of the matrix returned by getRows or getCols, in compressed format: the entries of the
 * k-th row (or column) are index[start[k]..start[k+1]) and values[start[k]..start[k+1]).
 */
public record Sparse(int[] start, int[] index, double[] values) {
}
