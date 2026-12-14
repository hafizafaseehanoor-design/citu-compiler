/*
 * Three address code shared by the optimizers: the Quad list,
 * helper questions about instructions, and reading and writing .tac files.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "tac.h"

#define MAX_LINE 1024

Quad *code = NULL;
int codeCount = 0;
static int codeCapacity = 0;

void set(char *dest, const char *text) {
    snprintf(dest, MAX_ADDRESS, "%s", text);
}

void set_op(Quad *q, const char *op) {
    size_t length = strlen(op);
    if (length >= sizeof(q->op)) length = sizeof(q->op) - 1;
    memcpy(q->op, op, length);
    q->op[length] = '\0';
}

Quad *add_quad(void) {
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

void remove_quad(int index) {
    memmove(&code[index], &code[index + 1], (codeCount - index - 1) * sizeof(Quad));
    codeCount--;
}

Quad *insert_quad(int index) {
    add_quad();
    memmove(&code[index + 1], &code[index], (codeCount - 1 - index) * sizeof(Quad));
    memset(&code[index], 0, sizeof(Quad));
    return &code[index];
}

int is_op(const Quad *q, const char *op) { return strcmp(q->op, op) == 0; }

/* t1, t2, ... */
int is_temp(const char *s) {
    int i;
    if (s[0] != 't' || s[1] == '\0') return 0;
    for (i = 1; s[i] != '\0'; i++) {
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    return 1;
}

/* 25 or -25 */
int is_int_const(const char *s) {
    int i = s[0] == '-' ? 1 : 0;
    if (s[i] == '\0') return 0;
    for (; s[i] != '\0'; i++) {
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    return 1;
}

/* 25, -25, 3.14 or 'A' */
int is_const(const char *s) {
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
int is_binary(const Quad *q) {
    return q->arg2[0] != '\0' && !is_op(q, "=[]") && !is_op(q, "[]=");
}
int is_unary(const Quad *q) {
    return (is_op(q, "-") || is_op(q, "nahi")) && q->arg2[0] == '\0';
}
int defines_result(const Quad *q) {
    return is_op(q, "=") || is_op(q, "=[]") || is_binary(q) || is_unary(q);
}

/* How many times 'name' is read (used as a value) in the whole program */
int count_uses(const char *name) {
    int i, uses = 0;
    for (i = 0; i < codeCount; i++) {
        const Quad *q = &code[i];
        if (is_op(q, "read") || is_op(q, "label") || is_op(q, "goto")) continue;
        if (strcmp(q->arg1, name) == 0) uses++;
        if (strcmp(q->arg2, name) == 0) uses++;
    }
    return uses;
}

int label_is_used(const char *label) {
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

int read_tac(const char *path) {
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

/* ---------- writing ---------- */

void write_quad(FILE *out, const Quad *q) {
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

int count_instructions(void) {
    int i, count = 0;
    for (i = 0; i < codeCount; i++) {
        if (!is_op(&code[i], "label")) count++;
    }
    return count;
}
