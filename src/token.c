#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "token.h"

void token_list_add(TokenList *list, const char *type, const char *lexeme, int line) {
    Token *t;

    /* Make the array twice as big when it is full. */
    if (list->count == list->capacity) {
        list->capacity = list->capacity == 0 ? 64 : list->capacity * 2;
        list->items = realloc(list->items, list->capacity * sizeof(Token));
        if (list->items == NULL) {
            fprintf(stderr, "Error: out of memory\n");
            exit(2);
        }
    }

    t = &list->items[list->count];
    list->count++;
    snprintf(t->type, MAX_TYPE, "%s", type);
    snprintf(t->lexeme, MAX_LEXEME, "%s", lexeme);
    t->line = line;
}

void change_extension(const char *path, const char *ext, char *out, size_t size) {
    const char *dot = strrchr(path, '.');
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    size_t baseLength = strlen(path);

    if (backslash != NULL && (slash == NULL || backslash > slash)) slash = backslash;
    if (dot != NULL && (slash == NULL || dot > slash)) baseLength = (size_t)(dot - path);

    snprintf(out, size, "%.*s%s", (int)baseLength, path, ext);
}
