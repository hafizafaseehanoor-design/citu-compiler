#!/bin/sh
# Runs every test and compares the output with the expected files.
# Usage: sh tests/run_tests.sh   (or: make test)

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
PASS=0
FAIL=0

check() {
    if [ "$2" = "ok" ]; then
        PASS=$((PASS + 1))
        echo "PASS  $1"
    else
        FAIL=$((FAIL + 1))
        echo "FAIL  $1"
    fi
}

for src in "$ROOT"/examples/*.citu "$ROOT"/tests/valid/*.citu; do
    name=$(basename "$src" .citu)
    cp "$src" "$WORK/$name.citu"
    result=ok
    sh "$ROOT/run.sh" "$WORK/$name.citu" > /dev/null 2>&1 || result=bad
    for ext in tok ast sym sem err tac opt opt2; do
        cmp -s "$WORK/$name.$ext" "$ROOT/tests/expected/$name.$ext" || result=bad
    done
    check "$name" $result
done

for src in "$ROOT"/tests/errors/*.citu; do
    name=$(basename "$src" .citu)
    cp "$src" "$WORK/$name.citu"
    result=ok
    if sh "$ROOT/run.sh" "$WORK/$name.citu" > /dev/null 2> "$WORK/$name.out"; then
        result=bad
    fi
    cmp -s "$WORK/$name.out" "$ROOT/tests/errors/$name.expected" || result=bad
    check "$name" $result
done

rm -rf "$WORK"
echo "$PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
