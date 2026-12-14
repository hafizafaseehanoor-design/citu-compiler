/*
 * Citu parser: reads a .tok file and writes a .ast file and a .sym file.
 * LL(1) recursive descent: one function for each grammar rule.
 * Usage: citu_parser <input.tok> [output.ast] [output.sym]
 */

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "token.h"

#define MAX_KIND 16

/* AST node */
typedef struct Node {
    char kind[MAX_KIND];
    char value[MAX_LEXEME];
    int line;
    struct Node **children;
    int childCount;
    int childCapacity;
} Node;

/* Symbol table entry */
typedef struct {
    char name[MAX_LEXEME];
    char type[MAX_LEXEME];
    int isArray;
    int size;
    int line;
} Symbol;

/* Parser state */
static TokenList tokens;
static int current = 0;

static Symbol *symbols = NULL;
static int symbolCount = 0;
static int symbolCapacity = 0;

static char astPath[MAX_PATH];
static char symPath[MAX_PATH];

/* ---------- helpers ---------- */

static void out_of_memory(void) {
    fprintf(stderr, "Error: out of memory\n");
    exit(2);
}

static Node *new_node(const char *kind, const char *value, int line) {
    Node *node = calloc(1, sizeof(Node));
    if (node == NULL) out_of_memory();
    snprintf(node->kind, MAX_KIND, "%s", kind);
    snprintf(node->value, MAX_LEXEME, "%s", value);
    node->line = line;
    return node;
}

static void add_child(Node *parent, Node *child) {
    if (parent->childCount == parent->childCapacity) {
        parent->childCapacity = parent->childCapacity == 0 ? 4 : parent->childCapacity * 2;
        parent->children = realloc(parent->children, parent->childCapacity * sizeof(Node *));
        if (parent->children == NULL) out_of_memory();
    }
    parent->children[parent->childCount] = child;
    parent->childCount++;
}

static void free_tree(Node *node) {
    int i;
    for (i = 0; i < node->childCount; i++) free_tree(node->children[i]);
    free(node->children);
    free(node);
}

/* The first declaration of a name is kept. Duplicates are
   reported later by the semantic analyzer. */
static void add_symbol(const char *name, const char *type, int isArray, int size, int line) {
    int i;
    Symbol *s;

    for (i = 0; i < symbolCount; i++) {
        if (strcmp(symbols[i].name, name) == 0) return;
    }
    if (symbolCount == symbolCapacity) {
        symbolCapacity = symbolCapacity == 0 ? 16 : symbolCapacity * 2;
        symbols = realloc(symbols, symbolCapacity * sizeof(Symbol));
        if (symbols == NULL) out_of_memory();
    }
    s = &symbols[symbolCount];
    symbolCount++;
    snprintf(s->name, MAX_LEXEME, "%s", name);
    snprintf(s->type, MAX_LEXEME, "%s", type);
    s->isArray = isArray;
    s->size = size;
    s->line = line;
}

/* ---------- reading tokens ---------- */

static Token *look(void) { return &tokens.items[current]; }

static int at(const char *type) { return strcmp(look()->type, type) == 0; }

/* Returns the current token and moves to the next one (never past EOF). */
static Token *advance(void) {
    Token *t = look();
    if (strcmp(t->type, "EOF") != 0) current++;
    return t;
}

static void syntax_error(const char *expected) {
    Token *t = look();
    fprintf(stderr, "%d: SYNTAX ERROR: expected %s, found %s '%s'\n", t->line, expected, t->type, t->lexeme);
    remove(astPath);
    remove(symPath);
    exit(1);
}

/* The current token must have this type; otherwise it is a syntax error. */
static Token *expect(const char *type) {
    if (!at(type)) syntax_error(type);
    return advance();
}

static int at_type_keyword(void) {
    return at("KW_INT16") || at("KW_INT32") || at("KW_UINT16") ||
           at("KW_UINT32") || at("KW_REAL") || at("KW_CHAR");
}

static int at_statement_start(void) {
    return at_type_keyword() || at("ID") || at("KW_JABTAK") || at("KW_AGAR") ||
           at("KW_NIKAL") || at("KW_LIKHO") || at("KW_PARHO");
}

static int at_rel_op(void) {
    return at("EQ") || at("NE") || at("LT") || at("GT") || at("LE") || at("GE");
}

/* ---------- grammar rules ---------- */

static Node *parse_expr(void);
static void parse_stmt_list(Node *parent);

/* Makes a BinOp node: left op right */
static Node *make_binop(Token *op, Node *left, Node *right) {
    Node *node = new_node("BinOp", op->lexeme, op->line);
    add_child(node, left);
    add_child(node, right);
    return node;
}

/* IndexPart -> [ Expr ] | empty */
static Node *parse_index_part(Token *id) {
    Node *name = new_node("Id", id->lexeme, id->line);
    Node *index;

    if (!at("LBRACKET")) return name;

    advance();
    index = new_node("Index", "", id->line);
    add_child(index, name);
    add_child(index, parse_expr());
    expect("RBRACKET");
    return index;
}

/* Factor -> ( Expr ) | id IndexPart | int_const | real_const | char_const
 *         | - Factor | nahi Factor */
static Node *parse_factor(void) {
    Token *t;
    Node *node;

    if (at("LPAREN")) {
        advance();
        node = parse_expr();
        expect("RPAREN");
        return node;
    }
    if (at("ID")) {
        t = advance();
        return parse_index_part(t);
    }
    if (at("INT_CONST") || at("REAL_CONST") || at("CHAR_CONST")) {
        t = advance();
        return new_node("Const", t->lexeme, t->line);
    }
    if (at("MINUS") || at("KW_NAHI")) {
        t = advance();
        node = new_node("UnOp", t->lexeme, t->line);
        add_child(node, parse_factor());
        return node;
    }
    syntax_error("expression");
    return NULL;
}

/* Term -> Factor TermTail
 * TermTail -> * Factor TermTail | / Factor TermTail | % Factor TermTail | empty */
static Node *parse_term(void) {
    Node *left = parse_factor();
    while (at("MUL") || at("DIV") || at("MOD")) {
        Token *op = advance();
        left = make_binop(op, left, parse_factor());
    }
    return left;
}

/* AddExpr -> Term AddTail
 * AddTail -> + Term AddTail | - Term AddTail | empty */
static Node *parse_add_expr(void) {
    Node *left = parse_term();
    while (at("PLUS") || at("MINUS")) {
        Token *op = advance();
        left = make_binop(op, left, parse_term());
    }
    return left;
}

/* RelExpr -> AddExpr RelTail
 * RelTail -> RelOp AddExpr | empty */
static Node *parse_rel_expr(void) {
    Node *left = parse_add_expr();
    if (at_rel_op()) {
        Token *op = advance();
        left = make_binop(op, left, parse_add_expr());
    }
    return left;
}

/* AndExpr -> RelExpr AndTail
 * AndTail -> aur RelExpr AndTail | empty */
static Node *parse_and_expr(void) {
    Node *left = parse_rel_expr();
    while (at("KW_AUR")) {
        Token *op = advance();
        left = make_binop(op, left, parse_rel_expr());
    }
    return left;
}

/* Expr -> AndExpr OrTail
 * OrTail -> ya AndExpr OrTail | empty */
static Node *parse_expr(void) {
    Node *left = parse_and_expr();
    while (at("KW_YA")) {
        Token *op = advance();
        left = make_binop(op, left, parse_and_expr());
    }
    return left;
}

/* shuro StmtList khatam */
static Node *parse_block(void) {
    Node *list;
    expect("KW_SHURO");
    list = new_node("StmtList", "", look()->line);
    parse_stmt_list(list);
    expect("KW_KHATAM");
    return list;
}

/* Decl -> Type id ArrayPart InitPart ;
 * ArrayPart -> [ int_const ] | empty
 * InitPart -> medalo Expr | empty */
static Node *parse_decl(void) {
    Token *type = advance();
    Node *decl = new_node("Decl", type->lexeme, type->line);
    Token *id = expect("ID");
    int isArray = 0;
    int size = 1;

    add_child(decl, new_node("Id", id->lexeme, id->line));

    if (at("LBRACKET")) {
        Token *number;
        long value;
        advance();
        number = expect("INT_CONST");
        expect("RBRACKET");
        add_child(decl, new_node("ArraySize", number->lexeme, number->line));
        value = strtol(number->lexeme, NULL, 10);
        isArray = 1;
        size = value > INT_MAX ? INT_MAX : (int)value;
    }
    if (at("KW_MEDALO")) {
        advance();
        add_child(decl, parse_expr());
    }
    expect("SEMICOLON");

    add_symbol(id->lexeme, type->lexeme, isArray, size, type->line);
    return decl;
}

/* Assign -> id IndexPart medalo Expr ; */
static Node *parse_assign(void) {
    Token *id = expect("ID");
    Node *assign = new_node("Assign", "", id->line);
    add_child(assign, parse_index_part(id));
    expect("KW_MEDALO");
    add_child(assign, parse_expr());
    expect("SEMICOLON");
    return assign;
}

/* While -> jabtak ( Expr ) shuro StmtList khatam */
static Node *parse_while(void) {
    Token *keyword = expect("KW_JABTAK");
    Node *loop = new_node("While", "", keyword->line);
    expect("LPAREN");
    add_child(loop, parse_expr());
    expect("RPAREN");
    add_child(loop, parse_block());
    return loop;
}

/* If -> agar ( Expr ) shuro StmtList khatam ElsePart
 * ElsePart -> warna shuro StmtList khatam | empty */
static Node *parse_if(void) {
    Token *keyword = expect("KW_AGAR");
    Node *ifNode = new_node("If", "", keyword->line);
    expect("LPAREN");
    add_child(ifNode, parse_expr());
    expect("RPAREN");
    add_child(ifNode, parse_block());

    if (at("KW_WARNA")) {
        Token *warna = advance();
        Node *elseNode = new_node("Else", "", warna->line);
        add_child(elseNode, parse_block());
        add_child(ifNode, elseNode);
    }
    return ifNode;
}

/* Break -> nikal ; */
static Node *parse_break(void) {
    Token *keyword = expect("KW_NIKAL");
    expect("SEMICOLON");
    return new_node("Break", "", keyword->line);
}

/* Print -> likho ( PrintItem ) ;
 * PrintItem -> string | Expr */
static Node *parse_print(void) {
    Token *keyword = expect("KW_LIKHO");
    Node *print = new_node("Print", "", keyword->line);
    expect("LPAREN");
    if (at("STRING")) {
        Token *s = advance();
        add_child(print, new_node("String", s->lexeme, s->line));
    } else {
        add_child(print, parse_expr());
    }
    expect("RPAREN");
    expect("SEMICOLON");
    return print;
}

/* Read -> parho ( id IndexPart ) ; */
static Node *parse_read(void) {
    Token *keyword = expect("KW_PARHO");
    Node *read = new_node("Read", "", keyword->line);
    Token *id;
    expect("LPAREN");
    id = expect("ID");
    add_child(read, parse_index_part(id));
    expect("RPAREN");
    expect("SEMICOLON");
    return read;
}

/* Stmt -> Decl | Assign | While | If | Break | Print | Read */
static Node *parse_stmt(void) {
    if (at_type_keyword()) return parse_decl();
    if (at("ID")) return parse_assign();
    if (at("KW_JABTAK")) return parse_while();
    if (at("KW_AGAR")) return parse_if();
    if (at("KW_NIKAL")) return parse_break();
    if (at("KW_LIKHO")) return parse_print();
    return parse_read();
}

/* StmtList -> Stmt StmtList | empty
 * The empty rule is chosen when the next token is khatam or EOF. */
static void parse_stmt_list(Node *parent) {
    while (at_statement_start()) {
        add_child(parent, parse_stmt());
    }
    if (!at("KW_KHATAM") && !at("EOF")) syntax_error("statement");
}

/* Program -> StmtList EOF */
static Node *parse_program(void) {
    Node *program = new_node("Program", "", 1);
    parse_stmt_list(program);
    expect("EOF");
    return program;
}

/* ---------- input and output files ---------- */

/* Each line of a .tok file is: line <tab> TOKEN_TYPE <tab> lexeme */
static int read_tokens(const char *path) {
    char text[MAX_TYPE + MAX_LEXEME + 32];
    int fileLine = 0;
    FILE *in = fopen(path, "r");

    if (in == NULL) {
        fprintf(stderr, "Error: cannot open %s\n", path);
        return 0;
    }

    while (fgets(text, sizeof(text), in) != NULL) {
        char *tab1;
        char *tab2;
        char *end;
        size_t size = strlen(text);
        long lineNumber;

        fileLine++;
        if (size > 0 && text[size - 1] == '\n') text[--size] = '\0';
        if (size > 0 && text[size - 1] == '\r') text[--size] = '\0';
        if (size == 0) continue;

        tab1 = strchr(text, '\t');
        tab2 = tab1 == NULL ? NULL : strchr(tab1 + 1, '\t');
        if (tab2 == NULL || tab2 - tab1 - 1 >= MAX_TYPE || strlen(tab2 + 1) >= MAX_LEXEME) {
            fprintf(stderr, "Error: %s line %d: bad token line\n", path, fileLine);
            fclose(in);
            return 0;
        }
        lineNumber = strtol(text, &end, 10);
        if (end != tab1) {
            fprintf(stderr, "Error: %s line %d: bad line number\n", path, fileLine);
            fclose(in);
            return 0;
        }
        *tab1 = '\0';
        *tab2 = '\0';
        token_list_add(&tokens, tab1 + 1, tab2 + 1, (int)lineNumber);
    }
    fclose(in);

    if (tokens.count == 0 || strcmp(tokens.items[tokens.count - 1].type, "EOF") != 0) {
        fprintf(stderr, "Error: %s: token list must end with EOF\n", path);
        return 0;
    }
    return 1;
}

static int is_statement(const char *kind) {
    return strcmp(kind, "Decl") == 0 || strcmp(kind, "Assign") == 0 ||
           strcmp(kind, "While") == 0 || strcmp(kind, "If") == 0 ||
           strcmp(kind, "Break") == 0 || strcmp(kind, "Print") == 0 ||
           strcmp(kind, "Read") == 0;
}

/* Writes one node per line, children indented 2 more spaces. */
static void write_tree(FILE *out, Node *node, int depth) {
    int i;
    fprintf(out, "%*s%s", depth * 2, "", node->kind);
    if (node->value[0] != '\0') fprintf(out, "(%s)", node->value);
    if (is_statement(node->kind)) fprintf(out, " @%d", node->line);
    fprintf(out, "\n");
    for (i = 0; i < node->childCount; i++) write_tree(out, node->children[i], depth + 1);
}

/* Writes name | type | isArray | size | line, with columns lined up. */
static void write_symbols(FILE *out) {
    char cols[5][MAX_LEXEME];
    int width[5] = {0, 0, 0, 0, 0};
    int i, c, pass;

    /* Pass 0 finds the width of each column, pass 1 prints. */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < symbolCount; i++) {
            snprintf(cols[0], MAX_LEXEME, "%s", symbols[i].name);
            snprintf(cols[1], MAX_LEXEME, "%s", symbols[i].type);
            snprintf(cols[2], MAX_LEXEME, "%s", symbols[i].isArray ? "true" : "false");
            snprintf(cols[3], MAX_LEXEME, "%d", symbols[i].size);
            snprintf(cols[4], MAX_LEXEME, "%d", symbols[i].line);

            for (c = 0; c < 5; c++) {
                int len = (int)strlen(cols[c]);
                if (pass == 0) {
                    if (len > width[c]) width[c] = len;
                } else if (c < 4) {
                    fprintf(out, "%-*s | ", width[c], cols[c]);
                } else {
                    fprintf(out, "%s\n", cols[c]);
                }
            }
        }
    }
}

int main(int argc, char *argv[]) {
    Node *program;
    FILE *astOut;
    FILE *symOut;

    if (argc < 2 || argc > 4) {
        fprintf(stderr, "Usage: citu_parser <input.tok> [output.ast] [output.sym]\n");
        return 2;
    }

    if (argc >= 3) snprintf(astPath, sizeof(astPath), "%s", argv[2]);
    else change_extension(argv[1], ".ast", astPath, sizeof(astPath));
    if (argc >= 4) snprintf(symPath, sizeof(symPath), "%s", argv[3]);
    else change_extension(argv[1], ".sym", symPath, sizeof(symPath));

    if (!read_tokens(argv[1])) return 2;

    program = parse_program();

    astOut = fopen(astPath, "w");
    symOut = fopen(symPath, "w");
    if (astOut == NULL || symOut == NULL) {
        fprintf(stderr, "Error: cannot write output files\n");
        return 2;
    }
    write_tree(astOut, program, 0);
    write_symbols(symOut);
    fclose(astOut);
    fclose(symOut);

    printf("Parser: syntax OK, wrote %s and %s\n", astPath, symPath);

    free_tree(program);
    free(symbols);
    free(tokens.items);
    return 0;
}
