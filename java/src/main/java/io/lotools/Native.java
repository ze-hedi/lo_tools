package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemoryLayout;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.MethodHandle;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Downcalls to liblo_tools_c (see capi/include/lo_tools_c.h).
 *
 * <p>The library is the file named by the system property {@code lo_tools.library}, otherwise
 * {@code liblo_tools_c.so} found on {@code java.library.path}. Every lo_* function returning an
 * lo_error goes through {@link #call}: its descriptor is derived from the Java argument types
 * (MemorySegment: pointer, Integer: int, Double: double) and the non-zero codes become exceptions.
 */
final class Native {
    private static final Linker LINKER = Linker.nativeLinker();
    private static final SymbolLookup LIBRARY = load();
    private static final ConcurrentHashMap<String, MethodHandle> HANDLES = new ConcurrentHashMap<>();

    private static final MethodHandle LAST_ERROR =
            handle("lo_last_error", FunctionDescriptor.of(ValueLayout.ADDRESS));
    private static final MethodHandle STRINGS_SIZE = handle("lo_strings_size",
            FunctionDescriptor.of(ValueLayout.JAVA_INT, ValueLayout.ADDRESS));
    private static final MethodHandle STRINGS_GET = handle("lo_strings_get",
            FunctionDescriptor.of(ValueLayout.ADDRESS, ValueLayout.ADDRESS, ValueLayout.JAVA_INT));

    private Native() {
    }

    private static SymbolLookup load() {
        String path = System.getProperty("lo_tools.library");
        if (path != null && !path.isEmpty()) {
            return SymbolLookup.libraryLookup(Path.of(path), Arena.global());
        }
        for (String dir : System.getProperty("java.library.path", "").split(":")) {
            Path candidate = Path.of(dir.isEmpty() ? "." : dir, "liblo_tools_c.so");
            if (candidate.toFile().exists()) {
                return SymbolLookup.libraryLookup(candidate, Arena.global());
            }
        }
        return SymbolLookup.libraryLookup("liblo_tools_c.so", Arena.global());
    }

    private static MethodHandle handle(String name, FunctionDescriptor descriptor) {
        MemorySegment symbol = LIBRARY.find(name)
                .orElseThrow(() -> new UnsatisfiedLinkError("lo_tools_c has no " + name));
        return LINKER.downcallHandle(symbol, descriptor);
    }

    private static MemoryLayout layout(Object arg) {
        return switch (arg) {
            case MemorySegment s -> ValueLayout.ADDRESS;
            case Integer i -> ValueLayout.JAVA_INT;
            case Double d -> ValueLayout.JAVA_DOUBLE;
            default -> throw new IllegalArgumentException("unsupported argument " + arg.getClass());
        };
    }

    /** Calls a void function such as lo_solver_free. */
    static void free(String name, MemorySegment handle) {
        MethodHandle h = HANDLES.computeIfAbsent(name,
                n -> handle(n, FunctionDescriptor.ofVoid(ValueLayout.ADDRESS)));
        try {
            h.invoke(handle);
        } catch (Throwable t) {
            throw new IllegalStateException(t);
        }
    }

    /** Calls a function returning an lo_error, and throws on failure. */
    static void call(String name, Object... args) {
        MethodHandle h = HANDLES.computeIfAbsent(name, n -> {
            MemoryLayout[] layouts = new MemoryLayout[args.length];
            for (int i = 0; i < args.length; i++) {
                layouts[i] = layout(args[i]);
            }
            return handle(n, FunctionDescriptor.of(ValueLayout.JAVA_INT, layouts));
        });
        int code;
        try {
            code = (int) h.invokeWithArguments(args);
        } catch (Throwable t) {
            throw new IllegalStateException("calling " + name, t);
        }
        if (code != 0) {
            throw error(code, lastError());
        }
    }

    private static String lastError() {
        try {
            return cString((MemorySegment) LAST_ERROR.invoke());
        } catch (Throwable t) {
            return "unknown error";
        }
    }

    static String cString(MemorySegment p) {
        return p.equals(MemorySegment.NULL) ? null : p.reinterpret(Long.MAX_VALUE).getString(0);
    }

    /** Reads then frees an lo_strings. */
    static List<String> takeStrings(MemorySegment list) {
        try {
            int n = (int) STRINGS_SIZE.invoke(list);
            List<String> out = new ArrayList<>(n);
            for (int i = 0; i < n; i++) {
                out.add(cString((MemorySegment) STRINGS_GET.invoke(list, i)));
            }
            return out;
        } catch (Throwable t) {
            throw new IllegalStateException(t);
        } finally {
            free("lo_strings_free", list);
        }
    }

    /** Reads then frees a char* returned by the library. */
    static String takeString(MemorySegment s) {
        try {
            return cString(s);
        } finally {
            free("lo_string_free", s);
        }
    }

    private static RuntimeException error(int code, String message) {
        return switch (code) {
            case 1 -> new InvalidStatusException(message);
            case 2 -> new InvalidRowSizeException(message);
            case 3 -> new InvalidColSizeException(message);
            case 4 -> new InvalidBoundTypeException(message);
            case 5 -> new InvalidColTypeException(message);
            case 6 -> new InvalidSolverOptionException(message);
            case 7 -> new InvalidSolverForCopyException(message);
            case 8 -> new InvalidSolverNameException(message);
            case 9 -> new SolverException(message);
            case 10 -> new GenericSolverException(message);
            case 11 -> new NotImplementedFeatureException(message);
            case 12 -> new IllegalArgumentException(message);
            default -> new RuntimeException(message);
        };
    }
}
