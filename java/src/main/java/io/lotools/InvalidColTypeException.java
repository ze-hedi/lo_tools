package io.lotools;

/** An unknown column type. */
public class InvalidColTypeException extends SolverException {
    public InvalidColTypeException(String message) {
        super(message);
    }
}
