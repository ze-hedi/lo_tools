package io.lotools;

/** A feature the solver does not have, such as presolve outside Xpress. */
public class NotImplementedFeatureException extends UnsupportedOperationException {
    public NotImplementedFeatureException(String message) {
        super(message);
    }
}
