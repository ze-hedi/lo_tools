package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.ValueLayout;
import java.nio.file.Path;

/** SolverConfig: a solver name, stored lowercase. Close it to free it. */
public final class SolverConfig extends NativeHandle {
    public SolverConfig(String name) {
        super(create(name), "lo_config_free");
    }

    private static MemorySegment create(String name) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_config_new", Mem.string(arena, name), out);
            return Mem.pointer(out);
        }
    }

    public String name() {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_config_name", pointer(), out);
            return Native.takeString(Mem.pointer(out));
        }
    }

    /** The file the solver saves the problem to, for save_prob/restore_prob. */
    public Path fileName(String problemName) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_config_file_name", pointer(), Mem.string(arena, problemName), out);
            return Path.of(Native.takeString(Mem.pointer(out)));
        }
    }

    /** SolverConfig::operator== on a name. */
    public boolean is(String name) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.intOut(arena);
            Native.call("lo_config_equals", pointer(), Mem.string(arena, name), out);
            return out.get(ValueLayout.JAVA_INT, 0) != 0;
        }
    }

    @Override
    public String toString() {
        return "SolverConfig('" + name() + "')";
    }
}
