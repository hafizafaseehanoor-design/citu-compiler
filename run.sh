#!/bin/sh
# Runs the lexer and then the parser on one Citu source file.
# Usage: ./run.sh examples/program1_find_zero.citu

if [ $# -ne 1 ]; then
    echo "Usage: ./run.sh <file.citu>"
    exit 2
fi

DIR=$(dirname "$0")
SRC="$1"
TOK="${SRC%.*}.tok"

"$DIR/bin/citu_lexer" "$SRC" || exit 1
"$DIR/bin/citu_parser" "$TOK" || exit 1
