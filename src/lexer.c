/*
 * Citu lexer: reads a .citu source file and writes a .tok file.
 * Usage: citu_lexer <input.citu> [output.tok]
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "token.h"

/* Keyword table: keyword text and its token type. */
typedef struct {
    const char *word;
    const char *type;
} Keyword;

static const Keyword KEYWORDS[] = {
    {"int16", "KW_INT16"},   {"int32", "KW_INT32"},   {"uint16", "KW_UINT16"},
    {"uint32", "KW_UINT32"}, {"real", "KW_REAL"},     {"char", "KW_CHAR"},
    {"jabtak", "KW_JABTAK"}, {"agar", "KW_AGAR"},     {"warna", "KW_WARNA"},
    {"shuro", "KW_SHURO"},   {"khatam", "KW_KHATAM"}, {"nikal", "KW_NIKAL"},
    {"medalo", "KW_MEDALO"}, {"likho", "KW_LIKHO"},   {"parho", "KW_PARHO"},
    {"aur", "KW_AUR"},       {"ya", "KW_YA"},         {"nahi", "KW_NAHI"},
};
static const int KEYWORD_COUNT = sizeof(KEYWORDS) / sizeof(KEYWORDS[0]);

/* Lexer state */
static char *src;          /* whole source file */
static long length;        /* number of characters in src */
static long pos = 0;       /* index of the current character */
static int line = 1;       /* current line number */
static TokenList tokens;   /* tokens found so far */
static char outputPath[MAX_PATH];

static void lexical_error(const char *message) {
    fprintf(stderr, "%d: LEXICAL ERROR: %s\n", line, message);
    remove(outputPath);
    exit(1);
}

/* Returns the character 'ahead' places after the current one, or '\0' at the end. */
static char peek(long ahead) {
    return pos + ahead < length ? src[pos + ahead] : '\0';
}

static int is_letter(char c) { return isalpha((unsigned char)c); }
static int is_digit(char c) { return isdigit((unsigned char)c); }

/* Adds a token whose lexeme is src[start] ... src[start + size - 1]. */
static void add_token(const char *type, long start, long size) {
    char lexeme[MAX_LEXEME];

    if (size >= MAX_LEXEME) lexical_error("token too long");
    memcpy(lexeme, src + start, size);
    lexeme[size] = '\0';
    token_list_add(&tokens, type, lexeme, line);
}

static const char *keyword_type(const char *word) {
    int i;
    for (i = 0; i < KEYWORD_COUNT; i++) {
        if (strcmp(KEYWORDS[i].word, word) == 0) return KEYWORDS[i].type;
    }
    return NULL;
}

/* Comment: // until the end of the line */
static void skip_comment(void) {
    while (pos < length && src[pos] != '\n') pos++;
}

/* ID or keyword: letter (letter | digit | _)* */
static void read_word(void) {
    long start = pos;
    const char *type;

    while (pos < length && (is_letter(src[pos]) || is_digit(src[pos]) || src[pos] == '_')) pos++;

    add_token("ID", start, pos - start);
    type = keyword_type(tokens.items[tokens.count - 1].lexeme);
    if (type != NULL) strcpy(tokens.items[tokens.count - 1].type, type);
}

/* INT_CONST: digit+    REAL_CONST: digit+ . digit+ */
static void read_number(void) {
    long start = pos;

    while (pos < length && is_digit(src[pos])) pos++;

    if (peek(0) == '.' && is_digit(peek(1))) {
        pos++;
        while (pos < length && is_digit(src[pos])) pos++;
        add_token("REAL_CONST", start, pos - start);
    } else {
        add_token("INT_CONST", start, pos - start);
    }
}

/* CHAR_CONST: ' any single character except ' ' */
static void read_char(void) {
    long start = pos;

    pos++;
    if (pos >= length || src[pos] == '\'' || src[pos] == '\n') {
        lexical_error("invalid character constant");
    }
    pos++;
    if (pos >= length || src[pos] != '\'') {
        lexical_error("invalid character constant");
    }
    pos++;
    add_token("CHAR_CONST", start, 3);
}

/* STRING: " any characters except " and newline " */
static void read_string(void) {
    long start = pos;

    pos++;
    while (pos < length && src[pos] != '"' && src[pos] != '\n') pos++;
    if (pos >= length || src[pos] != '"') {
        lexical_error("unterminated string");
    }
    pos++;
    add_token("STRING", start, pos - start);
}

/* Operators and punctuation. Two-character operators are checked first (longest match). */
static void read_operator(void) {
    char c = src[pos];
    char next = peek(1);
    const char *type = NULL;
    char message[64];

    if (c == '<' && next == '=') type = "LE";
    else if (c == '>' && next == '=') type = "GE";
    else if (c == '!' && next == '=') type = "NE";

    if (type != NULL) {
        add_token(type, pos, 2);
        pos += 2;
        return;
    }

    switch (c) {
        case '+': type = "PLUS"; break;
        case '-': type = "MINUS"; break;
        case '*': type = "MUL"; break;
        case '/': type = "DIV"; break;
        case '%': type = "MOD"; break;
        case '=': type = "EQ"; break;
        case '<': type = "LT"; break;
        case '>': type = "GT"; break;
        case '(': type = "LPAREN"; break;
        case ')': type = "RPAREN"; break;
        case '[': type = "LBRACKET"; break;
        case ']': type = "RBRACKET"; break;
        case ';': type = "SEMICOLON"; break;
        default:
            snprintf(message, sizeof(message), "unknown character '%c'", c);
            lexical_error(message);
    }
    add_token(type, pos, 1);
    pos++;
}

static void tokenize(void) {
    while (pos < length) {
        char c = src[pos];

        if (c == '\n') {
            line++;
            pos++;
        } else if (c == ' ' || c == '\t' || c == '\r') {
            pos++;
        } else if (c == '/' && peek(1) == '/') {
            skip_comment();
        } else if (is_letter(c)) {
            read_word();
        } else if (is_digit(c)) {
            read_number();
        } else if (c == '\'') {
            read_char();
        } else if (c == '"') {
            read_string();
        } else {
            read_operator();
        }
    }
    token_list_add(&tokens, "EOF", "$", line);
}

/* Reads the whole file into src. */
static int read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;

    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);

    src = malloc(length + 1);
    if (src == NULL || fread(src, 1, length, file) != (size_t)length) {
        fclose(file);
        return 0;
    }
    src[length] = '\0';
    fclose(file);
    return 1;
}

static int write_tokens(const char *path) {
    int i;
    FILE *out = fopen(path, "w");
    if (out == NULL) return 0;

    for (i = 0; i < tokens.count; i++) {
        fprintf(out, "%d\t%s\t%s\n", tokens.items[i].line, tokens.items[i].type, tokens.items[i].lexeme);
    }
    fclose(out);
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: citu_lexer <input.citu> [output.tok]\n");
        return 2;
    }

    if (argc == 3) snprintf(outputPath, sizeof(outputPath), "%s", argv[2]);
    else change_extension(argv[1], ".tok", outputPath, sizeof(outputPath));

    if (!read_file(argv[1])) {
        fprintf(stderr, "Error: cannot open %s\n", argv[1]);
        return 2;
    }

    tokenize();

    if (!write_tokens(outputPath)) {
        fprintf(stderr, "Error: cannot write %s\n", outputPath);
        return 2;
    }
    printf("Lexer: %d tokens written to %s\n", tokens.count, outputPath);

    free(src);
    free(tokens.items);
    return 0;
}
