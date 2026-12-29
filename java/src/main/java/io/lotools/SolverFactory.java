package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.ValueLayout;
import java.util.List;

/**
 * SolverFactory: creates solvers by name (XPRESS, CLP, CBC, COIN, HIGHS, PDLP, PDLP_GPU, POPSO,
 * SIRIUS) or from a SolverConfig. Every C++ create_solver overload has its createSolver one.
 */
public final class SolverFactory extends NativeHandle {
    private static final int DEFAULT_TYPE = -1;

    public SolverFactory() {
        super(create(), "lo_factory_free");
    }

    private static MemorySegment create() {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_factory_new", out);
            return Mem.pointer(out);
        }
    }

    public List<String> getSolversList() {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_factory_solvers_list", pointer(), out);
            return Native.takeStrings(Mem.pointer(out));
        }
    }

    public boolean isXpressAvailable() {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.intOut(arena);
            Native.call("lo_factory_is_xpress_available", pointer(), out);
            return out.get(ValueLayout.JAVA_INT, 0) != 0;
        }
    }

    private static MemorySegment logFile(Arena arena, SolverLogManager logManager) {
        if (logManager == null || logManager.logFilePath() == null) {
            return MemorySegment.NULL;
        }
        return Mem.string(arena, logManager.logFilePath().toString());
    }

    private Solver create(String function, MemorySegment key, int type, SolverLogManager log) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call(function, pointer(), key, type, logFile(arena, log), out);
            return Solver.take(out);
        }
    }

    private Solver create(String name, int type, SolverLogManager log) {
        try (Arena arena = Arena.ofConfined()) {
            return create("lo_factory_create_solver", Mem.string(arena, name), type, log);
        }
    }

    private Solver create(SolverConfig config, int type, SolverLogManager log) {
        return create("lo_factory_create_solver_from_config", config.pointer(), type, log);
    }

    public Solver createSolver(String name) {
        return create(name, DEFAULT_TYPE, null);
    }

    public Solver createSolver(String name, SolverLogManager logManager) {
        return create(name, DEFAULT_TYPE, logManager);
    }

    public Solver createSolver(String name, SolverType type) {
        return create(name, type.ordinal(), null);
    }

    public Solver createSolver(String name, SolverType type, SolverLogManager logManager) {
        return create(name, type.ordinal(), logManager);
    }

    public Solver createSolver(SolverConfig config) {
        return create(config, DEFAULT_TYPE, null);
    }

    public Solver createSolver(SolverConfig config, SolverType type) {
        return create(config, type.ordinal(), null);
    }

    public Solver createSolver(SolverConfig config, SolverLogManager logManager) {
        return create(config, DEFAULT_TYPE, logManager);
    }

    public Solver createSolver(SolverConfig config, SolverType type, SolverLogManager logManager) {
        return create(config, type.ordinal(), logManager);
    }

    /** A new solver of the same kind holding a copy of the model. */
    public static Solver copySolver(Solver toCopy) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_copy_solver", toCopy.pointer(), out);
            return Solver.take(out);
        }
    }
}
