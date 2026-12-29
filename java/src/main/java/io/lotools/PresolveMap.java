package io.lotools;

/** The index, in the presolved problem, of each row and column of the original problem. */
public record PresolveMap(int[] rows, int[] cols) {
}
