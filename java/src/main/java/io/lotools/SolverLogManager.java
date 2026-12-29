package io.lotools;

import java.nio.file.Path;

/**
 * SolverLogManager: the file the solver writes its log to. The default one has no file, the
 * solver then logs to the standard output.
 */
public record SolverLogManager(Path logFilePath) {
    public SolverLogManager() {
        this(null);
    }
}
