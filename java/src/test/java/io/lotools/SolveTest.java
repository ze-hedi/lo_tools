package io.lotools;

import static io.lotools.TestSupport.KNAPSACK_LP_OPTIMUM;
import static io.lotools.TestSupport.KNAPSACK_MIP_OPTIMUM;
import static io.lotools.TestSupport.KNAPSACK_MIP_PRIMALS;
import static io.lotools.TestSupport.SMALL_LP_DUALS;
import static io.lotools.TestSupport.SMALL_LP_OPTIMUM;
import static io.lotools.TestSupport.SMALL_LP_PRIMALS;
import static io.lotools.TestSupport.SMALL_LP_REDUCED_COSTS;
import static io.lotools.TestSupport.TRAITS;
import static io.lotools.TestSupport.assertClose;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.junit.jupiter.api.Assumptions.assumeTrue;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.stream.Stream;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.io.TempDir;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.Arguments;
import org.junit.jupiter.params.provider.MethodSource;

/** Solving, solutions, options, bases and presolve. */
class SolveTest {
    private static final SolverStatus OPTIMAL = SolverStatus.OPTIMAL;
    private final SolverFactory factory = new SolverFactory();

    @AfterEach
    void close() {
        factory.close();
    }

    private static double tol(String name) {
        return TRAITS.get(name).tol();
    }

    private static void assertValue(double expected, double actual, double tol) {
        assertEquals(expected, actual, tol * Math.max(1, Math.abs(expected)));
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void solveLp(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(SMALL_LP_OPTIMUM, s.getLpValue(), tol(name));
            LpSolution sol = s.getLpSol();
            assertClose(SMALL_LP_PRIMALS, sol.primals(), tol(name));
            assertClose(SMALL_LP_DUALS, sol.duals(), tol(name));
            assertClose(SMALL_LP_REDUCED_COSTS, sol.reducedCosts(), tol(name));
            assertClose(SMALL_LP_PRIMALS, s.getLpPrimals(), tol(name));
            assertTrue(s.getSplexNumOfIteLast() >= 0);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void solveBuiltModel(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            TestSupport.buildSmallLp(s);
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(SMALL_LP_OPTIMUM, s.getLpValue(), tol(name));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void maximize(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.chgObjDirection(false);
            assertEquals(OPTIMAL, s.solveLp());
            assertTrue(s.getLpValue() > SMALL_LP_OPTIMUM);
            s.chgObjDirection(true);
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(SMALL_LP_OPTIMUM, s.getLpValue(), tol(name));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void infeasible(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.chgBounds(new int[] {0}, "U", new double[] {0}); // x = 0 but x - y = 1, y >= 0
            SolverStatus status = s.solveLp();
            assertTrue(status == SolverStatus.INFEASIBLE || status == SolverStatus.INForUNBOUND,
                    status.toString());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void solveMip(String name) {
        try (Solver s = TestSupport.knapsack(factory, name)) {
            if (!TRAITS.get(name).mip()) {
                assertThrows(NotImplementedFeatureException.class, s::solveMip);
                return;
            }
            assertEquals(4, s.getNIntegerVars());
            assertEquals(OPTIMAL, s.solveMip());
            assertValue(KNAPSACK_MIP_OPTIMUM, s.getMipValue(), 1e-6);
            assertClose(KNAPSACK_MIP_PRIMALS, s.getMipSol(), 1e-6);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void lpRelaxation(String name) {
        try (Solver s = TestSupport.knapsack(factory, name)) {
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(KNAPSACK_LP_OPTIMUM, s.getLpValue(), tol(name));
        }
    }

    static Stream<Arguments> algorithms() {
        return TestSupport.solvers().flatMap(name -> Stream.of("DUAL", "BARRIER",
                "BARRIER_WO_CROSSOVER", "PDLP").map(algo -> Arguments.of(name, algo)));
    }

    @ParameterizedTest
    @MethodSource("algorithms")
    void algorithm(String name, String algorithm) {
        try (Solver s = factory.createSolver(name)) {
            s.setOutputLogLevel(0);
            if (!TRAITS.get(name).algorithms().contains(algorithm)) {
                assertThrows(InvalidSolverOptionException.class, () -> s.setAlgorithm(algorithm));
                return;
            }
            s.setAlgorithm(algorithm);
            TestSupport.buildSmallLp(s);
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(SMALL_LP_OPTIMUM, s.getLpValue(), tol(name));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void unknownAlgorithm(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            assertThrows(InvalidSolverOptionException.class, () -> s.setAlgorithm("SIMPLEX_PLEASE"));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void iterationLimit(String name) {
        assumeTrue(TRAITS.get(name).iterationLimit(), "no iteration limit");
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.setSimplexIter(0);
            assertNotEquals(OPTIMAL, s.solveLp());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void basis(String name, @TempDir Path tmp) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            assertEquals(OPTIMAL, s.solveLp());
            assumeTrue(TRAITS.get(name).basis(), "no basis");
            Basis basis = s.getBasis();
            assertEquals(3, basis.rows().length);
            assertEquals(3, basis.cols().length);
            s.writeBasis(tmp.resolve("b.bas"));
            s.readBasis(tmp.resolve("b.bas"));
            s.setBasis(basis.rows(), basis.cols());
            assertEquals(OPTIMAL, s.solveLp());
            assertValue(SMALL_LP_OPTIMUM, s.getLpValue(), 1e-6);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void presolve(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            if (!name.equals("XPRESS")) {
                assertThrows(NotImplementedFeatureException.class,
                        () -> s.markIndicesToKeepPresolve(new int[] {0}, new int[] {0}));
                assertThrows(NotImplementedFeatureException.class, s::presolveOnly);
                assertThrows(NotImplementedFeatureException.class, s::getPresolveMap);
                return;
            }
            s.markIndicesToKeepPresolve(new int[] {0}, new int[] {0});
            s.presolveOnly();
            PresolveMap map = s.getPresolveMap();
            assertEquals(s.getNrows(), map.rows().length);
            assertEquals(s.getNcols(), map.cols().length);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void logFile(String name, @TempDir Path tmp) {
        SolverLogManager log = new SolverLogManager(tmp.resolve("solver.log"));
        try (Solver s = factory.createSolver(name, SolverType.CONTINUOUS, log)) {
            TestSupport.buildSmallLp(s);
            assertEquals(OPTIMAL, s.solveLp());
            assertTrue(Files.exists(tmp.resolve("solver.log")));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void noDualsAfterMipOnWrappers(String name) {
        // popso and Sirius only give the primals of a MIP solve
        assumeTrue(List.of("POPSO", "SIRIUS").contains(name), "only popso and Sirius");
        try (Solver s = TestSupport.knapsack(factory, name)) {
            assertEquals(OPTIMAL, s.solveMip());
            assertEquals(4, s.getLpPrimals().length);
            assertThrows(GenericSolverException.class, s::getLpSol);
        }
    }
}
