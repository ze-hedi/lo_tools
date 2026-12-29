package io.lotools;

import static io.lotools.TestSupport.INF;
import static io.lotools.TestSupport.assertClose;
import static io.lotools.TestSupport.entries;
import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.List;
import java.util.Map;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.MethodSource;

/** Building, reading and modifying a model through Solver. */
class ModelTest {
    private final SolverFactory factory = new SolverFactory();

    @AfterEach
    void close() {
        factory.close();
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void problemName(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            s.setProblemName("my_problem");
            assertEquals("my_problem", s.getProblemName());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void emptySolver(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            assertEquals(0, s.getNcols());
            assertEquals(0, s.getNrows());
            assertEquals(0, s.getNelems());
            assertEquals(0, s.getNIntegerVars());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void buildMatchesMps(String name) {
        try (Solver built = TestSupport.create(factory, name);
             Solver mps = TestSupport.smallLp(factory, name)) {
            TestSupport.buildSmallLp(built);
            assertEquals(3, built.getNcols());
            assertEquals(3, built.getNrows());
            assertEquals(7, built.getNelems());
            assertArrayEquals(mps.getObj(0, 2), built.getObj(0, 2));
            assertArrayEquals(mps.getLb(0, 2), built.getLb(0, 2));
            assertArrayEquals(mps.getUb(0, 2), built.getUb(0, 2));
            assertEquals(mps.getRowType(0, 2), built.getRowType(0, 2));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void columnsData(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            assertArrayEquals(new double[] {2, 3, 1}, s.getObj(0, 2));
            assertArrayEquals(new double[] {3, 1}, s.getObj(1, 2));
            assertArrayEquals(new double[] {0, 0, 1}, s.getLb(0, 2));
            assertArrayEquals(new double[] {10, 5}, s.getUb(0, 1));
            assertTrue(s.getUb(2, 2)[0] >= INF);
            assertEquals("CCC", s.getColType(0, 2));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void rowsData(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            assertEquals("GER", s.getRowType(0, 2));
            assertArrayEquals(new double[] {6, 1, 8}, s.getRhs(0, 2));
            assertEquals(6.0, s.getRhsRange(2, 2)[0], 1e-12);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void rowsMatrix(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            Sparse rows = s.getRows(0, 2);
            assertArrayEquals(new int[] {0, 3, 5, 7}, rows.start());
            assertEquals(Map.of(0, 1.0, 1, 1.0, 2, 1.0), entries(rows, 0));
            assertEquals(Map.of(0, 1.0, 1, -1.0), entries(rows, 1));
            assertEquals(Map.of(1, 1.0, 2, 1.0), entries(rows, 2));
            Sparse one = s.getRows(1, 1);
            assertArrayEquals(new int[] {0, 2}, one.start());
            assertEquals(2, one.index().length);
            assertEquals(2, one.values().length);
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void colsMatrix(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            Sparse cols = s.getCols(0, 2);
            assertArrayEquals(new int[] {0, 2, 5, 7}, cols.start());
            assertEquals(Map.of(0, 1.0, 1, 1.0), entries(cols, 0));
            assertEquals(Map.of(0, 1.0, 1, -1.0, 2, 1.0), entries(cols, 1));
            assertEquals(Map.of(0, 1.0, 2, 1.0), entries(cols, 2));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void names(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            assertEquals(List.of("x", "y", "z"), s.getColNames());
            assertEquals(List.of("c1", "c2", "c3"), s.getRowNames());
            assertEquals(List.of("y", "z"), s.getColNames(1, 2));
            assertEquals(List.of("c1"), s.getRowNames(0, 0));
            assertEquals(2, s.getColIndex("z"));
            assertEquals(1, s.getRowIndex("c2"));
            s.chgColName(0, "xx");
            s.chgRowName(0, "cc1");
            s.addName(2, "zz", 2);
            s.addName(1, "cc3", 2);
            assertEquals(List.of("xx", "y", "zz"), s.getColNames());
            assertEquals(List.of("cc1", "c2", "cc3"), s.getRowNames());
            s.addNames(2, List.of("a", "b"), 0, 1);
            assertEquals(List.of("a", "b"), s.getColNames(0, 1));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void addColsWithMatrix(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.addCols(1, 2, new double[] {5}, new int[] {0}, new int[] {0, 2}, new double[] {1, 2},
                    new double[] {0}, new double[] {7}, List.of("w"));
            assertEquals(4, s.getNcols());
            assertEquals(9, s.getNelems());
            assertEquals(Map.of(0, 1.0, 2, 2.0), entries(s.getCols(3, 3), 0));
            assertEquals(List.of("w"), s.getColNames(3, 3));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void addWithoutNames(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            s.addCols(2, 0, new double[] {1, 2}, new int[] {0, 0}, null, null, new double[2],
                    new double[] {4, 4});
            s.addRows(1, 2, "L", new double[] {3}, null, new int[] {0}, new int[] {0, 1},
                    new double[] {1, 1});
            assertEquals(2, s.getNcols());
            assertEquals(1, s.getNrows());
            assertEquals(2, s.getNelems());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void sizeChecks(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            IllegalArgumentException e = assertThrows(IllegalArgumentException.class,
                    () -> s.addCols(2, 0, new double[] {1, 2}, new int[] {0, 0}, null, null,
                            new double[] {0}, new double[] {1, 1}));
            assertTrue(e.getMessage().contains("bdl"));
            e = assertThrows(IllegalArgumentException.class,
                    () -> s.addRows(1, 0, "LL", new double[] {1}, null, new int[] {0}, null, null));
            assertTrue(e.getMessage().contains("qrtype"));
            e = assertThrows(IllegalArgumentException.class, () -> s.getObj(2, 1));
            assertTrue(e.getMessage().contains("last"));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void delete(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.delRows(0, 0);
            assertEquals(List.of("c2", "c3"), s.getRowNames());
            s.delCols(1, 2);
            assertEquals(List.of("x"), s.getColNames());
            assertEquals(1, s.getNelems());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void objective(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.chgObj(new int[] {0, 2}, new double[] {4, 5});
            assertArrayEquals(new double[] {4, 3, 5}, s.getObj(0, 2));
            s.setObj(new double[] {7, 8}, 1, 2);
            assertArrayEquals(new double[] {4, 7, 8}, s.getObj(0, 2));
            s.setObjToZero();
            assertArrayEquals(new double[] {0, 0, 0}, s.getObj(0, 2));
            assertThrows(IllegalArgumentException.class, () -> s.setObj(new double[] {1}, 0, 2));
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void boundsAndTypes(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.chgBounds(new int[] {0, 1, 2}, "LUB", new double[] {1, 4, 2});
            assertArrayEquals(new double[] {1, 0, 2}, s.getLb(0, 2));
            assertArrayEquals(new double[] {10, 4, 2}, s.getUb(0, 2));
            s.chgColType(new int[] {0, 1}, "IB");
            assertEquals("IBC", s.getColType(0, 2));
            assertEquals(2, s.getNIntegerVars());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void rhsAndCoefficients(String name) {
        try (Solver s = TestSupport.smallLp(factory, name)) {
            s.chgRhs(0, 7);
            s.chgRhsValues(new int[] {1, 2}, new double[] {2, 9});
            assertClose(new double[] {7, 2, 9}, s.getRhs(0, 2), 0);
            s.chgCoef(0, 0, 3);
            s.chgCoefs(new int[] {1, 2}, new int[] {2, 0}, new double[] {4, 5});
            Sparse rows = s.getRows(0, 2);
            assertEquals(3.0, entries(rows, 0).get(0));
            assertEquals(4.0, entries(rows, 1).get(2));
            assertEquals(5.0, entries(rows, 2).get(0));
            assertEquals(9, s.getNelems());
        }
    }

    @ParameterizedTest
    @MethodSource("io.lotools.TestSupport#solvers")
    void initAndFree(String name) {
        try (Solver s = TestSupport.create(factory, name)) {
            TestSupport.buildSmallLp(s);
            s.free();
            s.init();
            s.setOutputLogLevel(0);
            assertEquals(0, s.getNcols());
        }
    }
}
