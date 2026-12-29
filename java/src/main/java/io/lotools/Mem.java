package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.ValueLayout;
import java.nio.charset.StandardCharsets;
import java.util.List;

/** Copies of Java arrays and strings in native memory; null or empty arrays are passed as NULL. */
final class Mem {
    private Mem() {
    }

    static MemorySegment of(Arena arena, double[] values) {
        return values == null || values.length == 0
                ? MemorySegment.NULL : arena.allocateFrom(ValueLayout.JAVA_DOUBLE, values);
    }

    static MemorySegment of(Arena arena, int[] values) {
        return values == null || values.length == 0
                ? MemorySegment.NULL : arena.allocateFrom(ValueLayout.JAVA_INT, values);
    }

    /** A char array with one character per entry, without the final '\0'. */
    static MemorySegment chars(Arena arena, String types) {
        if (types == null || types.isEmpty()) {
            return MemorySegment.NULL;
        }
        byte[] bytes = types.getBytes(StandardCharsets.US_ASCII);
        return arena.allocateFrom(ValueLayout.JAVA_BYTE, bytes);
    }

    static MemorySegment string(Arena arena, String s) {
        return arena.allocateFrom(s);
    }

    /** A const char* const* array. */
    static MemorySegment strings(Arena arena, List<String> names) {
        if (names == null || names.isEmpty()) {
            return MemorySegment.NULL;
        }
        MemorySegment array = arena.allocate(ValueLayout.ADDRESS, names.size());
        for (int i = 0; i < names.size(); i++) {
            array.setAtIndex(ValueLayout.ADDRESS, i, arena.allocateFrom(names.get(i)));
        }
        return array;
    }

    static MemorySegment pointerOut(Arena arena) {
        return arena.allocate(ValueLayout.ADDRESS);
    }

    static MemorySegment intOut(Arena arena) {
        return arena.allocate(ValueLayout.JAVA_INT);
    }

    static MemorySegment doubleOut(Arena arena) {
        return arena.allocate(ValueLayout.JAVA_DOUBLE);
    }

    static MemorySegment doubles(Arena arena, int n) {
        return arena.allocate(ValueLayout.JAVA_DOUBLE, Math.max(n, 1));
    }

    static MemorySegment ints(Arena arena, int n) {
        return arena.allocate(ValueLayout.JAVA_INT, Math.max(n, 1));
    }

    static double[] toDoubles(MemorySegment s, int n) {
        return n == 0 ? new double[0] : s.asSlice(0, 8L * n).toArray(ValueLayout.JAVA_DOUBLE);
    }

    static int[] toInts(MemorySegment s, int n) {
        return n == 0 ? new int[0] : s.asSlice(0, 4L * n).toArray(ValueLayout.JAVA_INT);
    }

    static MemorySegment pointer(MemorySegment out) {
        return out.get(ValueLayout.ADDRESS, 0);
    }
}
