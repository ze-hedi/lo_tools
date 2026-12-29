package io.lotools;

/** A failure inside a solver, such as asking for a basis before any solve. */
public class GenericSolverException extends RuntimeException {
    public GenericSolverException(String message) {
        super(message);
    }
}
