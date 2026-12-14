# Phase 4 (Part 2): Code Generation, Slightly Optimized

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 1. Overview

The code generator from Part 1 makes simple three address code, but some instructions are not needed. For example, it writes `t4 = i + 1` and then `i = t4`, when `i = i + 1` does the same job. The optimizer removes this kind of extra work. The optimized code gives exactly the same result, with fewer instructions.

| Component | Program            | Input       | Output      |
| --------- | ------------------ | ----------- | ----------- |
| Optimizer | bin/citu_optimizer | program.tac | program.opt |

The .opt file uses the same instruction forms as the .tac file (section 4.5 of the specification).

Source file: src/optimizer.c


## 2. Building and Running

```
make                                         build all programs into bin/
sh run.sh examples/program1_find_zero.citu   run all phases, including the optimizer
make test                                    run all tests
```

The optimizer can also be run by itself after the code generator:

```
./bin/citu_optimizer examples/program1_find_zero.tac
```

This writes examples/program1_find_zero.opt and prints how many instructions there were before and after.


## 3. How It Works

1. Read the .tac file. Each line is turned back into a Quad (op, arg1, arg2, result), the same struct used in Part 1.
2. Optimize. The optimizer tries every optimization below, one after the other. One change can make another one possible, so it repeats the whole list until a full round changes nothing.
3. Write the .opt file in the same format as the .tac file.

All optimizations only change code inside the compiler's own temporaries and labels, or code that can never run, so the program always does the same thing.


## 4. The Optimizations

| No. | Name                     | Before                                           | After                   |
| --- | ------------------------ | ------------------------------------------------ | ----------------------- |
| 1   | Constant folding         | `t1 = 3 * 4`                                     | `t1 = 12`               |
| 2   | Algebraic simplification | `t3 = y + 0`                                     | `t3 = y`                |
| 3   | Constant propagation     | `t7 = -5` and `print t7`                         | `print -5`              |
| 4   | Copy merging             | `t4 = i + 1` and `i = t4`                        | `i = i + 1`             |
| 5   | Constant conditions      | `ifFalse 1 goto L1`                              | removed, it never jumps |
| 6   | Unreachable code         | instructions after `goto`, before the next label | removed                 |
| 7   | Useless jumps            | `goto L2` right before `L2:`                     | removed                 |
| 8   | Unused labels            | a label that no jump goes to                     | removed                 |
| 9   | Dead temporaries         | a temporary that gets a value but is never used  | removed                 |
| 10  | Self copies              | `x = x`                                          | removed                 |

Details:

1. Constant folding: when both values are integer constants, the operation is done by the compiler, so the program does not have to do it every time it runs. Comparisons give 1 or 0, so `t5 = 1 == 1` becomes `t5 = 1`. Division and remainder by 0 are not folded, and real numbers are not folded, so no precision is lost.
2. Algebraic simplification: `x + 0`, `0 + x`, `x - 0`, `x * 1`, `1 * x` and `x / 1` are all just `x`.
3. Constant propagation: every temporary gets a value only once, so a temporary that holds a constant can be replaced by the constant everywhere it is used.
4. Copy merging: if a temporary is used only once, and that use is copying it into a variable on the next line, the variable can get the value directly. This is the most common saving, because Part 1 makes this pattern for every assignment.
5. Constant conditions: `ifFalse 1 goto L` never jumps, so it is removed. `ifFalse 0 goto L` always jumps, so it becomes `goto L`.
6. Unreachable code: after a `goto`, the next instructions can only run if some jump goes to them, which needs a label. So everything between a `goto` and the next label is removed.
7. Useless jumps: jumping to the very next line does nothing.
8. Unused labels: a label is only needed if a jump goes to it.
9. Dead temporaries: a value that nobody reads does not need to be computed. `read` is never removed, because it takes input from the user.
10. Self copies: `x = x` does not change anything.


## 5. Examples

### 5.1 Program 2

The loop body before and after:

| program2_average.tac | program2_average.opt |
| -------------------- | -------------------- |
| `t2 = sum + num`     | `sum = sum + num`    |
| `sum = t2`           |                      |
| `t3 = count + 1`     | `count = count + 1`  |
| `count = t3`         |                      |

And in the agar block, `t5 = sum / n` and `avg = t5` become `avg = sum / n`. Program 2 goes from 20 to 17 instructions.

### 5.2 A program made to show every optimization

tests/valid/optimize.citu:

```
int32 x;
int32 y medalo 2 + 3 * 4;

x medalo y + 0;
x medalo x * 1;

agar (1 = 1) shuro
    likho(x);
khatam

jabtak (1 = 2) shuro
    likho(y);
khatam

likho(-5);
likho(x + y);
```

| optimize.tac (18 instructions) | optimize.opt (6 instructions) |
| ------------------------------ | ----------------------------- |
| `t1 = 3 * 4`                   | `y = 14`                      |
| `t2 = 2 + t1`                  | `x = y`                       |
| `y = t2`                       | `print x`                     |
| `t3 = y + 0`                   | `print -5`                    |
| `x = t3`                       | `t8 = x + y`                  |
| `t4 = x * 1`                   | `print t8`                    |
| `x = t4`                       |                               |
| `t5 = 1 == 1`                  |                               |
| `ifFalse t5 goto L1`           |                               |
| `print x`                      |                               |
| `L1:`                          |                               |
| `L2:`                          |                               |
| `t6 = 1 == 2`                  |                               |
| `ifFalse t6 goto L3`           |                               |
| `print y`                      |                               |
| `goto L2`                      |                               |
| `L3:`                          |                               |
| `t7 = - 5`                     |                               |
| `print t7`                     |                               |
| `t8 = x + y`                   |                               |
| `print t8`                     |                               |

What happened:

- `2 + 3 * 4` was folded to 14, and the copy was merged: `y = 14`.
- `y + 0` and `x * 1` were simplified. The second became `x = x`, which was removed.
- `1 = 1` is always true, so the agar check and its label were removed, and only `print x` is left.
- `1 = 2` is always false, so the loop always jumps out at once. The jump to the next line, the loop body after it and both labels were removed, so the whole loop is gone.
- `- 5` was folded to `-5` and put straight into the print.


## 6. Results and Testing

| Program            | .tac instructions | .opt instructions |
| ------------------ | ----------------- | ----------------- |
| program1_find_zero | 22                | 21                |
| program2_average   | 20                | 17                |
| program3_pass_fail | 9                 | 9                 |
| features           | 40                | 35                |
| optimize           | 18                | 6                 |

Labels are not counted, because they are not instructions. Program 3 cannot be made smaller, because every instruction in it is needed.

The test script now also compares the .opt file of every valid program with tests/expected. Run it with `make test`. Result: 36 passed, 0 failed.

To check that the optimizer never changes what a program does, both the .tac and the .opt file of each program were run by a small three address code interpreter used only for testing, and the outputs were compared:

| Program            | Input            | Output of .tac                                      | Output of .opt |
| ------------------ | ---------------- | --------------------------------------------------- | -------------- |
| program1_find_zero | none             | Pehla zero is index par hai: 2                      | the same       |
| program2_average   | 3, 4.0, 5.0, 6.0 | Kitne numbers? Average: 5.0                         | the same       |
| program2_average   | 0                | Kitne numbers? n zero hai, average nahi nikal sakta | the same       |
| program3_pass_fail | 65               | P                                                   | the same       |
| program3_pass_fail | 30               | F                                                   | the same       |
| optimize           | none             | 14, -5, 28                                          | the same       |

The optimizer was also checked with gcc's address and undefined behaviour sanitizers, and no memory errors were found.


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
        Phase4_Part2_Optimizer.md
    src/
        token.h
        token.c
        lexer.c
        parser.c
        ast.h
        ast.c
        semantic.c
        codegen.c
        optimizer.c
    examples/
    tests/
```
