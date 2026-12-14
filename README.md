# Citu Compiler

A compiler for Citu, a small C-like language with Roman Urdu keywords.

Student Name: Faseeha Noor

Student ID: bscs23207

## Status

| Phase | Part                        | Status      |
| ----- | --------------------------- | ----------- |
| 1     | Language specification      | done        |
| 2     | Lexer and parser            | done        |
| 3     | Semantic analyzer           | not started |
| 4     | Intermediate code generator | not started |

## Build and Run

```
make
sh run.sh examples/program1_find_zero.citu
make test
```

This writes program1_find_zero.tok, program1_find_zero.ast and program1_find_zero.sym next to the source file.

## Documents

- doc/Phase1_Citu_Language_Specification.md
- doc/Phase2_Lexer_Parser.md
