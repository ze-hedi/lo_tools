package io.lotools;

import static org.junit.jupiter.api.Assertions.assertEquals;

import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.MethodSource;

/**
 * Threads and gap. In its own JVM (surefire reuseForks=false): HiGHS cannot change its thread
 * count once its thread pool has started.
 */
class SettingsTest {
    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void settings(String name) {
        try (SolverFactory factory = new SolverFactory(); Solver s = factory.createSolver(name)) {
            s.setThreads(1);
            s.setOptimalityGap(1e-6);
            s.setOutputLogLevel(0);
            TestSupport.buildSmallLp(s);
            assertEquals(SolverStatus.OPTIMAL, s.solveLp());
            assertEquals(TestSupport.SMALL_LP_OPTIMUM, s.getLpValue(),
                    TestSupport.TRAITS.get(name).tol() * TestSupport.SMALL_LP_OPTIMUM);
        }
    }
}
