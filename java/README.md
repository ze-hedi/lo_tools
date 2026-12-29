# Java binding

The whole `SolverAbstract` and `SolverFactory` API in Java, package `io.lotools`. It calls the C
interface `lo_tools_c` (`capi/include/lo_tools_c.h`) through the Foreign Function & Memory API:
no JNI, no generated code.

## Build

Needs JDK 22+ and Maven. With `JAVA_HOME` pointing at the JDK:

```sh
JAVA_HOME=/path/to/jdk22 cmake -S . -B build -DHIGHS=ON -DLO_TOOLS_JAVA=ON
cmake --build build
ctest --test-dir build -R 'java|capi'
```

`-DLO_TOOLS_JAVA=ON` also builds `build/capi/liblo_tools_c.so` (`-DLO_TOOLS_C_API=ON`) and the jar
`build/java/target/lo-tools-0.1.0.jar`.

## Use

```java
import io.lotools.*;
import java.nio.file.Path;

try (SolverFactory factory = new SolverFactory();
     Solver solver = factory.createSolver("HIGHS", SolverType.CONTINUOUS)) {
    solver.setOutputLogLevel(0);
    solver.readProbMps(Path.of("tests/data/small_lp.mps"));
    if (solver.solveLp() == SolverStatus.OPTIMAL) {
        LpSolution sol = solver.getLpSol();
        System.out.println(solver.getLpValue() + " " + java.util.Arrays.toString(sol.primals()));
    }
}
```

Run with the library and native access enabled:

```sh
java --enable-native-access=ALL-UNNAMED -Dlo_tools.library=build/capi/liblo_tools_c.so \
     -cp build/java/target/lo-tools-0.1.0.jar:. MyApp
```

Without `-Dlo_tools.library`, `liblo_tools_c.so` is looked up on `java.library.path`, then by the
system loader. The solver libraries (HiGHS, Sirius...) must be on `LD_LIBRARY_PATH` as for C++.

## From C++ to Java

| C++ | Java |
|---|---|
| `std::shared_ptr<SolverAbstract>` | `Solver`, `AutoCloseable` (a `Cleaner` frees forgotten ones) |
| `create_solver(...)`, 8 overloads | `createSolver(...)`, the same 8 |
| `snake_case` methods | `camelCase`: `solve_lp` → `solveLp`, `get_lp_sol` → `getLpSol` |
| `double*`/`int*` inputs | `double[]`/`int[]`; optional ones may be `null` |
| `char*` type arrays | `String`, one character per entry: `"GER"` |
| `get_rows`/`get_cols` | `Sparse(start, index, values)` |
| `get_lp_sol` | `LpSolution(primals, duals, reducedCosts)`, or `getLpPrimals()` alone |
| `get_basis`, `get_presolve_map` | `Basis(rows, cols)`, `PresolveMap(rows, cols)` |
| `clone()`, `operator==` | `copy()`, `sameModel(other)` |
| `SOLVER_TYPE`, `SOLVER_STATUS` | `SolverType`, `SolverStatus` |
| `SolverLogManager(path)` | `SolverLogManager(Path)` record |
| `_name` | `getProblemName()` / `setProblemName()` |

Exceptions: the `Invalid*Exception` classes extend `SolverException` (C++ `XpansionError`),
`GenericSolverException` is a `RuntimeException`, `NotImplementedFeatureException` an
`UnsupportedOperationException`; wrong array sizes throw `IllegalArgumentException` before any
native call.

## The C interface

`lo_tools_c.h` is usable from any language with a C FFI. Every function returns an `lo_error`
(`LO_OK` = 0) and writes its results to out parameters; `lo_last_error()` gives the message of the
last failure of the calling thread. No C++ exception crosses it.
