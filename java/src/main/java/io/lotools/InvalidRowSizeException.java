package io.lotools;

/** Row arrays of the wrong size. */
public class InvalidRowSizeException extends SolverException {
    public InvalidRowSizeException(String message) {
        super(message);
    }
}
