package io.lotools;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.stream.Stream;

/** The test models of tests/data and what each solver supports, as in python/tests/conftest.py. */
final class TestSupport {
    static final Path DATA_DIR = Path.of(System.getProperty("lo_tools.test_data", "../tests/data"));
    static final double INF = 1e20;

    // small_lp.mps: min 2x + 3y + z s.t. c1: x + y + z >= 6, c2: x - y = 1, c3: 2 <= y + z <= 8
    static final double SMALL_LP_OPTIMUM = 7.0;
    static final double[] SMALL_LP_PRIMALS = {1.0, 0.0, 5.0};
    static final double[] SMALL_LP_DUALS = {1.0, 1.0, 0.0};
    static final double[] SMALL_LP_REDUCED_COSTS = {0.0, 3.0, 0.0};
    // knapsack.mps: binary knapsack, minimized as the negative of the value
    static final double KNAPSACK_MIP_OPTIMUM = -21.0;
    static final double[] KNAPSACK_MIP_PRIMALS = {0.0, 1.0, 1.0, 1.0};
    static final double KNAPSACK_LP_OPTIMUM = -22.0;

    record Traits(double tol, boolean mip, boolean basis, boolean iterationLimit,
                  List<String> algorithms) {
    }

    private static final List<String> SIMPLEX = List.of("DUAL", "BARRIER", "BARRIER_WO_CROSSOVER");
    static final Map<String, Traits> TRAITS = Map.of(
            "XPRESS", new Traits(1e-6, true, true, true, SIMPLEX),
            "HIGHS", new Traits(1e-6, true, true, true, SIMPLEX),
            "PDLP", new Traits(1e-3, true, false, true, List.of("PDLP")),
            "PDLP_GPU", new Traits(1e-3, false, false, true, List.of("PDLP")),
            "POPSO", new Traits(1e-6, true, true, false, List.of("DUAL", "BARRIER")),
            "SIRIUS", new Traits(1e-6, true, true, false, List.of("DUAL")));

    static final List<String> AVAILABLE =
            SolverLoader.getAvailableSolvers().stream().filter(TRAITS::containsKey).toList();

    private TestSupport() {
    }

    /** The source of the parameterized tests: every available solver. */
    static Stream<String> solvers() {
        return AVAILABLE.stream();
    }

    static Solver create(SolverFactory factory, String name) {
        Solver s = factory.createSolver(name, SolverType.INTEGER);
        s.setOutputLogLevel(0);
        return s;
    }

    static Solver smallLp(SolverFactory factory, String name) {
        Solver s = create(factory, name);
        s.readProbMps(DATA_DIR.resolve("small_lp.mps"));
        return s;
    }

    static Solver knapsack(SolverFactory factory, String name) {
        Solver s = create(factory, name);
        s.readProbMps(DATA_DIR.resolve("knapsack.mps"));
        return s;
    }

    /** Builds small_lp with addCols / addRows only. */
    static void buildSmallLp(Solver s) {
        s.addCols(3, 0, new double[] {2, 3, 1}, new int[] {0, 0, 0}, null, null,
                new double[] {0, 0, 1}, new double[] {10, 5, INF}, List.of("x", "y", "z"));
        s.addRows(3, 7, "GER", new double[] {6, 1, 8}, new double[] {0, 0, 6},
                new int[] {0, 3, 5}, new int[] {0, 1, 2, 0, 1, 1, 2},
                new double[] {1, 1, 1, 1, -1, 1, 1}, List.of("c1", "c2", "c3"));
    }

    static void assertClose(double[] expected, double[] actual, double tol) {
        assertEquals(expected.length, actual.length, "length");
        for (int i = 0; i < expected.length; i++) {
            assertEquals(expected[i], actual[i], tol * Math.max(1, Math.abs(expected[i])),
                    "entry " + i);
        }
    }

    /** The entries of the k-th row (or column) of a slice, as index -> value. */
    static Map<Integer, Double> entries(Sparse m, int k) {
        java.util.Map<Integer, Double> out = new java.util.TreeMap<>();
        for (int i = m.start()[k]; i < m.start()[k + 1]; i++) {
            out.put(m.index()[i], m.values()[i]);
        }
        return out;
    }
}
