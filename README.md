# Citu Compiler

A compiler for Citu, a small C-like language with Roman Urdu keywords.

Student Name: Faseeha Noor

Student ID: bscs23207

## Status

| Phase | Part                        | Status |
| ----- | --------------------------- | ------ |
| 1     | Language specification      | done   |
| 2     | Lexer and parser            | done   |
| 3     | Semantic analyzer           | done   |
| 4     | Intermediate code generator | done   |
| 4     | Optimizer (Part 2)          | done   |

## Build and Run

```
make
sh run.sh examples/program1_find_zero.citu
make test
```

This writes program1_find_zero.tok, .ast, .sym, .sem, .err, .tac and .opt next to the source file.

## Documents

- doc/Phase1_Citu_Language_Specification.md
- doc/Phase2_Lexer_Parser.md
- doc/Phase3_Semantic_Analyzer.md
- doc/Phase4_Code_Generator.md
- doc/Phase4_Part2_Optimizer.md
