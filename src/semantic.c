/*
 * Citu semantic analyzer: reads a .ast file and a .sym file,
 * checks the meaning of the program and writes a .sem file and a .err file.
 * Usage: citu_semantic <input.ast> [input.sym] [output.sem] [output.err]
 *
 * Rules checked:
 *   1. A variable must be declared before it is used.
 *   2. A variable cannot be declared twice.
 *   3. Array size must be greater than 0, and an array cannot have an initial value.
 *   4. nikal is only allowed inside a jabtak loop.
 *   5. Types must be compatible (a real value put into an integer variable gives a warning).
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "token.h"

#define MAX_MESSAGE 512

typedef struct {
    char name[MAX_VALUE];
    char type[MAX_TYPE_NAME];
    int isArray;
    int size;
    int line;
    int declared; /* 1 after the analyzer has passed its declaration */
} Symbol;

static Symbol *symbols = NULL;
static int symbolCount = 0;
static int symbolCapacity = 0;

/* Errors and warnings, in the order they are found */
static char (*messages)[MAX_MESSAGE] = NULL;
static int messageCount = 0;
static int messageCapacity = 0;
static int errorCount = 0;
static int warningCount = 0;

static int loopDepth = 0; /* how many jabtak loops we are inside */

static const char *ERROR_TYPE = "error";
static const char *RESULT_TYPE = "int32"; /* type of a comparison or aur/ya/nahi */

/* ---------- errors and warnings ---------- */

static void report(int line, const char *level, const char *format, ...) {
    va_list args;
    char text[MAX_MESSAGE - 32];

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    if (messageCount == messageCapacity) {
        messageCapacity = messageCapacity == 0 ? 16 : messageCapacity * 2;
        messages = realloc(messages, messageCapacity * sizeof(*messages));
        if (messages == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(2);
        }
    }
    snprintf(messages[messageCount], MAX_MESSAGE, "%d: %s: %s", line, level, text);
    messageCount++;

    if (strcmp(level, "ERROR") == 0) errorCount++;
    else warningCount++;
}

/* ---------- symbol table ---------- */

static Symbol *find_symbol(const char *name) {
    int i;
    for (i = 0; i < symbolCount; i++) {
        if (strcmp(symbols[i].name, name) == 0) return &symbols[i];
    }
    return NULL;
}

static Symbol *add_symbol(const char *name, const char *type, int isArray, int size, int line) {
    Symbol *s;
    if (symbolCount == symbolCapacity) {
        symbolCapacity = symbolCapacity == 0 ? 16 : symbolCapacity * 2;
        symbols = realloc(symbols, symbolCapacity * sizeof(Symbol));
        if (symbols == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(2);
        }
    }
    s = &symbols[symbolCount];
    symbolCount++;
    snprintf(s->name, MAX_VALUE, "%s", name);
    snprintf(s->type, MAX_TYPE_NAME, "%s", type);
    s->isArray = isArray;
    s->size = size;
    s->line = line;
    s->declared = 0;
    return s;
}

/* Removes spaces from both ends of s. */
static char *trim(char *s) {
    char *end;
    while (*s == ' ' || *s == '\t') s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' || end[-1] == '\r')) end--;
    *end = '\0';
    return s;
}

/* Each line of a .sym file is: name | type | isArray | size | line */
static int read_symbols(const char *path) {
    char text[1024];
    int fileLine = 0;
    FILE *in = fopen(path, "r");

    if (in == NULL) {
        fprintf(stderr, "Error: cannot open %s\n", path);
        return 0;
    }
    while (fgets(text, sizeof(text), in) != NULL) {
        char *cols[5];
        char *p = text;
        int c;

        fileLine++;
        if (*trim(text) == '\0') continue;

        for (c = 0; c < 5; c++) {
            char *bar = strchr(p, '|');
            if (c < 4 && bar == NULL) break;
            if (bar != NULL) *bar = '\0';
            cols[c] = trim(p);
            p = bar != NULL ? bar + 1 : p + strlen(p);
        }
        if (c < 5 || strlen(cols[0]) >= MAX_VALUE || strlen(cols[1]) >= MAX_TYPE_NAME) {
            fprintf(stderr, "Error: %s line %d: bad symbol line\n", path, fileLine);
            fclose(in);
            return 0;
        }
        add_symbol(cols[0], cols[1], strcmp(cols[2], "true") == 0, atoi(cols[3]), atoi(cols[4]));
    }
    fclose(in);
    return 1;
}

/* ---------- types ---------- */

static int is_real(const char *t) { return strcmp(t, "real") == 0; }
static int is_error(const char *t) { return strcmp(t, ERROR_TYPE) == 0; }

/* Smaller number = smaller type. Used to find the result type of + - * / % */
static int type_rank(const char *t) {
    if (strcmp(t, "char") == 0) return 1;
    if (strcmp(t, "int16") == 0) return 2;
    if (strcmp(t, "uint16") == 0) return 3;
    if (strcmp(t, "int32") == 0) return 4;
    if (strcmp(t, "uint32") == 0) return 5;
    return 6; /* real */
}

static const char *wider_type(const char *a, const char *b) {
    return type_rank(a) >= type_rank(b) ? a : b;
}

/* Type of a constant: 'A' is char, 3.14 is real, 25 is int32 */
static const char *const_type(const char *value) {
    if (value[0] == '\'') return "char";
    if (strchr(value, '.') != NULL) return "real";
    return "int32";
}

static const char *set_type(Node *node, const char *type) {
    size_t length = strlen(type);
    if (length >= MAX_TYPE_NAME) length = MAX_TYPE_NAME - 1;
    memcpy(node->type, type, length);
    node->type[length] = '\0';
    return node->type;
}

/* Rule 5: a real value put into an integer or char variable gives a warning. */
static void check_assign_types(const char *targetType, const char *valueType, const char *name, int line) {
    if (is_error(targetType) || is_error(valueType)) return;
    if (is_real(valueType) && !is_real(targetType)) {
        report(line, "WARNING", "real value assigned to %s variable '%s'", targetType, name);
    }
}

/* ---------- checking expressions ---------- */

static const char *check_expr(Node *node);

/* Rule 1: the variable must be declared, and declared before this line. */
static Symbol *use_symbol(Node *id) {
    Symbol *s = find_symbol(id->value);
    if (s == NULL) {
        report(id->line, "ERROR", "variable '%s' used but not declared", id->value);
        return NULL;
    }
    if (!s->declared) {
        report(id->line, "ERROR", "variable '%s' used before its declaration on line %d", id->value, s->line);
        return NULL;
    }
    return s;
}

/* A plain variable name (not an array element). */
static const char *check_id(Node *id) {
    Symbol *s = use_symbol(id);
    if (s == NULL) return set_type(id, ERROR_TYPE);
    if (s->isArray) {
        report(id->line, "ERROR", "array '%s' used without an index", id->value);
        return set_type(id, ERROR_TYPE);
    }
    return set_type(id, s->type);
}

/* An array element: Index has children Id and the index expression. */
static const char *check_index(Node *index) {
    Node *id = index->children[0];
    Node *position = index->children[1];
    Symbol *s = use_symbol(id);
    const char *positionType = check_expr(position);

    if (s == NULL) {
        set_type(id, ERROR_TYPE);
        return set_type(index, ERROR_TYPE);
    }
    set_type(id, s->type);

    if (!s->isArray) {
        report(index->line, "ERROR", "variable '%s' is not an array", id->value);
        return set_type(index, ERROR_TYPE);
    }
    if (is_real(positionType)) {
        report(index->line, "ERROR", "array index of '%s' must be an integer", id->value);
        return set_type(index, ERROR_TYPE);
    }
    if (strcmp(position->kind, "Const") == 0 && strcmp(const_type(position->value), "int32") == 0 &&
        atol(position->value) >= s->size) {
        report(index->line, "ERROR", "index %s is out of range for array '%s' of size %d",
               position->value, id->value, s->size);
        return set_type(index, ERROR_TYPE);
    }
    return set_type(index, s->type);
}

static const char *check_binop(Node *node) {
    const char *op = node->value;
    const char *left = check_expr(node->children[0]);
    const char *right = check_expr(node->children[1]);

    if (is_error(left) || is_error(right)) return set_type(node, ERROR_TYPE);

    if (strcmp(op, "aur") == 0 || strcmp(op, "ya") == 0) return set_type(node, RESULT_TYPE);

    if (strcmp(op, "=") == 0 || strcmp(op, "!=") == 0 || strcmp(op, "<") == 0 ||
        strcmp(op, ">") == 0 || strcmp(op, "<=") == 0 || strcmp(op, ">=") == 0) {
        return set_type(node, RESULT_TYPE);
    }

    if (strcmp(op, "%") == 0 && (is_real(left) || is_real(right))) {
        report(node->line, "ERROR", "operator %% needs integer values, not real");
        return set_type(node, ERROR_TYPE);
    }

    /* + - * / % : the result has the bigger of the two types */
    return set_type(node, wider_type(left, right));
}

static const char *check_expr(Node *node) {
    if (strcmp(node->kind, "Const") == 0) return set_type(node, const_type(node->value));
    if (strcmp(node->kind, "Id") == 0) return check_id(node);
    if (strcmp(node->kind, "Index") == 0) return check_index(node);
    if (strcmp(node->kind, "BinOp") == 0) return check_binop(node);

    if (strcmp(node->kind, "UnOp") == 0) {
        const char *operand = check_expr(node->children[0]);
        if (is_error(operand)) return set_type(node, ERROR_TYPE);
        if (strcmp(node->value, "nahi") == 0) return set_type(node, RESULT_TYPE);
        return set_type(node, operand);
    }

    fprintf(stderr, "Error: unknown expression node '%s'\n", node->kind);
    exit(2);
}

/* The left side of medalo, or the variable inside parho: Id or Index */
static const char *check_target(Node *node) {
    if (strcmp(node->kind, "Index") == 0) return check_index(node);
    return check_id(node);
}

/* ---------- checking statements ---------- */

static void check_stmt_list(Node *list);

/* Decl has children: Id, optional ArraySize, optional initial value */
static void check_decl(Node *decl) {
    Node *id = decl->children[0];
    Node *arraySize = NULL;
    Node *init = NULL;
    Symbol *s;
    int i;

    for (i = 1; i < decl->childCount; i++) {
        if (strcmp(decl->children[i]->kind, "ArraySize") == 0) arraySize = decl->children[i];
        else init = decl->children[i];
    }

    /* The initial value is checked before the variable exists,
       so "int16 x medalo x;" is an error. */
    if (init != NULL) {
        const char *initType = check_expr(init);
        if (arraySize != NULL) {
            report(decl->line, "ERROR", "array '%s' cannot be given an initial value", id->value);
        } else {
            check_assign_types(decl->value, initType, id->value, decl->line);
        }
    }

    /* Rule 3 */
    if (arraySize != NULL && atol(arraySize->value) <= 0) {
        report(decl->line, "ERROR", "array '%s' must have a size greater than 0", id->value);
    }

    /* Rule 2 */
    s = find_symbol(id->value);
    if (s == NULL) {
        s = add_symbol(id->value, decl->value, arraySize != NULL,
                       arraySize != NULL ? atoi(arraySize->value) : 1, decl->line);
    }
    if (s->declared) {
        report(decl->line, "ERROR", "variable '%s' is declared twice (first declaration on line %d)",
               id->value, s->line);
    }
    s->declared = 1;
    set_type(id, decl->value);
}

static void check_stmt(Node *stmt) {
    const char *kind = stmt->kind;

    if (strcmp(kind, "Decl") == 0) {
        check_decl(stmt);
    } else if (strcmp(kind, "Assign") == 0) {
        Node *target = stmt->children[0];
        const char *targetType = check_target(target);
        const char *valueType = check_expr(stmt->children[1]);
        const char *name = strcmp(target->kind, "Index") == 0 ? target->children[0]->value : target->value;
        check_assign_types(targetType, valueType, name, stmt->line);
    } else if (strcmp(kind, "While") == 0) {
        check_expr(stmt->children[0]);
        loopDepth++;
        check_stmt_list(stmt->children[1]);
        loopDepth--;
    } else if (strcmp(kind, "If") == 0) {
        check_expr(stmt->children[0]);
        check_stmt_list(stmt->children[1]);
        if (stmt->childCount == 3) check_stmt_list(stmt->children[2]->children[0]);
    } else if (strcmp(kind, "Break") == 0) {
        /* Rule 4 */
        if (loopDepth == 0) report(stmt->line, "ERROR", "nikal used outside a jabtak loop");
    } else if (strcmp(kind, "Print") == 0) {
        if (strcmp(stmt->children[0]->kind, "String") != 0) check_expr(stmt->children[0]);
    } else if (strcmp(kind, "Read") == 0) {
        check_target(stmt->children[0]);
    } else {
        fprintf(stderr, "Error: unknown statement node '%s'\n", kind);
        exit(2);
    }
}

static void check_stmt_list(Node *list) {
    int i;
    for (i = 0; i < list->childCount; i++) check_stmt(list->children[i]);
}

/* ---------- main ---------- */

int main(int argc, char *argv[]) {
    char symPath[MAX_PATH], semPath[MAX_PATH], errPath[MAX_PATH];
    Node *program;
    FILE *semOut;
    FILE *errOut;
    int i;

    if (argc < 2 || argc > 5) {
        fprintf(stderr, "Usage: citu_semantic <input.ast> [input.sym] [output.sem] [output.err]\n");
        return 2;
    }
    if (argc >= 3) snprintf(symPath, sizeof(symPath), "%s", argv[2]);
    else change_extension(argv[1], ".sym", symPath, sizeof(symPath));
    if (argc >= 4) snprintf(semPath, sizeof(semPath), "%s", argv[3]);
    else change_extension(argv[1], ".sem", semPath, sizeof(semPath));
    if (argc >= 5) snprintf(errPath, sizeof(errPath), "%s", argv[4]);
    else change_extension(argv[1], ".err", errPath, sizeof(errPath));

    program = read_tree(argv[1]);
    if (program == NULL) return 2;
    if (strcmp(program->kind, "Program") != 0) {
        fprintf(stderr, "Error: %s does not start with Program\n", argv[1]);
        return 2;
    }
    if (!read_symbols(symPath)) return 2;

    check_stmt_list(program);

    semOut = fopen(semPath, "w");
    errOut = fopen(errPath, "w");
    if (semOut == NULL || errOut == NULL) {
        fprintf(stderr, "Error: cannot write output files\n");
        return 2;
    }
    write_tree(semOut, program, 0, 1);
    for (i = 0; i < messageCount; i++) {
        fprintf(errOut, "%s\n", messages[i]);
        fprintf(stderr, "%s\n", messages[i]);
    }
    fclose(semOut);
    fclose(errOut);

    printf("Semantic analyzer: %d errors, %d warnings, wrote %s and %s\n",
           errorCount, warningCount, semPath, errPath);

    free_tree(program);
    free(symbols);
    free(messages);
    return errorCount > 0 ? 1 : 0;
}
