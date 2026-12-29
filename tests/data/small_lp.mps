* min 2x + 3y + z  s.t.  c1: x + y + z >= 6,  c2: x - y = 1,  c3: 2 <= y + z <= 8
*                        0 <= x <= 10, 0 <= y <= 5, z >= 1
* optimum 7 at x = 1, y = 0, z = 5; duals (1, 1, 0), reduced costs (0, 3, 0)
NAME          small_lp
ROWS
 N  obj
 G  c1
 E  c2
 L  c3
COLUMNS
    x         obj       2              c1        1
    x         c2        1
    y         obj       3              c1        1
    y         c2        -1             c3        1
    z         obj       1              c1        1
    z         c3        1
RHS
    rhs       c1        6              c2        1
    rhs       c3        8
RANGES
    rng       c3        6
BOUNDS
 UP bnd       x         10
 UP bnd       y         5
 LO bnd       z         1
ENDATA
