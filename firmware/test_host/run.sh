#!/bin/bash
# Build and run every host test suite in parallel. Usage: test_host/run.sh [suite...]
cd "$(dirname "$0")" || exit 1
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
suites=("$@"); [ $# -eq 0 ] && for f in *.cpp; do suites+=("${f%.cpp}"); done
pids=()
for s in "${suites[@]}"; do
  { clang++ -std=c++17 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wno-deprecated-copy -I../lib/pluto/src -o "$out/$s" "$s.cpp" && "$out/$s"; } > "$out/$s.log" 2>&1 &
  pids+=($!)
done
bad=0
for i in "${!suites[@]}"; do
  if wait "${pids[$i]}"; then r=ok; else r=FAILED; bad=1; fi
  echo "== ${suites[$i]}: $r"; sort "$out/${suites[$i]}.log" | uniq -c | head -40
done
exit $bad
