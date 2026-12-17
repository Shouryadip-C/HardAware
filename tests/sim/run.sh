#!/usr/bin/env bash
# Simulator trace tests.
# For each line of cases.txt: build (.hw via the compiler, or plain C), run on
# the HAWK simulator, compare stdout with tests/sim/golden/<name>.trace and
# the exit code with the expected one.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
HW=${HARDAWARE:-$ROOT/target/debug/hardaware}
CFLAGS="-std=c11 -Wall -Wextra -Werror -I$ROOT/runtime/include -I$ROOT/runtime/hawk"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
pass=0; fail=0
while read -r name kind src stim until want; do
    [[ -z "$name" || "$name" == \#* ]] && continue
    d="$tmp/$name"; mkdir -p "$d"
    if [ "$kind" = hw ]; then
        "$HW" build "$ROOT/$src" -o "$d" > /dev/null 2> "$d/err" || { echo "FAIL $name: compiler error"; cat "$d/err"; fail=$((fail+1)); continue; }
        prog_c="$d/program.c"
    else
        prog_c="$ROOT/$src"
    fi
    gcc $CFLAGS "$prog_c" "$ROOT/runtime/hawk/hawk_runtime.c" -o "$d/prog" 2> "$d/err" || { echo "FAIL $name: gcc"; cat "$d/err"; fail=$((fail+1)); continue; }
    if [ "$stim" = - ]; then unset HW_STIM; else export HW_STIM="$ROOT/$stim"; fi
    HW_UNTIL=$until "$d/prog" > "$d/trace"; code=$?
    golden="$ROOT/tests/sim/golden/$name.trace"
    if [ "${BLESS:-}" = 1 ]; then cp "$d/trace" "$golden"; fi
    if [ "$code" != "$want" ]; then echo "FAIL $name: exit $code, expected $want"; tail -3 "$d/trace"; fail=$((fail+1));
    elif ! diff -u "$golden" "$d/trace" > "$d/diff"; then echo "FAIL $name: trace differs"; head -30 "$d/diff"; fail=$((fail+1));
    else pass=$((pass+1)); fi
done < "$ROOT/tests/sim/cases.txt"
echo "sim: $pass passed, $fail failed"
[ "$fail" = 0 ]
