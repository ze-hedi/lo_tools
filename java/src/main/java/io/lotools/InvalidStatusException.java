package io.lotools;

/** A solver call returned a non-zero status. */
public class InvalidStatusException extends SolverException {
    public InvalidStatusException(String message) {
        super(message);
    }
}
