package io.lotools;

/** An unsupported solver option, such as an algorithm. */
public class InvalidSolverOptionException extends SolverException {
    public InvalidSolverOptionException(String message) {
        super(message);
    }
}
