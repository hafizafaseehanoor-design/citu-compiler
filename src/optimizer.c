/*
 * Citu optimizer: reads a .tac file, makes the three address code
 * slightly smaller and faster, and writes a .opt file.
 * Usage: citu_optimizer <input.tac> [output.opt]
 *
 * Optimizations (repeated until nothing changes):
 *   1. Constant folding        t1 = 2 + 3        becomes  t1 = 5
 *   2. Algebraic simplification t1 = x * 1       becomes  t1 = x
 *   3. Constant propagation    t1 = 5, print t1  becomes  print 5
 *   4. Copy merging            t4 = i + 1, i = t4 becomes i = i + 1
 *   5. Constant conditions     ifFalse 1 goto L1  is removed
 *   6. Unreachable code        code after goto, before the next label, is removed
 *   7. Useless jumps           goto L1 right before L1: is removed
 *   8. Unused labels           labels that no jump goes to are removed
 *   9. Dead temporaries        temporaries that are never used are removed
 *  10. Self copies             x = x is removed
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tac.h"
#include "token.h"

/* ---------- the optimizations ---------- */

/* 1 and 2: work out operations on constants, and simplify x + 0, x * 1 ... */
static int fold_constants(void) {
    int i, changed = 0;
    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        char result[MAX_ADDRESS];

        if (is_binary(q) && is_int_const(q->arg1) && is_int_const(q->arg2)) {
            long long a = atoll(q->arg1), b = atoll(q->arg2), v;
            const char *op = q->op;
            if (strcmp(op, "+") == 0) v = a + b;
            else if (strcmp(op, "-") == 0) v = a - b;
            else if (strcmp(op, "*") == 0) v = a * b;
            else if (strcmp(op, "/") == 0 && b != 0) v = a / b;
            else if (strcmp(op, "%") == 0 && b != 0) v = a % b;
            else if (strcmp(op, "==") == 0) v = a == b;
            else if (strcmp(op, "!=") == 0) v = a != b;
            else if (strcmp(op, "<") == 0) v = a < b;
            else if (strcmp(op, ">") == 0) v = a > b;
            else if (strcmp(op, "<=") == 0) v = a <= b;
            else if (strcmp(op, ">=") == 0) v = a >= b;
            else if (strcmp(op, "aur") == 0) v = a != 0 && b != 0;
            else if (strcmp(op, "ya") == 0) v = a != 0 || b != 0;
            else continue;
            snprintf(result, sizeof(result), "%lld", v);
        } else if (is_unary(q) && is_int_const(q->arg1)) {
            long long a = atoll(q->arg1);
            snprintf(result, sizeof(result), "%lld", is_op(q, "-") ? -a : (long long)(a == 0));
        } else if (is_binary(q) && ((is_op(q, "+") && strcmp(q->arg2, "0") == 0) ||
                                    (is_op(q, "-") && strcmp(q->arg2, "0") == 0) ||
                                    (is_op(q, "*") && strcmp(q->arg2, "1") == 0) ||
                                    (is_op(q, "/") && strcmp(q->arg2, "1") == 0))) {
            set(result, q->arg1);
        } else if (is_binary(q) && ((is_op(q, "+") && strcmp(q->arg1, "0") == 0) ||
                                    (is_op(q, "*") && strcmp(q->arg1, "1") == 0))) {
            set(result, q->arg2);
        } else {
            continue;
        }
        set_op(q, "=");
        set(q->arg1, result);
        q->arg2[0] = '\0';
        changed = 1;
    }
    return changed;
}

/* 3: a temporary that holds a constant is replaced by the constant everywhere */
static int propagate_constants(void) {
    int i, j;
    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        if (is_op(q, "=") && is_temp(q->result) && is_const(q->arg1)) {
            char temp[MAX_ADDRESS], value[MAX_ADDRESS];
            set(temp, q->result);
            set(value, q->arg1);
            for (j = 0; j < codeCount; j++) {
                if (is_op(&code[j], "read")) continue;
                if (strcmp(code[j].arg1, temp) == 0) set(code[j].arg1, value);
                if (strcmp(code[j].arg2, temp) == 0) set(code[j].arg2, value);
            }
            remove_quad(i);
            return 1;
        }
    }
    return 0;
}

/* 4: "t4 = i + 1" then "i = t4" becomes "i = i + 1" */
static int merge_copies(void) {
    int i;
    for (i = 0; i + 1 < codeCount; i++) {
        Quad *q = &code[i];
        Quad *next = &code[i + 1];
        if (defines_result(q) && is_temp(q->result) && is_op(next, "=") &&
            strcmp(next->arg1, q->result) == 0 && count_uses(q->result) == 1) {
            set(q->result, next->result);
            remove_quad(i + 1);
            return 1;
        }
    }
    return 0;
}

/* 5: "ifFalse 1 goto L" never jumps, "ifFalse 0 goto L" always jumps */
static int constant_conditions(void) {
    int i;
    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        if (is_op(q, "ifFalse") && is_int_const(q->arg1)) {
            if (atoll(q->arg1) != 0) {
                remove_quad(i);
            } else {
                set_op(q, "goto");
                q->arg1[0] = '\0';
            }
            return 1;
        }
    }
    return 0;
}

/* 6: nothing after a goto can run until the next label */
static int remove_unreachable(void) {
    int i, changed = 0;
    for (i = 0; i < codeCount; i++) {
        if (is_op(&code[i], "goto")) {
            while (i + 1 < codeCount && !is_op(&code[i + 1], "label")) {
                remove_quad(i + 1);
                changed = 1;
            }
        }
    }
    return changed;
}

/* 7: "goto L1" right before "L1:" does nothing */
static int remove_useless_jumps(void) {
    int i, j;
    for (i = 0; i < codeCount; i++) {
        if (!is_op(&code[i], "goto")) continue;
        for (j = i + 1; j < codeCount && is_op(&code[j], "label"); j++) {
            if (strcmp(code[j].result, code[i].result) == 0) {
                remove_quad(i);
                return 1;
            }
        }
    }
    return 0;
}

/* 8: labels that no jump goes to */
static int remove_unused_labels(void) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if (is_op(&code[i], "label") && !label_is_used(code[i].result)) {
            remove_quad(i);
            return 1;
        }
    }
    return 0;
}

/* 9: a temporary that gets a value but is never used */
static int remove_dead_temps(void) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if (defines_result(&code[i]) && is_temp(code[i].result) && count_uses(code[i].result) == 0) {
            remove_quad(i);
            return 1;
        }
    }
    return 0;
}

/* 10: "x = x" does nothing */
static int remove_self_copies(void) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if (is_op(&code[i], "=") && strcmp(code[i].result, code[i].arg1) == 0) {
            remove_quad(i);
            return 1;
        }
    }
    return 0;
}

static void optimize(void) {
    int changed = 1;
    while (changed) {
        changed = 0;
        changed |= fold_constants();
        changed |= propagate_constants();
        changed |= merge_copies();
        changed |= constant_conditions();
        changed |= remove_unreachable();
        changed |= remove_useless_jumps();
        changed |= remove_unused_labels();
        changed |= remove_dead_temps();
        changed |= remove_self_copies();
    }
}

int main(int argc, char *argv[]) {
    char optPath[MAX_PATH];
    FILE *out;
    int before, i;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: citu_optimizer <input.tac> [output.opt]\n");
        return 2;
    }
    if (argc == 3) snprintf(optPath, sizeof(optPath), "%s", argv[2]);
    else change_extension(argv[1], ".opt", optPath, sizeof(optPath));

    if (!read_tac(argv[1])) return 2;

    before = count_instructions();
    optimize();

    out = fopen(optPath, "w");
    if (out == NULL) {
        fprintf(stderr, "Error: cannot write %s\n", optPath);
        return 2;
    }
    for (i = 0; i < codeCount; i++) write_quad(out, &code[i]);
    fclose(out);

    printf("Optimizer: %d instructions before, %d after, wrote %s\n", before, count_instructions(), optPath);

    free(code);
    return 0;
}
