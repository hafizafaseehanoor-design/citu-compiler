#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"

#define MAX_DEPTH 512
#define MAX_LINE 1024

static void out_of_memory(void) {
    fprintf(stderr, "Error: out of memory\n");
    exit(2);
}

Node *new_node(const char *kind, const char *value, int line) {
    Node *node = calloc(1, sizeof(Node));
    if (node == NULL) out_of_memory();
    snprintf(node->kind, MAX_KIND, "%s", kind);
    snprintf(node->value, MAX_VALUE, "%s", value);
    node->line = line;
    return node;
}

void add_child(Node *parent, Node *child) {
    if (parent->childCount == parent->childCapacity) {
        parent->childCapacity = parent->childCapacity == 0 ? 4 : parent->childCapacity * 2;
        parent->children = realloc(parent->children, parent->childCapacity * sizeof(Node *));
        if (parent->children == NULL) out_of_memory();
    }
    parent->children[parent->childCount] = child;
    parent->childCount++;
}

void free_tree(Node *node) {
    int i;
    if (node == NULL) return;
    for (i = 0; i < node->childCount; i++) free_tree(node->children[i]);
    free(node->children);
    free(node);
}

int is_statement(const char *kind) {
    return strcmp(kind, "Decl") == 0 || strcmp(kind, "Assign") == 0 ||
           strcmp(kind, "While") == 0 || strcmp(kind, "If") == 0 ||
           strcmp(kind, "Break") == 0 || strcmp(kind, "Print") == 0 ||
           strcmp(kind, "Read") == 0;
}

/*
 * One line of the file looks like:   Kind(value) @line [type]
 * Only Kind is always there. The parts are taken off from the end:
 * first [type], then @line, then (value).
 */
static int parse_line(char *text, char *kind, char *value, char *type, int *line) {
    size_t len = strlen(text);
    char *open;

    kind[0] = value[0] = type[0] = '\0';
    *line = 0;

    if (len > 0 && text[len - 1] == ']') {
        char *start = strrchr(text, '[');
        if (start == NULL || start == text || start[-1] != ' ') return 0;
        if ((size_t)(text + len - 1 - start - 1) >= MAX_TYPE_NAME) return 0;
        snprintf(type, MAX_TYPE_NAME, "%.*s", (int)(text + len - 1 - start - 1), start + 1);
        start[-1] = '\0';
        len = strlen(text);
    }

    if (len > 0 && isdigit((unsigned char)text[len - 1])) {
        char *p = text + len - 1;
        while (p > text && isdigit((unsigned char)p[-1])) p--;
        if (p - text >= 2 && p[-1] == '@' && p[-2] == ' ') {
            *line = atoi(p);
            p[-2] = '\0';
            len = strlen(text);
        }
    }

    open = strchr(text, '(');
    if (open != NULL) {
        if (len == 0 || text[len - 1] != ')') return 0;
        if ((size_t)(open - text) >= MAX_KIND) return 0;
        if ((size_t)(text + len - 1 - open - 1) >= MAX_VALUE) return 0;
        snprintf(kind, MAX_KIND, "%.*s", (int)(open - text), text);
        snprintf(value, MAX_VALUE, "%.*s", (int)(text + len - 1 - open - 1), open + 1);
    } else {
        if (len >= MAX_KIND) return 0;
        snprintf(kind, MAX_KIND, "%s", text);
    }
    return kind[0] != '\0';
}

Node *read_tree(const char *path) {
    char text[MAX_LINE];
    Node *stack[MAX_DEPTH];
    Node *root = NULL;
    int fileLine = 0;
    FILE *in = fopen(path, "r");

    if (in == NULL) {
        fprintf(stderr, "Error: cannot open %s\n", path);
        return NULL;
    }

    while (fgets(text, sizeof(text), in) != NULL) {
        char kind[MAX_KIND], value[MAX_VALUE], type[MAX_TYPE_NAME];
        size_t len = strlen(text);
        int spaces = 0, depth, line;
        Node *node;

        fileLine++;
        if (len > 0 && text[len - 1] == '\n') text[--len] = '\0';
        if (len > 0 && text[len - 1] == '\r') text[--len] = '\0';
        if (len == 0) continue;

        while (text[spaces] == ' ') spaces++;
        depth = spaces / 2;

        if (spaces % 2 != 0 || depth >= MAX_DEPTH || !parse_line(text + spaces, kind, value, type, &line) ||
            (root == NULL && depth != 0) || (root != NULL && (depth == 0 || stack[depth - 1] == NULL))) {
            fprintf(stderr, "Error: %s line %d: bad tree line\n", path, fileLine);
            fclose(in);
            free_tree(root);
            return NULL;
        }

        node = new_node(kind, value, line);
        snprintf(node->type, MAX_TYPE_NAME, "%s", type);

        if (depth == 0) {
            root = node;
        } else {
            /* Nodes without @line (expressions, StmtList, Else) get their parent's line. */
            if (node->line == 0) node->line = stack[depth - 1]->line;
            add_child(stack[depth - 1], node);
        }
        stack[depth] = node;
        if (depth + 1 < MAX_DEPTH) stack[depth + 1] = NULL;
    }
    fclose(in);

    if (root == NULL) fprintf(stderr, "Error: %s is empty\n", path);
    return root;
}

void write_tree(FILE *out, Node *node, int depth, int withTypes) {
    int i;
    fprintf(out, "%*s%s", depth * 2, "", node->kind);
    if (node->value[0] != '\0') fprintf(out, "(%s)", node->value);
    if (is_statement(node->kind)) fprintf(out, " @%d", node->line);
    if (withTypes && node->type[0] != '\0') fprintf(out, " [%s]", node->type);
    fprintf(out, "\n");
    for (i = 0; i < node->childCount; i++) write_tree(out, node->children[i], depth + 1, withTypes);
}
