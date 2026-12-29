package io.lotools;

/** Column arrays of the wrong size. */
public class InvalidColSizeException extends SolverException {
    public InvalidColSizeException(String message) {
        super(message);
    }
}
