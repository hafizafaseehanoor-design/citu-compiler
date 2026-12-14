# Phase 3: Semantic Analyzer

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 1. Overview

The parser checks that a program follows the grammar. The semantic analyzer checks that the program also makes sense. For example, `x medalo 5;` is correct grammar, but it is wrong if `x` was never declared.

| Component         | Program           | Input                    | Output                   |
| ----------------- | ----------------- | ------------------------ | ------------------------ |
| Semantic analyzer | bin/citu_semantic | program.ast, program.sym | program.sem, program.err |

It reads the files written by the parser in Phase 2, as described in section 4.4 of the Phase 1 specification. It does not read the source code or the tokens.

Source files:

| File           | Contents                                                       |
| -------------- | -------------------------------------------------------------- |
| src/ast.h      | the Node struct and the tree functions                         |
| src/ast.c      | reads a tree from a .ast file and writes a tree to a .sem file |
| src/semantic.c | the semantic analyzer                                          |


## 2. Building and Running

```
make                                         build all programs into bin/
sh run.sh examples/program1_find_zero.citu   run lexer, parser and semantic analyzer
make test                                    run all tests
```

The semantic analyzer can also be run by itself after the parser:

```
./bin/citu_semantic examples/program1_find_zero.ast
```

It reads program1_find_zero.sym from the same folder and writes program1_find_zero.sem and program1_find_zero.err.

Exit codes: 0 means no errors (there may be warnings), 1 means at least one semantic error was found, and 2 means a usage or file error. When the exit code is 1, compilation stops and the next phase does not run.


## 3. How It Works

The semantic analyzer works in four steps.

1. Read the tree. read_tree in ast.c reads the .ast file line by line. The number of spaces at the start of a line gives the depth of the node, so each node is added as a child of the last node one level above it. Expression nodes have no `@line` in the .ast file, so they take the line number of their statement.
2. Read the symbol table. read_symbols reads the .sym file into an array of Symbol structs. Each symbol also gets a flag `declared`, which is 0 at the start.
3. Walk the tree. check_stmt_list visits the statements from top to bottom, in the same order the program runs. For each statement it checks the rules below, and for each expression it works out the type and stores it in the node.
4. Write the output. write_tree writes the tree with the types to the .sem file. All errors and warnings are written to the .err file and also printed on the screen.

The analyzer does not stop at the first error. It reports every error it finds, so the programmer can fix them all at once.

### 3.1 Declared before use

When the walk reaches a declaration, the `declared` flag of that variable is set to 1. When a variable is used, the analyzer looks for it in the symbol table:

| Situation                                      | Result                             |
| ---------------------------------------------- | ---------------------------------- |
| name is not in the symbol table                | ERROR: used but not declared       |
| name is in the table but `declared` is still 0 | ERROR: used before its declaration |
| name is in the table and `declared` is 1       | correct                            |

The initial value of a declaration is checked before the variable is marked as declared, so `int16 x medalo x;` is an error.

### 3.2 Declared twice

If the walk reaches a declaration and the `declared` flag of that name is already 1, the variable is declared twice. The message gives the line of the first declaration.

### 3.3 Arrays

| Check                                     | Example                                 | Result |
| ----------------------------------------- | --------------------------------------- | ------ |
| size must be greater than 0               | `int16 a[0];`                           | ERROR  |
| an array cannot have an initial value     | `int16 a[3] medalo 5;`                  | ERROR  |
| an array must be used with an index       | `x medalo a;`                           | ERROR  |
| only an array can have an index           | `x[0] medalo 1;` when x is not an array | ERROR  |
| the index must be an integer              | `a[1.5]`                                | ERROR  |
| a constant index must be inside the array | `a[3]` when the size is 3               | ERROR  |

### 3.4 nikal only inside a loop

The analyzer counts how many jabtak loops it is inside with the variable loopDepth. It adds 1 when it enters a jabtak body and subtracts 1 when it leaves. If it finds a Break node while loopDepth is 0, it reports an error. An agar block does not change loopDepth, so nikal inside an agar that is not inside a jabtak is still an error.

### 3.5 Types

Every expression node gets a type:

| Node                             | Type                                           |
| -------------------------------- | ---------------------------------------------- |
| Const with a character, like 'A' | char                                           |
| Const with a dot, like 3.14      | real                                           |
| other Const, like 25             | int32                                          |
| Id or Index                      | the type of the variable from the symbol table |
| BinOp with + - * / %             | the bigger of the two operand types            |
| BinOp with = != < > <= >= aur ya | int32 (1 for true, 0 for false, like C)        |
| UnOp -                           | the type of the operand                        |
| UnOp nahi                        | int32                                          |

The order of types from small to big is: char, int16, uint16, int32, uint32, real. For example, `count + 1` with count as uint16 and 1 as int32 has type int32, and `sum / n` with sum as real has type real.

Type rules:

| Situation                                                                 | Result                                            |
| ------------------------------------------------------------------------- | ------------------------------------------------- |
| a real value is put into an int16, int32, uint16, uint32 or char variable | WARNING, because the part after the dot is lost   |
| an integer value is put into a real variable                              | correct                                           |
| `%` is used with a real value                                             | ERROR, because remainder only works with integers |

If an expression already has an error, its type is `error`, and no more messages are given for the expressions around it. This stops one mistake from causing many messages.


## 4. Output Files

### 4.1 The .sem file

The .sem file is the same as the .ast file, but every expression node shows its type in square brackets. Part of program1_find_zero.sem:

```
  While @13
    BinOp(<) [int32]
      Id(i) [int32]
      Id(SIZE) [int32]
    StmtList
      If @14
        BinOp(=) [int32]
          Index [int16]
            Id(a) [int16]
            Id(i) [int32]
          Const(0) [int32]
        StmtList
          Break @15
      Assign @17
        Id(i) [int32]
        BinOp(+) [int32]
          Id(i) [int32]
          Const(1) [int32]
```

### 4.2 The .err file

One error or warning per line, in the format from the specification:

```
<line>: <ERROR or WARNING>: <message>
```

For the three example programs the .err file is empty. All messages:

| Message                                                             |
| ------------------------------------------------------------------- |
| ERROR: variable 'x' used but not declared                           |
| ERROR: variable 'x' used before its declaration on line N           |
| ERROR: variable 'x' is declared twice (first declaration on line N) |
| ERROR: array 'a' must have a size greater than 0                    |
| ERROR: array 'a' cannot be given an initial value                   |
| ERROR: array 'a' used without an index                              |
| ERROR: variable 'x' is not an array                                 |
| ERROR: array index of 'a' must be an integer                        |
| ERROR: index N is out of range for array 'a' of size S              |
| ERROR: nikal used outside a jabtak loop                             |
| ERROR: operator % needs integer values, not real                    |
| WARNING: real value assigned to int16 variable 'x'                  |


## 5. Testing

The test script now also compares the .sem and .err files. Run it with `make test`.

Valid programs (all output files compared with tests/expected):

| Test               | What it checks                                                              |
| ------------------ | --------------------------------------------------------------------------- |
| program1_find_zero | arrays, Index types, nikal inside jabtak                                    |
| program2_average   | real and uint16 types, real division                                        |
| program3_pass_fail | char type, aur                                                              |
| features           | precedence and all operators                                                |
| warnings           | real value put into int16 and char variables gives 2 warnings, but no error |

Error programs (messages compared with tests/errors/*.expected):

| Test                         | Expected message                                                       |
| ---------------------------- | ---------------------------------------------------------------------- |
| sem_undeclared               | 2: ERROR: variable 'x' used but not declared                           |
| sem_used_before_declaration  | 1: ERROR: variable 'x' used before its declaration on line 2           |
| sem_self_initialization      | 1: ERROR: variable 'x' used before its declaration on line 1           |
| sem_declared_twice           | 2: ERROR: variable 'x' is declared twice (first declaration on line 1) |
| sem_array_size_zero          | 1: ERROR: array 'a' must have a size greater than 0                    |
| sem_array_with_initial_value | 1: ERROR: array 'a' cannot be given an initial value                   |
| sem_array_without_index      | 3: ERROR: array 'a' used without an index                              |
| sem_not_an_array             | 2: ERROR: variable 'x' is not an array                                 |
| sem_real_index               | 2: ERROR: array index of 'a' must be an integer                        |
| sem_index_out_of_range       | 2: ERROR: index 3 is out of range for array 'a' of size 3              |
| sem_nikal_outside_loop       | 3: ERROR: nikal used outside a jabtak loop                             |
| sem_mod_with_real            | 2: ERROR: operator % needs integer values, not real                    |
| sem_many_errors              | four errors on lines 2, 3, 4 and 5, all reported                       |

Result: 35 passed, 0 failed (the 21 tests from Phase 2 and 14 new ones).

The programs were also checked with gcc's address and undefined behaviour sanitizers on all test programs, and no memory errors were found.


## 6. Repository Structure

```
citu-compiler/
    README.md
    Makefile
    run.sh
    doc/
        Phase1_Citu_Language_Specification.md
        Phase2_Lexer_Parser.md
        Phase3_Semantic_Analyzer.md
    src/
        token.h
        token.c
        lexer.c
        parser.c
        ast.h
        ast.c
        semantic.c
    examples/
    tests/
        run_tests.sh
        valid/
        errors/
        expected/
```
