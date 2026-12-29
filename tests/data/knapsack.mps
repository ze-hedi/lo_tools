* max 8a + 11b + 6c + 4d  s.t.  cap: 5a + 7b + 4c + 3d <= 14,  a, b, c, d binary (minimized as its negative)
* MIP optimum -21 at (0, 1, 1, 1); LP relaxation -22 at (1, 1, 0.5, 0)
NAME          knapsack
ROWS
 N  obj
 L  cap
COLUMNS
    MARKER                 'MARKER'                 'INTORG'
    a         obj       -8             cap       5
    b         obj       -11            cap       7
    c         obj       -6             cap       4
    d         obj       -4             cap       3
    MARKER                 'MARKER'                 'INTEND'
RHS
    rhs       cap       14
BOUNDS
 UP bnd       a         1
 UP bnd       b         1
 UP bnd       c         1
 UP bnd       d         1
ENDATA
