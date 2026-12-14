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

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "token.h"

#define MAX_ADDRESS 256
#define MAX_LINE 1024

/* One three address instruction, the same as in codegen.c */
typedef struct {
    char op[16];
    char arg1[MAX_ADDRESS];
    char arg2[MAX_ADDRESS];
    char result[MAX_ADDRESS];
} Quad;

static Quad *code = NULL;
static int codeCount = 0;
static int codeCapacity = 0;

/* ---------- helpers ---------- */

static void set(char *dest, const char *text) {
    snprintf(dest, MAX_ADDRESS, "%s", text);
}

static void set_op(Quad *q, const char *op) {
    size_t length = strlen(op);
    if (length >= sizeof(q->op)) length = sizeof(q->op) - 1;
    memcpy(q->op, op, length);
    q->op[length] = '\0';
}

static Quad *add_quad(void) {
    if (codeCount == codeCapacity) {
        codeCapacity = codeCapacity == 0 ? 64 : codeCapacity * 2;
        code = realloc(code, codeCapacity * sizeof(Quad));
        if (code == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(2);
        }
    }
    memset(&code[codeCount], 0, sizeof(Quad));
    return &code[codeCount++];
}

static void remove_quad(int index) {
    memmove(&code[index], &code[index + 1], (codeCount - index - 1) * sizeof(Quad));
    codeCount--;
}

static int is_op(const Quad *q, const char *op) { return strcmp(q->op, op) == 0; }

/* t1, t2, ... */
static int is_temp(const char *s) {
    int i;
    if (s[0] != 't' || s[1] == '\0') return 0;
    for (i = 1; s[i] != '\0'; i++) {
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    return 1;
}

/* 25 or -25 */
static int is_int_const(const char *s) {
    int i = s[0] == '-' ? 1 : 0;
    if (s[i] == '\0') return 0;
    for (; s[i] != '\0'; i++) {
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    return 1;
}

/* 25, -25, 3.14 or 'A' */
static int is_const(const char *s) {
    int i = s[0] == '-' ? 1 : 0, dots = 0;
    if (s[0] == '\'') return 1;
    if (!isdigit((unsigned char)s[i])) return 0;
    for (; s[i] != '\0'; i++) {
        if (s[i] == '.') dots++;
        else if (!isdigit((unsigned char)s[i])) return 0;
    }
    return dots <= 1;
}

/* Instructions that compute a value into 'result' */
static int is_binary(const Quad *q) {
    return q->arg2[0] != '\0' && !is_op(q, "=[]") && !is_op(q, "[]=");
}
static int is_unary(const Quad *q) {
    return (is_op(q, "-") || is_op(q, "nahi")) && q->arg2[0] == '\0';
}
static int defines_result(const Quad *q) {
    return is_op(q, "=") || is_op(q, "=[]") || is_binary(q) || is_unary(q);
}

/* How many times 'name' is read (used as a value) in the whole program */
static int count_uses(const char *name) {
    int i, uses = 0;
    for (i = 0; i < codeCount; i++) {
        const Quad *q = &code[i];
        if (is_op(q, "read") || is_op(q, "label") || is_op(q, "goto")) continue;
        if (strcmp(q->arg1, name) == 0) uses++;
        if (strcmp(q->arg2, name) == 0) uses++;
    }
    return uses;
}

static int label_is_used(const char *label) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if ((is_op(&code[i], "goto") || is_op(&code[i], "ifFalse")) && strcmp(code[i].result, label) == 0) return 1;
    }
    return 0;
}

/* ---------- reading the .tac file ---------- */

/* Splits a line into words. A character constant like ' ' stays one word. */
static int split_words(const char *line, char words[][MAX_ADDRESS], int max) {
    int count = 0;
    const char *p = line;
    while (*p != '\0' && count < max) {
        int length = 0;
        while (*p == ' ') p++;
        if (*p == '\0') break;
        while (*p != '\0' && *p != ' ' && length < MAX_ADDRESS - 4) {
            if (*p == '\'' && p[1] != '\0' && p[2] == '\'') {
                memcpy(words[count] + length, p, 3);
                length += 3;
                p += 3;
            } else {
                words[count][length++] = *p++;
            }
        }
        words[count][length] = '\0';
        count++;
    }
    return count;
}

/* Splits "a[i]" into "a" and "i". Returns 0 if there is no [ ]. */
static int split_index(const char *word, char *name, char *position) {
    const char *open = strchr(word, '[');
    size_t length = strlen(word);
    if (open == NULL || length == 0 || word[length - 1] != ']') return 0;
    snprintf(name, MAX_ADDRESS, "%.*s", (int)(open - word), word);
    snprintf(position, MAX_ADDRESS, "%.*s", (int)(word + length - 1 - open - 1), open + 1);
    return 1;
}

static int parse_line(const char *s, Quad *q) {
    char words[6][MAX_ADDRESS];
    char name[MAX_ADDRESS], position[MAX_ADDRESS];
    size_t length = strlen(s);
    int n;

    if (length > 1 && s[length - 1] == ':' && strchr(s, ' ') == NULL) {
        set_op(q, "label");
        snprintf(q->result, MAX_ADDRESS, "%.*s", (int)(length - 1), s);
        return 1;
    }
    if (strncmp(s, "print ", 6) == 0) { set_op(q, "print"); set(q->arg1, s + 6); return 1; }
    if (strncmp(s, "read ", 5) == 0) { set_op(q, "read"); set(q->arg1, s + 5); return 1; }

    n = split_words(s, words, 6);
    if (n == 2 && strcmp(words[0], "goto") == 0) {
        set_op(q, "goto"); set(q->result, words[1]); return 1;
    }
    if (n == 4 && strcmp(words[0], "ifFalse") == 0 && strcmp(words[2], "goto") == 0) {
        set_op(q, "ifFalse"); set(q->arg1, words[1]); set(q->result, words[3]); return 1;
    }
    if (n < 3 || strcmp(words[1], "=") != 0) return 0;

    if (n == 3 && split_index(words[0], name, position)) {
        /* a[i] = x */
        set_op(q, "[]="); set(q->result, name); set(q->arg1, position); set(q->arg2, words[2]);
    } else if (n == 3 && split_index(words[2], name, position)) {
        /* x = a[i] */
        set_op(q, "=[]"); set(q->result, words[0]); set(q->arg1, name); set(q->arg2, position);
    } else if (n == 3) {
        /* x = y */
        set_op(q, "="); set(q->result, words[0]); set(q->arg1, words[2]);
    } else if (n == 4) {
        /* x = op y */
        set_op(q, words[2]); set(q->result, words[0]); set(q->arg1, words[3]);
    } else if (n == 5) {
        /* x = y op z */
        set_op(q, words[3]); set(q->result, words[0]); set(q->arg1, words[2]); set(q->arg2, words[4]);
    } else {
        return 0;
    }
    return 1;
}

static int read_tac(const char *path) {
    char text[MAX_LINE];
    int fileLine = 0;
    FILE *in = fopen(path, "r");

    if (in == NULL) {
        fprintf(stderr, "Error: cannot open %s\n", path);
        return 0;
    }
    while (fgets(text, sizeof(text), in) != NULL) {
        char *s = text;
        size_t length;

        fileLine++;
        length = strlen(s);
        while (length > 0 && (s[length - 1] == '\n' || s[length - 1] == '\r')) s[--length] = '\0';
        while (*s == ' ') s++;
        if (*s == '\0') continue;

        if (!parse_line(s, add_quad())) {
            fprintf(stderr, "Error: %s line %d: cannot read instruction\n", path, fileLine);
            fclose(in);
            return 0;
        }
    }
    fclose(in);
    return 1;
}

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

/* ---------- writing the .opt file (same format as .tac) ---------- */

static void write_quad(FILE *out, const Quad *q) {
    if (is_op(q, "label")) fprintf(out, "%s:\n", q->result);
    else if (is_op(q, "goto")) fprintf(out, "    goto %s\n", q->result);
    else if (is_op(q, "ifFalse")) fprintf(out, "    ifFalse %s goto %s\n", q->arg1, q->result);
    else if (is_op(q, "print")) fprintf(out, "    print %s\n", q->arg1);
    else if (is_op(q, "read")) fprintf(out, "    read %s\n", q->arg1);
    else if (is_op(q, "=")) fprintf(out, "    %s = %s\n", q->result, q->arg1);
    else if (is_op(q, "=[]")) fprintf(out, "    %s = %s[%s]\n", q->result, q->arg1, q->arg2);
    else if (is_op(q, "[]=")) fprintf(out, "    %s[%s] = %s\n", q->result, q->arg1, q->arg2);
    else if (q->arg2[0] == '\0') fprintf(out, "    %s = %s %s\n", q->result, q->op, q->arg1);
    else fprintf(out, "    %s = %s %s %s\n", q->result, q->arg1, q->op, q->arg2);
}

static int count_instructions(void) {
    int i, count = 0;
    for (i = 0; i < codeCount; i++) {
        if (!is_op(&code[i], "label")) count++;
    }
    return count;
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
