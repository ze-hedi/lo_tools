package io.lotools;

import java.lang.foreign.MemorySegment;
import java.lang.ref.Cleaner;

/**
 * An object of liblo_tools_c, freed by close(); a Cleaner frees it as well when it becomes
 * unreachable without being closed.
 */
abstract class NativeHandle implements AutoCloseable {
    private static final Cleaner CLEANER = Cleaner.create();

    private final MemorySegment pointer;
    private final Cleaner.Cleanable cleanable;
    private boolean closed;

    NativeHandle(MemorySegment pointer, String freeFunction) {
        this.pointer = pointer;
        this.cleanable = CLEANER.register(this, () -> Native.free(freeFunction, pointer));
    }

    MemorySegment pointer() {
        if (closed) {
            throw new IllegalStateException(getClass().getSimpleName() + " is closed");
        }
        return pointer;
    }

    @Override
    public void close() {
        if (!closed) {
            closed = true;
            cleanable.clean();
        }
    }
}
