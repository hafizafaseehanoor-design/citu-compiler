# Phase 5: Optimizer 1 and Optimizer 2

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 1. Overview

The Phase 4 optimizer makes small changes that look at one or two instructions at a time. Phase 5 adds two bigger optimizers that look at a whole piece of code:

| Optimizer   | Works on        | Main idea                                                                |
| ----------- | --------------- | ------------------------------------------------------------------------ |
| Optimizer 1 | one basic block | do not repeat a calculation that was already done                        |
| Optimizer 2 | one jabtak loop | move a calculation that gives the same answer every time out of the loop |

| Component          | Program             | Input       | Output       |
| ------------------ | ------------------- | ----------- | ------------ |
| Optimizers 1 and 2 | bin/citu_optimizer2 | program.opt | program.opt2 |

The input is the .opt file from Phase 4, and the output uses the same instruction forms as the .tac file (section 4.5 of the specification).

Source files:

| File                 | Contents                                                                                               |
| -------------------- | ------------------------------------------------------------------------------------------------------ |
| src/optimizer2.c     | Optimizer 1 and Optimizer 2                                                                            |
| src/tac.h, src/tac.c | the Quad list, reading and writing .tac files, and helper functions, shared by both optimizer programs |

The shared code in tac.c was moved there from the Phase 4 optimizer (src/optimizer.c), so both optimizer programs use the same code. The Phase 4 optimizer works exactly as before, and all its tests still pass.


## 2. Building and Running

```
make                                         build all programs into bin/
sh run.sh examples/program1_find_zero.citu   run all phases
make test                                    run all tests
```

The Phase 5 optimizers can also be run by themselves after the Phase 4 optimizer:

```
./bin/citu_optimizer2 examples/program1_find_zero.opt
```

This writes examples/program1_find_zero.opt2.


## 3. Basic Blocks and Loops

A basic block is a piece of code that always runs from its first instruction to its last, with no jumps in or out in the middle. In three address code a new block starts at a label, and a block ends at a `goto` or `ifFalse`.

A jabtak loop always looks like this in three address code (Phase 4, section 4.4):

```
L1:                     the loop starts at a label
    ...
    goto L1             and ends with a jump back to that label
```

So the optimizer finds a loop by finding a label L and a later `goto L`, which is a jump backwards.


## 4. Optimizer 1: Inside a Basic Block

Optimizer 1 does three things.

### 4.1 Strength reduction

Adding is cheaper for a computer than multiplying, so multiplying by 2 is changed to adding a value to itself.

| Before       | After        |
| ------------ | ------------ |
| `t8 = i * 2` | `t8 = i + i` |

### 4.2 Common subexpression elimination

The optimizer walks through each block and keeps a list of the calculations already done in it, and where each answer is kept. When the same calculation comes again, and none of its values has changed since, the instruction is changed to copy the earlier answer.

| Before       | After        |
| ------------ | ------------ |
| `t1 = a * b` | `t1 = a * b` |
| `x = t1 + c` | `x = t1 + c` |
| `t3 = a * b` | `t3 = t1`    |
| `y = t3 - c` | `y = t3 - c` |

Rules that keep it correct:

- When a name gets a new value, every saved calculation that uses that name, or is kept in it, is removed from the list.
- The list is emptied at every label and after every jump, because a new block can be reached from more than one place.
- `a + b` and `b + a` are the same calculation, and so are `*`, `==`, `!=`, `aur` and `ya` with their values swapped. `-`, `/` and comparisons like `<` are not swapped.

### 4.3 Temporary copy propagation

After 4.2 there are copies like `t3 = t1`. Every temporary gets its value in only one place, so t3 always has the same value as t1. All uses of t3 are changed to t1, and the copy is removed.

| Before       | After        |
| ------------ | ------------ |
| `t3 = t1`    |              |
| `y = t3 - c` | `y = t1 - c` |


## 5. Optimizer 2: Loop-Invariant Code Motion

A calculation inside a loop is loop-invariant when none of the values it uses changes anywhere in the loop. It then gives the same answer every time round the loop, so it only needs to be done once. Optimizer 2 moves it to just before the loop's label.

A calculation is moved only when all of these are true:

| Rule                                                                               | Reason                                                                                 |
| ---------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| every value it uses is a constant or a name that gets no new value inside the loop | otherwise the answer could change between rounds                                       |
| its answer goes into a temporary                                                   | a temporary gets its value in only one place, so moving it cannot change another value |
| it is not `/` or `%`                                                               | if the loop runs zero times, a division by zero must not happen before the loop        |

After one calculation is moved, another one that uses its answer may become invariant, so this is repeated until nothing more can be moved. In nested loops, a calculation is first moved out of the inner loop, and then out of the outer loop too if it is also invariant there.

Example: a and b never change inside the loop, so `t6 = a * b` is moved before L1:

| Before               | After Optimizer 2    |
| -------------------- | -------------------- |
| `L1:`                | `t6 = a * b`         |
| `t5 = i < 5`         | `L1:`                |
| `ifFalse t5 goto L2` | `t5 = i < 5`         |
| `t6 = a * b`         | `ifFalse t5 goto L2` |
| `t7 = s + t6`        | `t7 = s + t6`        |
| `...`                | `...`                |

Now the loop runs 5 times, but a * b is worked out only once instead of 5 times.


## 6. Working Together

Moving a calculation out of a loop can put it next to the same calculation done before the loop, which Optimizer 1 can then remove. So the program runs Optimizer 1 and Optimizer 2 again and again until a full round changes nothing.

tests/valid/optimize2.citu:

```
int32 a medalo 6;
int32 b medalo 7;
int32 c medalo 1;
int32 x;
int32 y;
int32 i medalo 0;
int32 s medalo 0;

x medalo a * b + c;
y medalo a * b - c;
likho(x);
likho(y);

jabtak (i < 5) shuro
    s medalo s + a * b + i * 2;
    i medalo i + 1;
khatam
likho(s);
```

| optimize2.opt (Phase 4) | optimize2.opt2 (Phase 5) |
| ----------------------- | ------------------------ |
| `a = 6`                 | `a = 6`                  |
| `b = 7`                 | `b = 7`                  |
| `c = 1`                 | `c = 1`                  |
| `i = 0`                 | `i = 0`                  |
| `s = 0`                 | `s = 0`                  |
| `t1 = a * b`            | `t1 = a * b`             |
| `x = t1 + c`            | `x = t1 + c`             |
| `t3 = a * b`            | `y = t1 - c`             |
| `y = t3 - c`            | `print x`                |
| `print x`               | `print y`                |
| `print y`               | `L1:`                    |
| `L1:`                   | `t5 = i < 5`             |
| `t5 = i < 5`            | `ifFalse t5 goto L2`     |
| `ifFalse t5 goto L2`    | `t7 = s + t1`            |
| `t6 = a * b`            | `t8 = i + i`             |
| `t7 = s + t6`           | `s = t7 + t8`            |
| `t8 = i * 2`            | `i = i + 1`              |
| `s = t7 + t8`           | `goto L1`                |
| `i = i + 1`             | `L2:`                    |
| `goto L1`               | `print s`                |
| `L2:`                   |                          |
| `print s`               |                          |

What happened:

1. Optimizer 1 changed `t3 = a * b` to `t3 = t1`, and then replaced t3 with t1.
2. Optimizer 1 changed `i * 2` to `i + i`.
3. Optimizer 2 moved `t6 = a * b` out of the loop.
4. Now `t6 = a * b` was in the same block as `t1 = a * b`, so Optimizer 1 removed it and the loop uses t1.

a * b was worked out 7 times when the program ran (once for x, once for y and 5 times in the loop). Now it is worked out once.


## 7. Testing

| Program            | .opt instructions | .opt2 instructions |
| ------------------ | ----------------- | ------------------ |
| program1_find_zero | 21                | 21                 |
| program2_average   | 17                | 17                 |
| program3_pass_fail | 9                 | 9                  |
| features           | 35                | 35                 |
| optimize2          | 20                | 18                 |

The three example programs do not repeat calculations or have calculations that can leave a loop, so they stay the same. This is correct: the optimizer only changes code when it is safe and useful.

The test script now also compares the .opt2 file of every valid program with tests/expected. Run it with `make test`. Result: 37 passed, 0 failed.

To check that the optimizers never change what a program does, the .tac and the .opt2 file of every valid program were run by a small three address code interpreter used only for testing, and the outputs were the same for every program, including the example inputs from section 1 of the specification. Three more cases were checked by hand:

| Case                                | Result                                       |
| ----------------------------------- | -------------------------------------------- |
| `k * k` in a loop where k changes   | not moved, correct                           |
| `s / d` in a loop with d equal to 0 | not moved, so no division by zero is added   |
| nested loops where k never changes  | `k * k` moved out of both loops, same output |

The optimizers were also checked with gcc's address and undefined behaviour sanitizers, and no memory errors were found.


## 8. Repository Structure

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
        Phase5_Optimizers.md
    src/
        token.h, token.c
        lexer.c
        parser.c
        ast.h, ast.c
        semantic.c
        codegen.c
        tac.h, tac.c
        optimizer.c
        optimizer2.c
    examples/
    tests/
```
