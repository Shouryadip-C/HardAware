#!/usr/bin/env bash
# Compile a .hw program for HAWK-M0 and run it on the host simulator.
#   scripts/run-hawk.sh prog.hw [stimulus.stim] [until, e.g. 2s]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
HW=${HARDAWARE:-$ROOT/target/debug/hardaware}
[ $# -ge 1 ] || { echo "usage: $0 prog.hw [stim] [until]" >&2; exit 2; }
out=$(mktemp -d)
[ "${KEEP:-}" = 1 ] && echo "build dir: $out" >&2 || trap 'rm -rf "$out"' EXIT
"$HW" build "$1" -o "$out" > /dev/null
gcc -std=c11 -Wall -Wextra -Werror -I"$ROOT/runtime/include" -I"$ROOT/runtime/hawk" \
    "$out/program.c" "$ROOT/runtime/hawk/hawk_runtime.c" -o "$out/prog"
export HW_UNTIL=${3:-2s}
if [ -n "${2:-}" ]; then export HW_STIM="$2"; fi
"$out/prog"
