#!/usr/bin/env bash
# Runs bench_solvers (XPRESS, HIGHS, PDLP, PDLP_GPU, POPSO, SIRIUS) on every lp*.mps here, then plots the PNGs.
#   ./run_benchmarks.sh [eps=1e-6] [solvers=XPRESS,HIGHS,PDLP,PDLP_GPU,POPSO,SIRIUS]
set -euo pipefail

cd "$(dirname "$0")"
EPS="${1:-1e-6}"
SOLVERS="${2:-XPRESS,HIGHS,PDLP,PDLP_GPU,POPSO,SIRIUS}"
BENCH=../build/apps/bench_solvers

export XPAUTH_PATH="${XPAUTH_PATH:-$HOME/code/xpauth.xpr}"
export LD_LIBRARY_PATH="$HOME/miniconda3/lib:$HOME/code/sirius_install/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

for f in lp*.mps; do
    echo "== $f"
    timeout 1800 "$BENCH" "$f" "$EPS" "$SOLVERS" > "${f%.mps}.txt" 2> "${f%.mps}.log" || echo "   failed rc=$?"
    cat "${f%.mps}.txt"
done

python3 plot_results.py
