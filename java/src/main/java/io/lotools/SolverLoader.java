package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.util.List;

/** SolverLoader: the solvers this build supports, and those that load here. */
public final class SolverLoader {
    private SolverLoader() {
    }

    private static List<String> list(String function) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call(function, out);
            return Native.takeStrings(Mem.pointer(out));
        }
    }

    /** The supported solvers whose library loads (XPRESS needs XPAUTH_PATH). */
    public static List<String> getAvailableSolvers() {
        return list("lo_available_solvers");
    }

    public static List<String> getSupportedSolvers() {
        return list("lo_supported_solvers");
    }
}
