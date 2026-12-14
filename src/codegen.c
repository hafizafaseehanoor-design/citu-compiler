/*
 * Citu intermediate code generator: reads a .sem file and writes a .tac file
 * with three address code.
 * Usage: citu_codegen <input.sem> [output.tac]
 *
 * Instruction forms (spec section 4.5):
 *   x = y op z      x = op y      x = y
 *   x = a[i]        a[i] = x
 *   L1:             goto L1       ifFalse x goto L1
 *   print x         read x
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "token.h"

#define MAX_ADDRESS 256
#define MAX_LOOP_DEPTH 256

/* One three address instruction */
typedef struct {
    char op[16];
    char arg1[MAX_ADDRESS];
    char arg2[MAX_ADDRESS];
    char result[MAX_ADDRESS];
} Quad;

static Quad *code = NULL;
static int codeCount = 0;
static int codeCapacity = 0;

static int tempCount = 0;  /* last temporary used: t1, t2, ... */
static int labelCount = 0; /* last label used: L1, L2, ... */

/* End label of each jabtak we are inside, so nikal knows where to jump */
static char loopEnds[MAX_LOOP_DEPTH][16];
static int loopDepth = 0;

/* ---------- making instructions ---------- */

static void emit(const char *op, const char *arg1, const char *arg2, const char *result) {
    Quad *q;
    if (codeCount == codeCapacity) {
        codeCapacity = codeCapacity == 0 ? 64 : codeCapacity * 2;
        code = realloc(code, codeCapacity * sizeof(Quad));
        if (code == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(2);
        }
    }
    q = &code[codeCount];
    codeCount++;
    snprintf(q->op, sizeof(q->op), "%s", op);
    snprintf(q->arg1, MAX_ADDRESS, "%s", arg1);
    snprintf(q->arg2, MAX_ADDRESS, "%s", arg2);
    snprintf(q->result, MAX_ADDRESS, "%s", result);
}

static void new_temp(char *out) {
    tempCount++;
    snprintf(out, MAX_ADDRESS, "t%d", tempCount);
}

static void new_label(char *out) {
    labelCount++;
    snprintf(out, 16, "L%d", labelCount);
}

/* In three address code, = is written == so it is not mixed up with copy. */
static const char *tac_operator(const char *op) {
    return strcmp(op, "=") == 0 ? "==" : op;
}

/* ---------- expressions ---------- */

/*
 * Generates the code for an expression and writes into 'out' the address
 * that holds its value: a constant, a variable name or a temporary.
 */
static void gen_expr(Node *node, char *out) {
    if (strcmp(node->kind, "Const") == 0 || strcmp(node->kind, "Id") == 0) {
        snprintf(out, MAX_ADDRESS, "%s", node->value);
        return;
    }

    if (strcmp(node->kind, "Index") == 0) {
        /* t = a[i] */
        char position[MAX_ADDRESS];
        gen_expr(node->children[1], position);
        new_temp(out);
        emit("=[]", node->children[0]->value, position, out);
        return;
    }

    if (strcmp(node->kind, "BinOp") == 0) {
        /* t = left op right */
        char left[MAX_ADDRESS], right[MAX_ADDRESS];
        gen_expr(node->children[0], left);
        gen_expr(node->children[1], right);
        new_temp(out);
        emit(tac_operator(node->value), left, right, out);
        return;
    }

    if (strcmp(node->kind, "UnOp") == 0) {
        /* t = op operand */
        char operand[MAX_ADDRESS];
        gen_expr(node->children[0], operand);
        new_temp(out);
        emit(node->value, operand, "", out);
        return;
    }

    fprintf(stderr, "Error: unknown expression node '%s'\n", node->kind);
    exit(2);
}

/* Puts the value at 'value' into a variable or an array element. */
static void gen_store(Node *target, const char *value) {
    if (strcmp(target->kind, "Index") == 0) {
        /* a[i] = x */
        char position[MAX_ADDRESS];
        gen_expr(target->children[1], position);
        emit("[]=", position, value, target->children[0]->value);
    } else {
        /* x = y */
        emit("=", value, "", target->value);
    }
}

/* ---------- statements ---------- */

static void gen_stmt_list(Node *list);

static void gen_while(Node *loop) {
    char start[16], end[16], condition[MAX_ADDRESS];

    new_label(start);
    new_label(end);

    emit("label", "", "", start);
    gen_expr(loop->children[0], condition);
    emit("ifFalse", condition, "", end);

    if (loopDepth == MAX_LOOP_DEPTH) {
        fprintf(stderr, "Error: loops nested too deeply\n");
        exit(2);
    }
    snprintf(loopEnds[loopDepth], 16, "%s", end);
    loopDepth++;
    gen_stmt_list(loop->children[1]);
    loopDepth--;

    emit("goto", "", "", start);
    emit("label", "", "", end);
}

static void gen_if(Node *ifNode) {
    char condition[MAX_ADDRESS];

    if (ifNode->childCount == 2) {
        /* agar without warna */
        char end[16];
        new_label(end);
        gen_expr(ifNode->children[0], condition);
        emit("ifFalse", condition, "", end);
        gen_stmt_list(ifNode->children[1]);
        emit("label", "", "", end);
    } else {
        /* agar with warna */
        char elseLabel[16], end[16];
        new_label(elseLabel);
        new_label(end);
        gen_expr(ifNode->children[0], condition);
        emit("ifFalse", condition, "", elseLabel);
        gen_stmt_list(ifNode->children[1]);
        emit("goto", "", "", end);
        emit("label", "", "", elseLabel);
        gen_stmt_list(ifNode->children[2]->children[0]);
        emit("label", "", "", end);
    }
}

static void gen_stmt(Node *stmt) {
    const char *kind = stmt->kind;
    char value[MAX_ADDRESS];

    if (strcmp(kind, "Decl") == 0) {
        /* Only a declaration with an initial value makes code: x = value */
        Node *last = stmt->children[stmt->childCount - 1];
        if (stmt->childCount > 1 && strcmp(last->kind, "ArraySize") != 0) {
            gen_expr(last, value);
            emit("=", value, "", stmt->children[0]->value);
        }
    } else if (strcmp(kind, "Assign") == 0) {
        gen_expr(stmt->children[1], value);
        gen_store(stmt->children[0], value);
    } else if (strcmp(kind, "While") == 0) {
        gen_while(stmt);
    } else if (strcmp(kind, "If") == 0) {
        gen_if(stmt);
    } else if (strcmp(kind, "Break") == 0) {
        /* nikal jumps to the end of the nearest jabtak */
        if (loopDepth == 0) {
            fprintf(stderr, "Error: nikal outside a loop (run the semantic analyzer first)\n");
            exit(2);
        }
        emit("goto", "", "", loopEnds[loopDepth - 1]);
    } else if (strcmp(kind, "Print") == 0) {
        Node *item = stmt->children[0];
        if (strcmp(item->kind, "String") == 0) {
            emit("print", item->value, "", "");
        } else {
            gen_expr(item, value);
            emit("print", value, "", "");
        }
    } else if (strcmp(kind, "Read") == 0) {
        Node *target = stmt->children[0];
        if (strcmp(target->kind, "Index") == 0) {
            /* read t, then a[i] = t */
            char temp[MAX_ADDRESS];
            new_temp(temp);
            emit("read", temp, "", "");
            gen_store(target, temp);
        } else {
            emit("read", target->value, "", "");
        }
    } else {
        fprintf(stderr, "Error: unknown statement node '%s'\n", kind);
        exit(2);
    }
}

static void gen_stmt_list(Node *list) {
    int i;
    for (i = 0; i < list->childCount; i++) gen_stmt(list->children[i]);
}

/* ---------- writing the .tac file ---------- */

static void write_quad(FILE *out, const Quad *q) {
    if (strcmp(q->op, "label") == 0) fprintf(out, "%s:\n", q->result);
    else if (strcmp(q->op, "goto") == 0) fprintf(out, "    goto %s\n", q->result);
    else if (strcmp(q->op, "ifFalse") == 0) fprintf(out, "    ifFalse %s goto %s\n", q->arg1, q->result);
    else if (strcmp(q->op, "print") == 0) fprintf(out, "    print %s\n", q->arg1);
    else if (strcmp(q->op, "read") == 0) fprintf(out, "    read %s\n", q->arg1);
    else if (strcmp(q->op, "=") == 0) fprintf(out, "    %s = %s\n", q->result, q->arg1);
    else if (strcmp(q->op, "=[]") == 0) fprintf(out, "    %s = %s[%s]\n", q->result, q->arg1, q->arg2);
    else if (strcmp(q->op, "[]=") == 0) fprintf(out, "    %s[%s] = %s\n", q->result, q->arg1, q->arg2);
    else if (q->arg2[0] == '\0') fprintf(out, "    %s = %s %s\n", q->result, q->op, q->arg1);
    else fprintf(out, "    %s = %s %s %s\n", q->result, q->arg1, q->op, q->arg2);
}

int main(int argc, char *argv[]) {
    char tacPath[MAX_PATH];
    Node *program;
    FILE *out;
    int i;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: citu_codegen <input.sem> [output.tac]\n");
        return 2;
    }
    if (argc == 3) snprintf(tacPath, sizeof(tacPath), "%s", argv[2]);
    else change_extension(argv[1], ".tac", tacPath, sizeof(tacPath));

    program = read_tree(argv[1]);
    if (program == NULL) return 2;
    if (strcmp(program->kind, "Program") != 0) {
        fprintf(stderr, "Error: %s does not start with Program\n", argv[1]);
        return 2;
    }

    gen_stmt_list(program);

    out = fopen(tacPath, "w");
    if (out == NULL) {
        fprintf(stderr, "Error: cannot write %s\n", tacPath);
        return 2;
    }
    for (i = 0; i < codeCount; i++) write_quad(out, &code[i]);
    fclose(out);

    printf("Code generator: %d instructions, %d temporaries, %d labels, wrote %s\n",
           codeCount, tempCount, labelCount, tacPath);

    free_tree(program);
    free(code);
    return 0;
}
