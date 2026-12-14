#ifndef CITU_TAC_H
#define CITU_TAC_H

#include <stdio.h>

#define MAX_ADDRESS 256

/* One three address instruction (spec section 3.6) */
typedef struct {
    char op[16];
    char arg1[MAX_ADDRESS];
    char arg2[MAX_ADDRESS];
    char result[MAX_ADDRESS];
} Quad;

/* The whole program: a growing array of instructions */
extern Quad *code;
extern int codeCount;

/* Changing the list */
Quad *add_quad(void);
Quad *insert_quad(int index);
void remove_quad(int index);
void set(char *dest, const char *text);
void set_op(Quad *q, const char *op);

/* Questions about an instruction or a name */
int is_op(const Quad *q, const char *op);
int is_temp(const char *s);
int is_int_const(const char *s);
int is_const(const char *s);
int is_binary(const Quad *q);
int is_unary(const Quad *q);
int defines_result(const Quad *q);
int count_uses(const char *name);
int label_is_used(const char *label);

/* Reading and writing .tac files */
int read_tac(const char *path);
void write_quad(FILE *out, const Quad *q);
int count_instructions(void);

#endif
