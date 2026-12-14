/*
 * Citu Phase 5 optimizer: reads a .opt file (made by the Phase 4 optimizer)
 * and writes a .opt2 file with two more kinds of optimization.
 * Usage: citu_optimizer2 <input.opt> [output.opt2]
 *
 * Optimizer 1 (local, inside one basic block):
 *   - Strength reduction:            t1 = x * 2       becomes  t1 = x + x
 *   - Common subexpression removal:  t1 = a * b ... t3 = a * b   becomes  t3 = t1
 *   - Temporary copy propagation:    t3 = t1, x = t3 + c          becomes  x = t1 + c
 *
 * Optimizer 2 (loops):
 *   - Loop-invariant code motion: a calculation inside a jabtak loop whose
 *     values never change in the loop is moved to just before the loop.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tac.h"
#include "token.h"

#define MAX_EXPRESSIONS 512

static int optimizer1Changes = 0;
static int optimizer2Moves = 0;

/* The name an instruction gives a new value to, or NULL */
static const char *defined_name(const Quad *q) {
    if (defines_result(q)) return q->result;
    if (is_op(q, "read")) return q->arg1;
    if (is_op(q, "[]=")) return q->result; /* the array changes */
    return NULL;
}

/* ================= Optimizer 1: inside basic blocks ================= */

/* x * 2 and 2 * x become x + x, because adding is cheaper than multiplying */
static int strength_reduction(void) {
    int i, changed = 0;
    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        if (!is_binary(q) || !is_op(q, "*")) continue;
        if (strcmp(q->arg2, "2") == 0 && !is_const(q->arg1)) {
            set_op(q, "+");
            set(q->arg2, q->arg1);
            changed = 1;
        } else if (strcmp(q->arg1, "2") == 0 && !is_const(q->arg2)) {
            set_op(q, "+");
            set(q->arg1, q->arg2);
            changed = 1;
        }
    }
    return changed;
}

/* A calculation already done in this block: op, arg1, arg2, and where its value is kept */
typedef struct {
    char op[16];
    char arg1[MAX_ADDRESS];
    char arg2[MAX_ADDRESS];
    char holder[MAX_ADDRESS];
} Expression;

static Expression available[MAX_EXPRESSIONS];
static int availableCount = 0;

static int is_commutative(const char *op) {
    return strcmp(op, "+") == 0 || strcmp(op, "*") == 0 || strcmp(op, "==") == 0 ||
           strcmp(op, "!=") == 0 || strcmp(op, "aur") == 0 || strcmp(op, "ya") == 0;
}

static int find_available(const Quad *q) {
    int i;
    for (i = 0; i < availableCount; i++) {
        Expression *e = &available[i];
        if (strcmp(e->op, q->op) != 0) continue;
        if (strcmp(e->arg1, q->arg1) == 0 && strcmp(e->arg2, q->arg2) == 0) return i;
        if (is_commutative(q->op) && strcmp(e->arg1, q->arg2) == 0 && strcmp(e->arg2, q->arg1) == 0) return i;
    }
    return -1;
}

/* When 'name' gets a new value, every saved calculation that uses it or is kept in it is no longer valid */
static void forget_name(const char *name) {
    int i = 0;
    while (i < availableCount) {
        Expression *e = &available[i];
        if (strcmp(e->arg1, name) == 0 || strcmp(e->arg2, name) == 0 || strcmp(e->holder, name) == 0) {
            available[i] = available[availableCount - 1];
            availableCount--;
        } else {
            i++;
        }
    }
}

/*
 * A basic block is a piece of code that always runs from top to bottom:
 * it starts at a label and ends at a goto or ifFalse. Inside one block,
 * if the same calculation is done twice and nothing it uses has changed,
 * the second one can use the first answer.
 */
static int common_subexpressions(void) {
    int i, changed = 0;
    availableCount = 0;

    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        const char *name;

        if (is_op(q, "label")) {
            availableCount = 0; /* a new block starts */
            continue;
        }

        if (is_binary(q)) {
            int found = find_available(q);
            if (found >= 0) {
                char holder[MAX_ADDRESS];
                set(holder, available[found].holder);
                set_op(q, "=");
                set(q->arg1, holder);
                q->arg2[0] = '\0';
                changed = 1;
            }
        }

        name = defined_name(q);
        if (name != NULL) forget_name(name);

        if (is_binary(q) && strcmp(q->result, q->arg1) != 0 && strcmp(q->result, q->arg2) != 0 &&
            availableCount < MAX_EXPRESSIONS) {
            Expression *e = &available[availableCount++];
            snprintf(e->op, sizeof(e->op), "%s", q->op);
            set(e->arg1, q->arg1);
            set(e->arg2, q->arg2);
            set(e->holder, q->result);
        }

        if (is_op(q, "goto") || is_op(q, "ifFalse")) availableCount = 0; /* the block ends */
    }
    return changed;
}

/* "t3 = t1": every temporary gets its value only once, so t3 can be replaced by t1 everywhere */
static int propagate_temp_copies(void) {
    int i, j;
    for (i = 0; i < codeCount; i++) {
        Quad *q = &code[i];
        if (is_op(q, "=") && is_temp(q->result) && is_temp(q->arg1)) {
            char from[MAX_ADDRESS], to[MAX_ADDRESS];
            set(from, q->result);
            set(to, q->arg1);
            for (j = 0; j < codeCount; j++) {
                if (is_op(&code[j], "read") || is_op(&code[j], "label") || is_op(&code[j], "goto")) continue;
                if (strcmp(code[j].arg1, from) == 0) set(code[j].arg1, to);
                if (strcmp(code[j].arg2, from) == 0) set(code[j].arg2, to);
            }
            remove_quad(i);
            return 1;
        }
    }
    return 0;
}

static int optimizer1(void) {
    int changed = 0;
    changed |= strength_reduction();
    changed |= common_subexpressions();
    while (propagate_temp_copies()) changed = 1;
    if (changed) optimizer1Changes++;
    return changed;
}

/* ================= Optimizer 2: loops ================= */

/* Is 'name' given a new value anywhere between start and end? */
static int assigned_in(const char *name, int start, int end) {
    int i;
    for (i = start; i <= end; i++) {
        const char *defined = defined_name(&code[i]);
        if (defined != NULL && strcmp(defined, name) == 0) return 1;
    }
    return 0;
}

static int is_invariant_value(const char *value, int start, int end) {
    return value[0] == '\0' || is_const(value) || !assigned_in(value, start, end);
}

/*
 * A jabtak loop in three address code starts with a label L and ends with "goto L"
 * (a jump backwards). A calculation inside the loop is loop-invariant when the values
 * it uses never change inside the loop: it gives the same answer every time round,
 * so it is moved to just before the loop and done only once.
 *
 * Only temporaries are moved, and / and % are never moved, because if the loop runs
 * zero times a division by zero must not happen before it.
 */
static int move_loop_invariants(void) {
    int start, end, i;
    for (start = 0; start < codeCount; start++) {
        if (!is_op(&code[start], "label")) continue;

        for (end = start + 1; end < codeCount; end++) {
            if (is_op(&code[end], "goto") && strcmp(code[end].result, code[start].result) == 0) break;
        }
        if (end == codeCount) continue; /* not a loop */

        for (i = start + 1; i < end; i++) {
            Quad *q = &code[i];
            if ((is_binary(q) || is_unary(q)) && is_temp(q->result) &&
                !is_op(q, "/") && !is_op(q, "%") &&
                is_invariant_value(q->arg1, start, end) && is_invariant_value(q->arg2, start, end)) {
                Quad moved = *q;
                remove_quad(i);
                *insert_quad(start) = moved;
                optimizer2Moves++;
                return 1;
            }
        }
    }
    return 0;
}

static int optimizer2(void) {
    int changed = 0;
    while (move_loop_invariants()) changed = 1;
    return changed;
}

/* ================= main ================= */

int main(int argc, char *argv[]) {
    char outPath[MAX_PATH];
    FILE *out;
    int before, i, changed;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: citu_optimizer2 <input.opt> [output.opt2]\n");
        return 2;
    }
    if (argc == 3) snprintf(outPath, sizeof(outPath), "%s", argv[2]);
    else change_extension(argv[1], ".opt2", outPath, sizeof(outPath));

    if (!read_tac(argv[1])) return 2;
    before = count_instructions();

    /* Moving code out of a loop can make a new common subexpression, so repeat */
    do {
        changed = 0;
        changed |= optimizer1();
        changed |= optimizer2();
    } while (changed);

    out = fopen(outPath, "w");
    if (out == NULL) {
        fprintf(stderr, "Error: cannot write %s\n", outPath);
        return 2;
    }
    for (i = 0; i < codeCount; i++) write_quad(out, &code[i]);
    fclose(out);

    printf("Optimizer 1 and 2: %d instructions before, %d after, %d moved out of loops, wrote %s\n",
           before, count_instructions(), optimizer2Moves, outPath);

    free(code);
    return 0;
}
