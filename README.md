# lo_tools

One C++ interface (`SolverAbstract`, created by `SolverFactory`) over several LP/MILP solvers,
derived from antares-xpansion's multisolver interface, with C, Python and Java bindings.

## Solvers

Pick one by name with `SolverFactory().create_solver("HIGHS")`:

| Key | Solver | CMake option |
|---|---|---|
| `HIGHS` | HiGHS | `HIGHS` (ON) |
| `PDLP` | HiGHS's PDLP | `HIGHS` |
| `PDLP_GPU` | cuPDLPx on GPU (LP only) | `PDLP_GPU` (ON, needs CUDA) |
| `XPRESS` | FICO Xpress, loaded at runtime | — (needs `XPAUTH_PATH`) |
| `CLP`, `CBC`, `COIN` | COIN-OR (`COIN` picks Clp or Cbc by solver type) | `COIN_OR` |
| `POPSO` | popso | `POPSO` |
| `SIRIUS` | RTE's Sirius (binary MIPs only) | `SIRIUS` |

## Requirements

- CMake ≥ 3.20 and a C++20 compiler (gcc 13 in CI)
- HiGHS installed, found through `CMAKE_PREFIX_PATH` (CI uses v1.16.1)
- Optional: Sirius (`sirius_solver_ROOT`), popso, COIN-OR, CUDA + cuPDLPx, Xpress
- Python bindings: Python 3 dev headers, numpy, pytest
- Java binding: JDK 22+ and Maven

## Build and test

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/highs -DPDLP_GPU=OFF \
      -DSIRIUS=ON -Dsirius_solver_ROOT=/path/to/sirius \
      -DLO_TOOLS_PYTHON=ON -DLO_TOOLS_JAVA=ON
cmake --build build -j
LD_LIBRARY_PATH=/path/to/highs/lib:/path/to/sirius/lib ctest --test-dir build
```

Tests (GoogleTest, pytest, JUnit) run on every solver available at runtime.

## Layout

| Path | Content |
|---|---|
| `src/` | the multisolver interface and one `Solver*` class per solver |
| `apps/` | `solve_lp` (small example) and `bench_solvers` (time solvers on an MPS file) |
| `tests/` | C++ tests and the test models in `tests/data` |
| `capi/` | C interface `lo_tools_c` (`-DLO_TOOLS_C_API=ON`), error codes instead of exceptions |
| `python/` | pybind11 module `lo_tools` (`-DLO_TOOLS_PYTHON=ON`), see [python/README.md](python/README.md) |
| `java/` | Java binding over the C interface with FFM (`-DLO_TOOLS_JAVA=ON`), see [java/README.md](java/README.md) |

CI (`.github/workflows/ci.yml`) builds with gcc 13 on Ubuntu 24.04, with HiGHS, Sirius, Python and
Java, and runs all the tests.
