# Phase 4 (Part 1): Intermediate Code Generator

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 1. Overview

The intermediate code generator turns the checked tree into three address code. Three address code is a list of very simple instructions. Each instruction has at most one operator, and loops and if statements become labels and jumps.

| Component                   | Program          | Input       | Output      |
| --------------------------- | ---------------- | ----------- | ----------- |
| Intermediate code generator | bin/citu_codegen | program.sem | program.tac |

It reads the .sem file written by the semantic analyzer in Phase 3, as described in section 4.5 of the Phase 1 specification. It only runs when the semantic analyzer found no errors.

Source file: src/codegen.c. It uses read_tree from src/ast.c (Phase 3) to read the .sem file.


## 2. Building and Running

```
make                                         build all programs into bin/
sh run.sh examples/program1_find_zero.citu   run all four phases
make test                                    run all tests
```

The code generator can also be run by itself after the semantic analyzer:

```
./bin/citu_codegen examples/program1_find_zero.sem
```

This writes examples/program1_find_zero.tac.


## 3. Data Structure

Every instruction is stored as a Quad, as described in section 3.6 of the specification. All instructions are kept in a growing array of Quads and written to the .tac file at the end.

```
typedef struct {
    char op[16];
    char arg1[256];
    char arg2[256];
    char result[256];
} Quad;
```

| Instruction        | op      | arg1 | arg2 | result |
| ------------------ | ------- | ---- | ---- | ------ |
| t4 = i + 1         | +       | i    | 1    | t4     |
| t11 = - t10        | -       | t10  |      | t11    |
| i = t4             | =       | t4   |      | i      |
| t2 = a[i]          | =[]     | a    | i    | t2     |
| a[0] = 7           | []=     | 0    | 7    | a      |
| L1:                | label   |      |      | L1     |
| goto L1            | goto    |      |      | L1     |
| ifFalse t1 goto L2 | ifFalse | t1   |      | L2     |
| print i            | print   | i    |      |        |
| read n             | read    | n    |      |        |


## 4. How It Works

The generator walks the tree from top to bottom, like the semantic analyzer.

### 4.1 Temporaries and labels

| Name           | Made by   | Used for                               |
| -------------- | --------- | -------------------------------------- |
| t1, t2, t3 ... | new_temp  | holding the result of one operation    |
| L1, L2, L3 ... | new_label | marking a place in the code to jump to |

Each call gives the next number, so no name is used twice.

### 4.2 Expressions

gen_expr generates the code for an expression and returns the address that holds its value.

| Node              | Code made                                   | Address returned |
| ----------------- | ------------------------------------------- | ---------------- |
| Const, like 5     | none                                        | 5                |
| Id, like i        | none                                        | i                |
| Index, like a[i]  | t = a[i]                                    | t                |
| BinOp, like i + 1 | code for both sides, then t = left op right | t                |
| UnOp, like - x    | code for the operand, then t = - operand    | t                |

The children are done first, so `a + b * c` gives `t1 = b * c` and then `t2 = a + t1`. In three address code `=` (equal to) is written as `==`, so it is not confused with copying a value.

### 4.3 Statements

| Statement                  | Three address code                            |
| -------------------------- | --------------------------------------------- |
| `x medalo e;`              | code for e, then `x = address`                |
| `a[i] medalo e;`           | code for e, then `a[i] = address`             |
| `int32 x medalo e;`        | the same as an assignment                     |
| `int16 a[5];` or `real x;` | no code, a declaration only reserves the name |
| `likho(e);`                | code for e, then `print address`              |
| `likho("text");`           | `print "text"`                                |
| `parho(x);`                | `read x`                                      |
| `parho(a[i]);`             | `read t`, then `a[i] = t`                     |

### 4.4 jabtak

```
jabtak (condition) shuro body khatam
```

becomes

```
L1:                          start of the loop
    code for condition
    ifFalse t goto L2        leave the loop when the condition is false
    code for body
    goto L1                  go back and check again
L2:                          after the loop
```

### 4.5 agar and warna

Without warna:

```
    code for condition
    ifFalse t goto L1
    code for agar block
L1:
```

With warna:

```
    code for condition
    ifFalse t goto L1        condition false: go to the warna block
    code for agar block
    goto L2                  skip the warna block
L1:
    code for warna block
L2:
```

### 4.6 nikal

nikal jumps to the end label of the nearest jabtak. The generator keeps the end labels of the loops it is inside in a stack. When it enters a loop it pushes the loop's end label, and when it leaves it pops it. nikal becomes `goto` the label on top of the stack, so in nested loops nikal only leaves the inner loop.


## 5. Example Output

program1_find_zero.tac:

```
    SIZE = 5
    i = 0
    a[0] = 7
    a[1] = 3
    a[2] = 0
    a[3] = 9
    a[4] = 0
L1:
    t1 = i < SIZE
    ifFalse t1 goto L2
    t2 = a[i]
    t3 = t2 == 0
    ifFalse t3 goto L3
    goto L2
L3:
    t4 = i + 1
    i = t4
    goto L1
L2:
    t5 = i < SIZE
    ifFalse t5 goto L4
    print "Pehla zero is index par hai: "
    print i
    goto L5
L4:
    print "Array mein koi zero nahi"
L5:
```

The part from L1 to L2 is the same as the example in section 4.5 of the specification.

program3_pass_fail.tac:

```
    read marks
    t1 = marks >= 50
    t2 = marks <= 100
    t3 = t1 aur t2
    ifFalse t3 goto L1
    result = 'P'
    goto L2
L1:
    result = 'F'
L2:
    print result
```


## 6. Testing

The test script now also compares the .tac file of every valid program with tests/expected. Run it with `make test`.

| Test               | What it checks                                           |
| ------------------ | -------------------------------------------------------- |
| program1_find_zero | jabtak, nikal, arrays, agar with warna                   |
| program2_average   | parho, real division, agar with warna                    |
| program3_pass_fail | aur, char constants                                      |
| features           | precedence, unary minus, nahi, nested jabtak inside agar |
| warnings           | copies between real and int16 variables                  |

Result: 35 passed, 0 failed.

To check that the generated code is correct, the .tac files of the three examples were also run by a small three address code interpreter used only for testing:

| Program            | Input            | Output                                              |
| ------------------ | ---------------- | --------------------------------------------------- |
| program1_find_zero | none             | Pehla zero is index par hai: 2                      |
| program2_average   | 3, 4.0, 5.0, 6.0 | Kitne numbers? Average: 5.0                         |
| program2_average   | 0                | Kitne numbers? n zero hai, average nahi nikal sakta |
| program3_pass_fail | 65               | P                                                   |
| program3_pass_fail | 30               | F                                                   |

These are the same outputs given for the examples in section 1 of the specification. The code generator was also checked with gcc's address and undefined behaviour sanitizers, and no memory errors were found.


## 7. Repository Structure

```
citu-compiler/
    README.md
    Makefile
    run.sh
    doc/
        Phase1_Citu_Language_Specification.md
        Phase2_Lexer_Parser.md
        Phase3_Semantic_Analyzer.md
        Phase4_Code_Generator.md
    src/
        token.h
        token.c
        lexer.c
        parser.c
        ast.h
        ast.c
        semantic.c
        codegen.c
    examples/
    tests/
```
