# lo_tools Python bindings

The whole `SolverAbstract` / `SolverFactory` API, with the C++ method names.

```bash
cmake -S . -B build -DLO_TOOLS_PYTHON=ON -DCMAKE_PREFIX_PATH=<highs install>
cmake --build build
export PYTHONPATH=build/python
pytest python/tests          # or: ctest --test-dir build -R python
```

```python
import lo_tools

factory = lo_tools.SolverFactory()
print(factory.get_solvers_list())             # e.g. ['HIGHS', 'PDLP']
s = factory.create_solver("HIGHS", lo_tools.SolverType.CONTINUOUS)
s.set_output_log_level(0)
# add_cols(newcol, newnz, objx, mstart, mrwind, dmatval, bdl, bdu, col_names)
s.add_cols(2, 0, [-3, -2], [0, 0], [], [], [0, 0], [3, 1e20], ["x", "y"])
# add_rows(newrows, newnz, qrtype, rhs, range, mstart, mclind, dmatval, row_names)
s.add_rows(2, 4, "LL", [4, 6], [], [0, 2], [0, 1, 0, 1], [1, 1, 1, 3], ["c1", "c2"])
assert s.solve_lp() == lo_tools.SolverStatus.OPTIMAL
primals, duals, reduced_costs = s.get_lp_sol()
```

Conventions:
- pointer arguments take numpy arrays or lists; outputs are numpy arrays;
- char arrays (row, column and bound types) are strings, one character per entry: `"LGE"`;
- `[first, last]` ranges are inclusive; `get_rows` / `get_cols` return `(mstart, indices, values)`;
- C++ exceptions map to `lo_tools.SolverError` and its subclasses (`InvalidSolverNameError`, ...),
  `NotImplementedFeatureError` is a `NotImplementedError`.
