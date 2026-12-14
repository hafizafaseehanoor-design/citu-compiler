#ifndef CITU_TOKEN_H
#define CITU_TOKEN_H

#include <stddef.h>

#define MAX_TYPE 16
#define MAX_LEXEME 256
#define MAX_PATH 1024

/* One token: its type, the text from the source code and its line number. */
typedef struct {
    char type[MAX_TYPE];
    char lexeme[MAX_LEXEME];
    int line;
} Token;

/* A growing array of tokens. */
typedef struct {
    Token *items;
    int count;
    int capacity;
} TokenList;

/* Adds a token to the end of the list. */
void token_list_add(TokenList *list, const char *type, const char *lexeme, int line);

/* Writes path with its extension changed, e.g. a.citu -> a.tok, into out. */
void change_extension(const char *path, const char *ext, char *out, size_t size);

#endif
