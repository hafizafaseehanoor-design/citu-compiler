# Phase 2: Lexer and Parser

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 1. Overview

This phase implements the first two components of the Citu compiler in C (C99):

| Component | Program         | Input        | Output                   |
| --------- | --------------- | ------------ | ------------------------ |
| Lexer     | bin/citu_lexer  | program.citu | program.tok              |
| Parser    | bin/citu_parser | program.tok  | program.ast, program.sym |

The two programs are separate. The parser does not read the source code; it only reads the .tok file written by the lexer, as described in section 4 of the Phase 1 specification.

Source files:

| File         | Contents                                                               |
| ------------ | ---------------------------------------------------------------------- |
| src/token.h  | Token and TokenList structs, shared by both programs                   |
| src/token.c  | functions to add a token to a TokenList and to change a file extension |
| src/lexer.c  | the lexer                                                              |
| src/parser.c | the parser, the AST and the symbol table                               |


## 2. Building and Running

Requirements: gcc and make.

```
make                                         build both programs into bin/
sh run.sh examples/program1_find_zero.citu    run lexer and parser on one file
make test                                    run all tests
make clean                                   delete built programs and output files
```

Without make, the programs can be built with gcc directly:

```
gcc -std=c99 -Wall -o bin/citu_lexer src/lexer.c src/token.c
gcc -std=c99 -Wall -o bin/citu_parser src/parser.c src/token.c
```

The programs can also be run one at a time:

```
./bin/citu_lexer examples/program1_find_zero.citu
./bin/citu_parser examples/program1_find_zero.tok
```

Both programs accept optional output file names:

```
./bin/citu_lexer  <input.citu> [output.tok]
./bin/citu_parser <input.tok>  [output.ast] [output.sym]
```

Exit codes: 0 means success, 1 means a lexical or syntax error was found in the program, and 2 means a usage or file error.


## 3. Lexer

Source file: src/lexer.c

The lexer reads the whole source file into a character array `src`. It scans the array from left to right using the index `pos` and counts lines in `line`. At each position it looks at the current character and calls a function:

| Current character           | Function      | Result                            |
| --------------------------- | ------------- | --------------------------------- |
| newline                     | none          | add 1 to line                     |
| space, tab, carriage return | none          | skipped                           |
| `//`                        | skip_comment  | skipped until the end of the line |
| letter                      | read_word     | keyword or ID                     |
| digit                       | read_number   | INT_CONST or REAL_CONST           |
| `'`                         | read_char     | CHAR_CONST                        |
| `"`                         | read_string   | STRING                            |
| anything else               | read_operator | operator, punctuation or error    |

Every token found is added to the token list with add_token. At the end, the token EOF with lexeme `$` is added and the list is written to the .tok file.

Details:

1. Keywords. read_word reads the whole word (letters, digits and `_`). Then keyword_type searches the keyword table. If the word is found, the token gets the keyword type, otherwise it stays ID. strcmp compares exactly, so the lexer is case sensitive and `Agar` is an ID.
2. Numbers. After the digits, a `.` is only taken if a digit comes after it. So `3.14` is one REAL_CONST, and `3.` gives INT_CONST followed by an error for `.`.
3. Longest match. read_operator checks the two character operators `<=`, `>=` and `!=` before the one character operators.
4. Token length. A lexeme is stored in a `char[256]`, so a token longer than 255 characters is an error.
5. Errors. lexical_error prints the message, deletes the output file if it exists and stops the program with exit code 1.

Lexical error messages:

```
<line>: LEXICAL ERROR: unknown character '<character>'
<line>: LEXICAL ERROR: unterminated string
<line>: LEXICAL ERROR: invalid character constant
<line>: LEXICAL ERROR: token too long
```


## 4. Parser

Source file: src/parser.c

The parser is an LL(1) recursive descent parser. It first reads the .tok file into a TokenList, then calls one function for each grammar rule. Each function looks only at the current token to choose a rule and returns a pointer to the AST node it built.

| Grammar rule              | Function         |
| ------------------------- | ---------------- |
| Program                   | parse_program    |
| StmtList                  | parse_stmt_list  |
| Stmt                      | parse_stmt       |
| Decl, ArrayPart, InitPart | parse_decl       |
| Assign                    | parse_assign     |
| IndexPart                 | parse_index_part |
| While                     | parse_while      |
| If, ElsePart              | parse_if         |
| shuro StmtList khatam     | parse_block      |
| Break                     | parse_break      |
| Print, PrintItem          | parse_print      |
| Read                      | parse_read       |
| Expr, OrTail              | parse_expr       |
| AndExpr, AndTail          | parse_and_expr   |
| RelExpr, RelTail          | parse_rel_expr   |
| AddExpr, AddTail          | parse_add_expr   |
| Term, TermTail            | parse_term       |
| Factor                    | parse_factor     |

Helper functions:

| Function   | Purpose                                                                               |
| ---------- | ------------------------------------------------------------------------------------- |
| look       | return the current token                                                              |
| at         | check the type of the current token                                                   |
| advance    | move to the next token                                                                |
| expect     | check the current token type, report a syntax error if it is wrong, otherwise move on |
| new_node   | create an AST node                                                                    |
| add_child  | add a child to an AST node                                                            |
| add_symbol | add a variable to the symbol table                                                    |

### 4.1 Tail rules and associativity

A tail rule such as `AddTail -> + Term AddTail | empty` is written as a while loop. Each time an operator is found, a new BinOp node is made with the tree built so far as its left child. This makes `+ - * / % aur ya` left associative, so `a - b - c` becomes `(a - b) - c`.

RelTail is written with if instead of while, so a relational operator can be used only once in a RelExpr. For example `a < b < c` is a syntax error.

Unary `-` and `nahi` call parse_factor again, so they are right associative: `- - a` is `-(-a)`.

### 4.2 Building the AST

Every parse function returns a `Node *`. Children are stored in a growing array of pointers inside the node. Parentheses, `shuro`, `khatam` and `;` are not stored, as described in section 3.5 of the specification. Statement nodes keep the line number of their first token and are written with `@line` in the .ast file by write_tree. At the end of the program, free_tree frees all nodes.

### 4.3 Building the symbol table

When parse_decl finishes a declaration, it calls add_symbol with the name, type, array flag, size and line. The symbol table is a growing array of Symbol structs, so the .sym file lists variables in the same order as the source code. If a name is already in the table, the first declaration is kept; the semantic analyzer will report the duplicate in Phase 3.

### 4.4 Syntax errors

syntax_error prints the message, deletes old .ast and .sym files and stops the program with exit code 1. The format is the one from the specification:

```
<line>: SYNTAX ERROR: expected <token type>, found <token type> '<lexeme>'
```

When more than one token is possible, a general word is used instead of a token type:

| Place                                              | Message             |
| -------------------------------------------------- | ------------------- |
| start of a Factor                                  | expected expression |
| start of a statement inside a block or the program | expected statement  |


## 5. Example Output

For Program 1 the lexer writes 107 tokens. The first lines of program1_find_zero.tok:

```
3	KW_INT32	int32
3	ID	SIZE
3	KW_MEDALO	medalo
3	INT_CONST	5
3	SEMICOLON	;
```

The last line is `27	EOF	$`.

program1_find_zero.sym:

```
SIZE | int32 | false | 1 | 3
a    | int16 | true  | 5 | 4
i    | int32 | false | 1 | 5
```

The full .tok, .ast and .sym files for all examples are in tests/expected. They are the same as the examples in sections 4.1 to 4.3 of the specification.


## 6. Testing

The test script tests/run_tests.sh runs the lexer and parser on every test program and compares the result with the expected output. Run it with `make test`.

Valid programs (output compared with tests/expected):

| Test               | What it checks                                                                                                                                                |
| ------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| program1_find_zero | arrays, jabtak, agar, warna, nikal                                                                                                                            |
| program2_average   | parho, likho, real, uint16                                                                                                                                    |
| program3_pass_fail | char, int16, agar and warna, aur                                                                                                                              |
| features           | precedence, left associativity, unary minus, all relational operators, real and char constants, comments, Agar as an ID, ya and nahi, nested loop inside agar |

Error programs (message compared with tests/errors/*.expected):

| Test                      | Expected message                                            |
| ------------------------- | ----------------------------------------------------------- |
| lex_unknown_char          | 2: LEXICAL ERROR: unknown character '#'                     |
| lex_single_bang           | 2: LEXICAL ERROR: unknown character '!'                     |
| lex_curly_brace           | 2: LEXICAL ERROR: unknown character '{'                     |
| lex_real_without_fraction | 1: LEXICAL ERROR: unknown character '.'                     |
| lex_unterminated_string   | 1: LEXICAL ERROR: unterminated string                       |
| lex_bad_char              | 1: LEXICAL ERROR: invalid character constant                |
| lex_token_too_long        | 1: LEXICAL ERROR: token too long                            |
| syn_missing_semicolon     | 2: SYNTAX ERROR: expected SEMICOLON, found KW_INT16 'int16' |
| syn_missing_medalo        | 1: SYNTAX ERROR: expected SEMICOLON, found INT_CONST '5'    |
| syn_missing_khatam        | 4: SYNTAX ERROR: expected KW_KHATAM, found EOF '$'          |
| syn_missing_paren         | 1: SYNTAX ERROR: expected LPAREN, found ID 'x'              |
| syn_bad_expression        | 2: SYNTAX ERROR: expected expression, found RPAREN ')'      |
| syn_extra_khatam          | 2: SYNTAX ERROR: expected EOF, found KW_KHATAM 'khatam'     |
| syn_warna_without_agar    | 2: SYNTAX ERROR: expected statement, found KW_WARNA 'warna' |
| syn_chained_relop         | 2: SYNTAX ERROR: expected RPAREN, found LT '<'              |
| syn_string_in_assign      | 2: SYNTAX ERROR: expected expression, found STRING '"hi"'   |
| syn_array_size_not_const  | 1: SYNTAX ERROR: expected INT_CONST, found ID 'n'           |

Result: 21 passed, 0 failed.

The missing semicolon in syn_missing_semicolon is on line 1, but the error is reported on line 2, because the parser only notices it when it reads the next token.

Both programs were also checked with gcc's address and undefined behaviour sanitizers on all test programs, and no memory errors were found.


## 7. Repository Structure

```
citu-compiler/
    README.md
    Makefile
    run.sh
    doc/
        Phase1_Citu_Language_Specification.md
        Phase2_Lexer_Parser.md
    src/
        token.h
        token.c
        lexer.c
        parser.c
    examples/
        program1_find_zero.citu
        program2_average.citu
        program3_pass_fail.citu
    tests/
        run_tests.sh
        valid/
        errors/
        expected/
```
