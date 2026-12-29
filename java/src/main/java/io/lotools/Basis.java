package io.lotools;

/** The status of every row and column in the basis, with the solver's own codes. */
public record Basis(int[] rows, int[] cols) {
}
