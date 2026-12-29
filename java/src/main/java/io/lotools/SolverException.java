package io.lotools;

/** An XpansionError of the C++ interface: the base of the Invalid*Exception classes. */
public class SolverException extends RuntimeException {
    public SolverException(String message) {
        super(message);
    }
}
