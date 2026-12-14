#!/bin/sh
# Runs the compiler phases on one Citu source file:
# lexer (.tok), parser (.ast and .sym), semantic analyzer (.sem and .err),
# intermediate code generator (.tac), optimizer (.opt), optimizers 1 and 2 (.opt2).
# Usage: sh run.sh examples/program1_find_zero.citu

if [ $# -ne 1 ]; then
    echo "Usage: sh run.sh <file.citu>"
    exit 2
fi

DIR=$(dirname "$0")
SRC="$1"
BASE="${SRC%.*}"

"$DIR/bin/citu_lexer" "$SRC" || exit 1
"$DIR/bin/citu_parser" "$BASE.tok" || exit 1
"$DIR/bin/citu_semantic" "$BASE.ast" || exit 1
"$DIR/bin/citu_codegen" "$BASE.sem" || exit 1
"$DIR/bin/citu_optimizer" "$BASE.tac" || exit 1
"$DIR/bin/citu_optimizer2" "$BASE.opt" || exit 1
