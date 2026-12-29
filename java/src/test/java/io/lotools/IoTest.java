package io.lotools;

import static io.lotools.TestSupport.DATA_DIR;
import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.function.BiConsumer;
import java.util.stream.Stream;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.io.TempDir;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.MethodSource;

/** Reading and writing problems. */
class IoTest {
    private final SolverFactory factory = new SolverFactory();

    @AfterEach
    void close() {
        factory.close();
    }

    private Solver reread(String name, BiConsumer<Solver, Path> reader, Path path) {
        Solver other = TestSupport.create(factory, name);
        reader.accept(other, path);
        return other;
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void readLpMatchesMps(String name) {
        try (Solver mps = TestSupport.smallLp(factory, name);
             Solver lp = reread(name, Solver::readProbLp, DATA_DIR.resolve("small_lp.lp"))) {
            assertEquals(3, lp.getNcols());
            assertEquals(3, lp.getNrows());
            assertEquals(7, lp.getNelems());
            assertArrayEquals(mps.getObj(0, 2), lp.getObj(0, 2));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void writeAndReadBack(String name, @TempDir Path tmp) throws IOException {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.writeProbMps(tmp.resolve("p.mps"));
            s.writeProbLp(tmp.resolve("p.lp"));
            s.saveProb(tmp.resolve("saved"));
            try (Solver mps = reread(name, Solver::readProbMps, tmp.resolve("p.mps"))) {
                assertEquals(3, mps.getNcols());
                assertEquals(7, mps.getNelems());
                assertArrayEquals(s.getRhs(0, 2), mps.getRhs(0, 2));
            }
            // LP writers may reorder or split rows: compare the optimum
            try (Solver lp = reread(name, Solver::readProbLp, tmp.resolve("p.lp"))) {
                assertEquals(3, lp.getNcols());
                assertEquals(SolverStatus.OPTIMAL, lp.solveLp());
                assertEquals(TestSupport.SMALL_LP_OPTIMUM, lp.getLpValue(),
                        TestSupport.TRAITS.get(name).tol() * TestSupport.SMALL_LP_OPTIMUM);
            }
            Path saved;
            try (Stream<Path> files = Files.list(tmp)) {
                saved = files.filter(f -> f.getFileName().toString().startsWith("saved"))
                        .findFirst().orElseThrow();
            }
            try (Solver restored = reread(name, Solver::restoreProb, saved)) {
                assertEquals(3, restored.getNcols());
            }
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void readMissingFileThrows(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            assertThrows(RuntimeException.class,
                    () -> s.readProbMps(DATA_DIR.resolve("does_not_exist.mps")));
        }
    }
}
