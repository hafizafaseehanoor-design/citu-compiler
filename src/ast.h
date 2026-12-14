#ifndef CITU_AST_H
#define CITU_AST_H

#include <stdio.h>

#define MAX_KIND 16
#define MAX_VALUE 256
#define MAX_TYPE_NAME 16

/* AST node. 'type' is empty in a .ast file and filled by the semantic analyzer. */
typedef struct Node {
    char kind[MAX_KIND];
    char value[MAX_VALUE];
    char type[MAX_TYPE_NAME];
    int line;
    struct Node **children;
    int childCount;
    int childCapacity;
} Node;

Node *new_node(const char *kind, const char *value, int line);
void add_child(Node *parent, Node *child);
void free_tree(Node *node);

/* Reads a tree written as indented text (.ast or .sem). Returns NULL on error. */
Node *read_tree(const char *path);

/* Writes a tree as indented text. If withTypes is 1, node types are written as [type]. */
void write_tree(FILE *out, Node *node, int depth, int withTypes);

int is_statement(const char *kind);

#endif
