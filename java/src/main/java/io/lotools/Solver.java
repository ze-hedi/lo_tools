package io.lotools;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.ValueLayout;
import java.nio.file.Path;
import java.util.List;

/**
 * A SolverAbstract, created by {@link SolverFactory}. Methods are the C++ ones in camelCase.
 *
 * <p>Index ranges [first, last] are inclusive as in C++. Row, column and bound types are strings
 * with one character per entry ("LGE", "CIB"...). Optional arrays (range, the matrix of addCols...)
 * may be null or empty. Close the solver to free it.
 */
public final class Solver extends NativeHandle {
    Solver(MemorySegment pointer) {
        super(pointer, "lo_solver_free");
    }

    /** Wraps the lo_solver* written to out by a create or copy function. */
    static Solver take(MemorySegment out) {
        return new Solver(Mem.pointer(out));
    }

    private MemorySegment p() {
        return pointer();
    }

    private static void checkRange(int first, int last) {
        if (last < first) {
            throw new IllegalArgumentException("last must be >= first");
        }
    }

    private static void checkSize(int size, int expected, String what) {
        if (size != expected) {
            throw new IllegalArgumentException(
                    what + ": expected " + expected + " entries, got " + size);
        }
    }

    private static int length(double[] a) {
        return a == null ? 0 : a.length;
    }

    private static int length(int[] a) {
        return a == null ? 0 : a.length;
    }

    private int getInt(String function) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.intOut(arena);
            Native.call(function, p(), out);
            return out.get(ValueLayout.JAVA_INT, 0);
        }
    }

    private double getDouble(String function) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.doubleOut(arena);
            Native.call(function, p(), out);
            return out.get(ValueLayout.JAVA_DOUBLE, 0);
        }
    }

    private String getString(String function) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call(function, p(), out);
            return Native.takeString(Mem.pointer(out));
        }
    }

    private void withPath(String function, Path path) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call(function, p(), Mem.string(arena, path.toString()));
        }
    }

    private double[] getDoubles(String function, int first, int last) {
        checkRange(first, last);
        int n = last - first + 1;
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.doubles(arena, n);
            Native.call(function, p(), out, first, last);
            return Mem.toDoubles(out, n);
        }
    }

    private String getTypes(String function, int first, int last) {
        checkRange(first, last);
        int n = last - first + 1;
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = arena.allocate(n);
            Native.call(function, p(), out, first, last);
            return new String(out.toArray(ValueLayout.JAVA_BYTE),
                    java.nio.charset.StandardCharsets.US_ASCII);
        }
    }

    private Sparse getMatrix(String function, int first, int last) {
        checkRange(first, last);
        int size = getNelems();
        int n = last - first + 2;
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment start = Mem.ints(arena, n);
            MemorySegment index = Mem.ints(arena, size);
            MemorySegment values = Mem.doubles(arena, size);
            MemorySegment nels = Mem.intOut(arena);
            Native.call(function, p(), start, index, values, size, nels, first, last);
            int count = nels.get(ValueLayout.JAVA_INT, 0);
            return new Sparse(Mem.toInts(start, n), Mem.toInts(index, count),
                    Mem.toDoubles(values, count));
        }
    }

    private List<String> getNames(String function) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call(function, p(), out);
            return Native.takeStrings(Mem.pointer(out));
        }
    }

    private List<String> getNames(String function, int first, int last) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call(function, p(), first, last, out);
            return Native.takeStrings(Mem.pointer(out));
        }
    }

    // ---------------------------------------------------------------- Identity

    /** A copy of the solver and its model (SolverAbstract::clone). */
    public Solver copy() {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.pointerOut(arena);
            Native.call("lo_solver_clone", p(), out);
            return take(out);
        }
    }

    /** Whether both solvers hold the same model (SolverAbstract::operator==). */
    public boolean sameModel(Solver other) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.intOut(arena);
            Native.call("lo_solver_equals", p(), other.p(), out);
            return out.get(ValueLayout.JAVA_INT, 0) != 0;
        }
    }

    public int getNumberOfInstances() {
        return getInt("lo_solver_get_number_of_instances");
    }

    public String getSolverName() {
        return getString("lo_solver_get_solver_name");
    }

    /** The name of the problem, SolverAbstract::_name. */
    public String getProblemName() {
        return getString("lo_solver_get_problem_name");
    }

    public void setProblemName(String name) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_set_problem_name", p(), Mem.string(arena, name));
        }
    }

    /** Throws InvalidStatusException when status is not 0. */
    public static void zeroStatusCheck(int status, String actionFailed, String logLocation) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_zero_status_check", status, Mem.string(arena, actionFailed),
                    Mem.string(arena, logLocation));
        }
    }

    // ---------------------------------------------------------------- Inner structures

    public void init() {
        Native.call("lo_solver_init", p());
    }

    /** SolverAbstract::free: frees the problem, the solver stays usable after init(). */
    public void free() {
        Native.call("lo_solver_free_problem", p());
    }

    // ---------------------------------------------------------------- Reading and writing

    public void writeProbMps(Path filename) {
        withPath("lo_solver_write_prob_mps", filename);
    }

    public void writeProbLp(Path filename) {
        withPath("lo_solver_write_prob_lp", filename);
    }

    public void saveProb(Path filename) {
        withPath("lo_solver_save_prob", filename);
    }

    public void writeBasis(Path filename) {
        withPath("lo_solver_write_basis", filename);
    }

    public void readProbMps(Path filename) {
        withPath("lo_solver_read_prob_mps", filename);
    }

    public void readProbLp(Path filename) {
        withPath("lo_solver_read_prob_lp", filename);
    }

    public void restoreProb(Path filename) {
        withPath("lo_solver_restore_prob", filename);
    }

    public void readBasis(Path filename) {
        withPath("lo_solver_read_basis", filename);
    }

    public void setBasis(int[] rstatus, int[] cstatus) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_set_basis", p(), Mem.of(arena, rstatus), length(rstatus),
                    Mem.of(arena, cstatus), length(cstatus));
        }
    }

    // ---------------------------------------------------------------- Reading the model

    public int getNcols() {
        return getInt("lo_solver_get_ncols");
    }

    public int getNrows() {
        return getInt("lo_solver_get_nrows");
    }

    public int getNelems() {
        return getInt("lo_solver_get_nelems");
    }

    public int getNIntegerVars() {
        return getInt("lo_solver_get_n_integer_vars");
    }

    public double[] getObj(int first, int last) {
        return getDoubles("lo_solver_get_obj", first, last);
    }

    /** The rows [first, last] in compressed row format. */
    public Sparse getRows(int first, int last) {
        return getMatrix("lo_solver_get_rows", first, last);
    }

    public String getRowType(int first, int last) {
        return getTypes("lo_solver_get_row_type", first, last);
    }

    public double[] getRhs(int first, int last) {
        return getDoubles("lo_solver_get_rhs", first, last);
    }

    public double[] getRhsRange(int first, int last) {
        return getDoubles("lo_solver_get_rhs_range", first, last);
    }

    /** The columns [first, last] in compressed column format. */
    public Sparse getCols(int first, int last) {
        return getMatrix("lo_solver_get_cols", first, last);
    }

    public String getColType(int first, int last) {
        return getTypes("lo_solver_get_col_type", first, last);
    }

    public double[] getLb(int first, int last) {
        return getDoubles("lo_solver_get_lb", first, last);
    }

    public double[] getUb(int first, int last) {
        return getDoubles("lo_solver_get_ub", first, last);
    }

    private int getIndex(String function, String name) {
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment out = Mem.intOut(arena);
            Native.call(function, p(), Mem.string(arena, name), out);
            return out.get(ValueLayout.JAVA_INT, 0);
        }
    }

    public int getRowIndex(String name) {
        return getIndex("lo_solver_get_row_index", name);
    }

    public int getColIndex(String name) {
        return getIndex("lo_solver_get_col_index", name);
    }

    public List<String> getRowNames() {
        return getNames("lo_solver_get_row_names");
    }

    public List<String> getRowNames(int first, int last) {
        return getNames("lo_solver_get_row_names_range", first, last);
    }

    public List<String> getColNames() {
        return getNames("lo_solver_get_col_names");
    }

    public List<String> getColNames(int first, int last) {
        return getNames("lo_solver_get_col_names_range", first, last);
    }

    // ---------------------------------------------------------------- Modifying the model

    public void setObjToZero() {
        Native.call("lo_solver_set_obj_to_zero", p());
    }

    public void setObj(double[] obj, int first, int last) {
        checkRange(first, last);
        checkSize(length(obj), last - first + 1, "obj");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_set_obj", p(), Mem.of(arena, obj), first, last);
        }
    }

    public void delRows(int first, int last) {
        Native.call("lo_solver_del_rows", p(), first, last);
    }

    public void delCols(int first, int last) {
        Native.call("lo_solver_del_cols", p(), first, last);
    }

    private static void checkStarts(int[] mstart, int n) {
        int size = length(mstart);
        if (size != n && size != n + 1) {
            throw new IllegalArgumentException("mstart: expected " + n + " or " + (n + 1)
                    + " entries, got " + size);
        }
    }

    private static void checkNames(List<String> names, int n) {
        if (names != null && !names.isEmpty()) {
            checkSize(names.size(), n, "names");
        }
    }

    /**
     * Adds rows in compressed row format; qrtype has one of 'L', 'G', 'E', 'R', 'N' per row and
     * range may be null.
     */
    public void addRows(int newrows, int newnz, String qrtype, double[] rhs, double[] range,
                        int[] mstart, int[] mclind, double[] dmatval, List<String> rowNames) {
        checkSize(qrtype.length(), newrows, "qrtype");
        checkSize(length(rhs), newrows, "rhs");
        if (length(range) != 0) {
            checkSize(length(range), newrows, "range");
        }
        checkStarts(mstart, newrows);
        checkSize(length(mclind), newnz, "mclind");
        checkSize(length(dmatval), newnz, "dmatval");
        checkNames(rowNames, newrows);
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_add_rows", p(), newrows, newnz, Mem.chars(arena, qrtype),
                    Mem.of(arena, rhs), Mem.of(arena, range), Mem.of(arena, mstart),
                    Mem.of(arena, mclind), Mem.of(arena, dmatval), Mem.strings(arena, rowNames),
                    rowNames == null ? 0 : rowNames.size());
        }
    }

    public void addRows(int newrows, int newnz, String qrtype, double[] rhs, double[] range,
                        int[] mstart, int[] mclind, double[] dmatval) {
        addRows(newrows, newnz, qrtype, rhs, range, mstart, mclind, dmatval, List.of());
    }

    /** Adds columns in compressed column format; mrwind and dmatval may be null when newnz is 0. */
    public void addCols(int newcol, int newnz, double[] objx, int[] mstart, int[] mrwind,
                        double[] dmatval, double[] bdl, double[] bdu, List<String> colNames) {
        checkSize(length(objx), newcol, "objx");
        checkStarts(mstart, newcol);
        checkSize(length(mrwind), newnz, "mrwind");
        checkSize(length(dmatval), newnz, "dmatval");
        checkSize(length(bdl), newcol, "bdl");
        checkSize(length(bdu), newcol, "bdu");
        checkNames(colNames, newcol);
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_add_cols", p(), newcol, newnz, Mem.of(arena, objx),
                    Mem.of(arena, mstart), Mem.of(arena, mrwind), Mem.of(arena, dmatval),
                    Mem.of(arena, bdl), Mem.of(arena, bdu), Mem.strings(arena, colNames),
                    colNames == null ? 0 : colNames.size());
        }
    }

    public void addCols(int newcol, int newnz, double[] objx, int[] mstart, int[] mrwind,
                        double[] dmatval, double[] bdl, double[] bdu) {
        addCols(newcol, newnz, objx, mstart, mrwind, dmatval, bdl, bdu, List.of());
    }

    /** Names row (type 1) or column (type 2) number indice. */
    public void addName(int type, String name, int indice) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_add_name", p(), type, Mem.string(arena, name), indice);
        }
    }

    /** Names rows (type 1) or columns (type 2) first to end. */
    public void addNames(int type, List<String> names, int first, int end) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_add_names", p(), type, Mem.strings(arena, names), names.size(),
                    first, end);
        }
    }

    public void chgObj(int[] mindex, double[] obj) {
        checkSize(length(obj), length(mindex), "obj");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_obj", p(), Mem.of(arena, mindex), Mem.of(arena, obj),
                    length(mindex));
        }
    }

    public void chgObjDirection(boolean minimize) {
        Native.call("lo_solver_chg_obj_direction", p(), minimize ? 1 : 0);
    }

    /** qbtype has one of 'L' (lower), 'U' (upper), 'B' (both) per index. */
    public void chgBounds(int[] mindex, String qbtype, double[] bnd) {
        checkSize(qbtype.length(), length(mindex), "qbtype");
        checkSize(length(bnd), length(mindex), "bnd");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_bounds", p(), Mem.of(arena, mindex),
                    Mem.chars(arena, qbtype), Mem.of(arena, bnd), length(mindex));
        }
    }

    /** qctype has one of 'C', 'I', 'B' per index. */
    public void chgColType(int[] mindex, String qctype) {
        checkSize(qctype.length(), length(mindex), "qctype");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_col_type", p(), Mem.of(arena, mindex),
                    Mem.chars(arena, qctype), length(mindex));
        }
    }

    public void chgRhs(int idRow, double val) {
        Native.call("lo_solver_chg_rhs", p(), idRow, val);
    }

    public void chgRhsValues(int[] idRows, double[] vals) {
        checkSize(length(vals), length(idRows), "vals");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_rhs_values", p(), Mem.of(arena, idRows),
                    Mem.of(arena, vals), length(idRows));
        }
    }

    public void chgCoef(int idRow, int idCol, double val) {
        Native.call("lo_solver_chg_coef", p(), idRow, idCol, val);
    }

    public void chgCoefs(int[] idRows, int[] idCols, double[] vals) {
        checkSize(length(idCols), length(idRows), "idCols");
        checkSize(length(vals), length(idRows), "vals");
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_coefs", p(), Mem.of(arena, idRows), Mem.of(arena, idCols),
                    Mem.of(arena, vals), length(idRows));
        }
    }

    public void chgRowName(int idRow, String name) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_row_name", p(), idRow, Mem.string(arena, name));
        }
    }

    public void chgColName(int idCol, String name) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_chg_col_name", p(), idCol, Mem.string(arena, name));
        }
    }

    // ---------------------------------------------------------------- Solving and solutions

    public SolverStatus solveLp() {
        return SolverStatus.of(getInt("lo_solver_solve_lp"));
    }

    public SolverStatus solveMip() {
        return SolverStatus.of(getInt("lo_solver_solve_mip"));
    }

    public Basis getBasis() {
        int nrows = getNrows();
        int ncols = getNcols();
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment rows = Mem.ints(arena, nrows);
            MemorySegment cols = Mem.ints(arena, ncols);
            Native.call("lo_solver_get_basis", p(), rows, cols);
            return new Basis(Mem.toInts(rows, nrows), Mem.toInts(cols, ncols));
        }
    }

    public double getMipValue() {
        return getDouble("lo_solver_get_mip_value");
    }

    public double getLpValue() {
        return getDouble("lo_solver_get_lp_value");
    }

    public int getSplexNumOfIteLast() {
        return getInt("lo_solver_get_splex_num_of_ite_last");
    }

    /** Primals, duals and reduced costs of the last LP solve. */
    public LpSolution getLpSol() {
        int nrows = getNrows();
        int ncols = getNcols();
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment primals = Mem.doubles(arena, ncols);
            MemorySegment duals = Mem.doubles(arena, nrows);
            MemorySegment reducedCosts = Mem.doubles(arena, ncols);
            Native.call("lo_solver_get_lp_sol", p(), primals, duals, reducedCosts);
            return new LpSolution(Mem.toDoubles(primals, ncols), Mem.toDoubles(duals, nrows),
                    Mem.toDoubles(reducedCosts, ncols));
        }
    }

    /** Only the primals of the last LP solve, which some solvers give after a MIP solve too. */
    public double[] getLpPrimals() {
        int ncols = getNcols();
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment primals = Mem.doubles(arena, ncols);
            Native.call("lo_solver_get_lp_sol", p(), primals, MemorySegment.NULL,
                    MemorySegment.NULL);
            return Mem.toDoubles(primals, ncols);
        }
    }

    public double[] getMipSol() {
        int ncols = getNcols();
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment primals = Mem.doubles(arena, ncols);
            Native.call("lo_solver_get_mip_sol", p(), primals);
            return Mem.toDoubles(primals, ncols);
        }
    }

    // ---------------------------------------------------------------- Options

    public void setOutputLogLevel(int loglevel) {
        Native.call("lo_solver_set_output_log_level", p(), loglevel);
    }

    /** DUAL, BARRIER, BARRIER_WO_CROSSOVER or PDLP, depending on the solver. */
    public void setAlgorithm(String algo) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_set_algorithm", p(), Mem.string(arena, algo));
        }
    }

    public void setThreads(int nThreads) {
        Native.call("lo_solver_set_threads", p(), nThreads);
    }

    public void setOptimalityGap(double gap) {
        Native.call("lo_solver_set_optimality_gap", p(), gap);
    }

    public void setSimplexIter(int iter) {
        Native.call("lo_solver_set_simplex_iter", p(), iter);
    }

    // ---------------------------------------------------------------- Presolve

    public void markIndicesToKeepPresolve(int[] rowind, int[] colind) {
        try (Arena arena = Arena.ofConfined()) {
            Native.call("lo_solver_mark_indices_to_keep_presolve", p(), length(rowind),
                    length(colind), Mem.of(arena, rowind), Mem.of(arena, colind));
        }
    }

    public void presolveOnly() {
        Native.call("lo_solver_presolve_only", p());
    }

    public PresolveMap getPresolveMap() {
        int nrows = getNrows();
        int ncols = getNcols();
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment rows = Mem.ints(arena, nrows);
            MemorySegment cols = Mem.ints(arena, ncols);
            Native.call("lo_solver_get_presolve_map", p(), rows, cols);
            return new PresolveMap(Mem.toInts(rows, nrows), Mem.toInts(cols, ncols));
        }
    }
}
