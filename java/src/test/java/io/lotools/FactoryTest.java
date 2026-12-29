package io.lotools;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.junit.jupiter.api.Assumptions.assumeTrue;

import java.nio.file.Path;
import java.util.List;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.MethodSource;

/** SolverLoader, SolverConfig, SolverLogManager and SolverFactory. */
class FactoryTest {
    private final SolverFactory factory = new SolverFactory();

    @AfterEach
    void close() {
        factory.close();
    }

    @Test
    void availableSolversAreSupported() {
        List<String> supported = SolverLoader.getSupportedSolvers();
        assertTrue(supported.containsAll(SolverLoader.getAvailableSolvers()));
        assertTrue(supported.contains("HIGHS") && supported.contains("PDLP"));
    }

    @Test
    void factoryListsAvailableSolvers() {
        assertEquals(SolverLoader.getAvailableSolvers(), factory.getSolversList());
        assertEquals(factory.getSolversList().contains("XPRESS"), factory.isXpressAvailable());
    }

    @Test
    void solverConfig() {
        try (SolverConfig config = new SolverConfig("HIGHS")) {
            assertEquals("highs", config.name());
            assertTrue(config.is("highs"));
            assertTrue(config.toString().contains("highs"));
            assertTrue(config.fileName("pb").toString().contains("pb"));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void createSolverEveryOverload(String name, @TempDir Path tmp) {
        SolverLogManager log = new SolverLogManager(tmp.resolve("solver.log"));
        assertEquals(tmp.resolve("solver.log"), log.logFilePath());
        SolverType continuous = SolverType.CONTINUOUS;
        try (SolverConfig config = new SolverConfig(name)) {
            List<Solver> solvers = List.of(
                    factory.createSolver(name),
                    factory.createSolver(name, log),
                    factory.createSolver(name, continuous),
                    factory.createSolver(name, continuous, log),
                    factory.createSolver(config),
                    factory.createSolver(config, continuous),
                    factory.createSolver(config, log),
                    factory.createSolver(config, continuous, log));
            for (Solver s : solvers) {
                assertEquals(name, s.getSolverName());
                assertTrue(s.getNumberOfInstances() >= 1);
                s.close();
            }
        }
    }

    @Test
    void defaultLogManager() {
        assertNull(new SolverLogManager().logFilePath());
    }

    @Test
    void unknownSolverThrows() {
        assertThrows(InvalidSolverNameException.class, () -> factory.createSolver("GUROBI"));
        assertThrows(RuntimeException.class,
                () -> factory.createSolver("GUROBI", SolverType.CONTINUOUS));
    }

    @Test
    void coinKeyNeedsCoinOr() {
        assumeTrue(TestSupport.AVAILABLE.contains("HIGHS"), "needs HIGHS");
        if (SolverLoader.getAvailableSolvers().contains("CLP")) {
            try (Solver lp = factory.createSolver("COIN", SolverType.CONTINUOUS);
                 Solver mip = factory.createSolver("COIN", SolverType.INTEGER)) {
                assertEquals("CLP", lp.getSolverName());
                assertEquals("CBC", mip.getSolverName());
            }
        } else {
            assertThrows(RuntimeException.class,
                    () -> factory.createSolver("COIN", SolverType.CONTINUOUS));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void copySolverAndClone(String name) {
        try (Solver smallLp = TestSupport.smallLp(factory, name);
             Solver copy = SolverFactory.copySolver(smallLp);
             Solver clone = smallLp.copy()) {
            for (Solver other : List.of(copy, clone)) {
                assertEquals(smallLp.getSolverName(), other.getSolverName());
                assertEquals(smallLp.getNcols(), other.getNcols());
                assertEquals(smallLp.getNrows(), other.getNrows());
                assertTrue(other.sameModel(smallLp));
            }
            copy.chgRhs(0, 100.0);
            assertArrayEquals(new double[] {6.0}, smallLp.getRhs(0, 0));
            assertFalse(copy.sameModel(smallLp));
        }
    }

    @Test
    void statusesAndZeroStatusCheck() {
        assertEquals(List.of("OPTIMAL", "INFEASIBLE", "UNBOUNDED", "INForUNBOUND", "UNKNOWN"),
                java.util.Arrays.stream(SolverStatus.values()).map(Enum::name).toList());
        Solver.zeroStatusCheck(0, "nothing", "here");
        InvalidStatusException e = assertThrows(InvalidStatusException.class,
                () -> Solver.zeroStatusCheck(3, "do something", "here"));
        assertTrue(e.getMessage().contains("invalid status 3"));
        assertThrows(SolverException.class, () -> Solver.zeroStatusCheck(1, "do something", "here"));
    }

    @Test
    void closedHandlesThrow() {
        assumeTrue(TestSupport.AVAILABLE.contains("HIGHS"), "needs HIGHS");
        Solver s = factory.createSolver("HIGHS");
        s.close();
        s.close(); // closing twice is fine
        assertThrows(IllegalStateException.class, s::getNcols);
    }
}
