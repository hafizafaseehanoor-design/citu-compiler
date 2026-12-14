# Phase 1: Citu Language Specification

Course: Compiler Construction

Student Name: Faseeha Noor

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:


## 0. Introduction

Citu is a small programming language with Roman Urdu keywords. It works like C, but the keywords are Urdu words. For example, a while loop in C is written in Citu as `jabtak (...) shuro ... khatam`.

A Citu program is a list of statements that run from top to bottom. There are no functions. Blocks start with `shuro` and end with `khatam`, so curly braces are not used. Every simple statement ends with a semicolon.

The Citu compiler itself is written in the C programming language.

### Keywords

| Citu keyword | Meaning    | C equivalent   |
| ------------ | ---------- | -------------- |
| jabtak       | as long as | while          |
| agar         | if         | if             |
| warna        | otherwise  | else           |
| shuro        | start      | {              |
| khatam       | end        | }              |
| nikal        | get out    | break          |
| medalo       | put into   | = (assignment) |
| likho        | write      | printf         |
| parho        | read       | scanf          |
| aur          | and        | &&             |
| ya           | or         | \|\|           |
| nahi         | not        | !              |

### Data types

| Citu type | Meaning               | Size    |
| --------- | --------------------- | ------- |
| int16     | signed integer        | 16 bits |
| int32     | signed integer        | 32 bits |
| uint16    | unsigned integer      | 16 bits |
| uint32    | unsigned integer      | 32 bits |
| real      | floating point number | 32 bits |
| char      | single character      | 8 bits  |

Arrays of any type can be declared with a fixed size, for example `int16 a[5];`. Array indexes start at 0.

### Assignment and equality

Assignment uses the keyword `medalo`, so the symbol `=` is used for equality comparison, like `==` in C. For example, `x medalo 5;` puts 5 into x, and `agar (x = 5)` checks whether x is equal to 5. This avoids the common C mistake of writing `=` instead of `==`.


## 1. Example Programs

The same programs are stored in the examples folder of the repository.

### Program 1: Find the first zero in an array

Features: declarations, arrays, jabtak, agar, warna, nikal.

```
// Program 1: find the first zero in an array

int32 SIZE medalo 5;
int16 a[5];
int32 i medalo 0;

a[0] medalo 7;
a[1] medalo 3;
a[2] medalo 0;
a[3] medalo 9;
a[4] medalo 0;

jabtak (i < SIZE) shuro
    agar (a[i] = 0) shuro
        nikal;
    khatam
    i medalo (i + 1);
khatam

agar (i < SIZE) shuro
    likho("Pehla zero is index par hai: ");
    likho(i);
khatam
warna shuro
    likho("Array mein koi zero nahi");
khatam
```

Output: `Pehla zero is index par hai: 2`

### Program 2: Sum and average of N numbers

Features: parho, likho, real, uint16, arithmetic.

```
// Program 2: sum and average of N numbers

uint16 n;
uint16 count medalo 0;
real num;
real sum medalo 0.0;
real avg;

likho("Kitne numbers? ");
parho(n);

jabtak (count < n) shuro
    parho(num);
    sum medalo (sum + num);
    count medalo (count + 1);
khatam

agar (n > 0) shuro
    avg medalo (sum / n);
    likho("Average: ");
    likho(avg);
khatam
warna shuro
    likho("n zero hai, average nahi nikal sakta");
khatam
```

Example run: input 3, then 4.0, 5.0 and 6.0. Output: `Average: 5.0`

### Program 3: Pass or fail

Features: char, int16, agar and warna, logical operator aur.

```
// Program 3: pass or fail

int16 marks;
char result;

parho(marks);

agar (marks >= 50 aur marks <= 100) shuro
    result medalo 'P';
khatam
warna shuro
    result medalo 'F';
khatam

likho(result);
```

Example run: input 65. Output: `P`. Input 30. Output: `F`


## 2. Citu Language Grammar

The grammar has two parts. The lexical rules describe how characters are grouped into tokens; they are used by the lexer. The syntax rules describe how tokens form statements; they are used by the parser.

### 2.1 Lexical Rules

#### Keywords

Keywords are reserved and cannot be used as variable names.

| Token type | Lexeme |
| ---------- | ------ |
| KW_INT16   | int16  |
| KW_INT32   | int32  |
| KW_UINT16  | uint16 |
| KW_UINT32  | uint32 |
| KW_REAL    | real   |
| KW_CHAR    | char   |
| KW_JABTAK  | jabtak |
| KW_AGAR    | agar   |
| KW_WARNA   | warna  |
| KW_SHURO   | shuro  |
| KW_KHATAM  | khatam |
| KW_NIKAL   | nikal  |
| KW_MEDALO  | medalo |
| KW_LIKHO   | likho  |
| KW_PARHO   | parho  |
| KW_AUR     | aur    |
| KW_YA      | ya     |
| KW_NAHI    | nahi   |

#### Operators and punctuation

| Token type | Lexeme | Meaning                      |
| ---------- | ------ | ---------------------------- |
| PLUS       | +      | addition                     |
| MINUS      | -      | subtraction or negative sign |
| MUL        | *      | multiplication               |
| DIV        | /      | division                     |
| MOD        | %      | remainder                    |
| EQ         | =      | equal to                     |
| NE         | !=     | not equal to                 |
| LT         | <      | less than                    |
| GT         | >      | greater than                 |
| LE         | <=     | less than or equal to        |
| GE         | >=     | greater than or equal to     |
| LPAREN     | (      | left parenthesis             |
| RPAREN     | )      | right parenthesis            |
| LBRACKET   | [      | array index start            |
| RBRACKET   | ]      | array index end              |
| SEMICOLON  | ;      | end of statement             |

#### Identifiers and constants

```
letter      -> [a-zA-Z]
digit       -> [0-9]

ID          -> letter (letter | digit | _)*
INT_CONST   -> digit+
REAL_CONST  -> digit+ . digit+
CHAR_CONST  -> ' any single character except ' '
STRING      -> " any characters except " and newline "
```

| Token type | Examples                  |
| ---------- | ------------------------- |
| ID         | i, SIZE, total_sum        |
| INT_CONST  | 0, 25, 100                |
| REAL_CONST | 0.0, 3.14                 |
| CHAR_CONST | 'A', '7'                  |
| STRING     | "Average: "               |
| EOF        | end of file, written as $ |

A string can only be used inside likho. A negative number such as -5 is not a single token; it is MINUS followed by INT_CONST, and the parser handles the minus sign. A token can be at most 255 characters long.

#### Ignored input

The lexer skips spaces, tabs and newlines. Newlines are counted so that every token has a line number. Comments start with `//` and continue to the end of the line; they are also skipped.

#### Lexer rules

1. Longest match: `<=` is read as one token LE, not as `<` followed by `=`. The same applies to `>=` and `!=`.
2. Keyword check: the lexer reads a complete word and then looks it up in the keyword table. If the word is found, it is a keyword. Otherwise it is an ID.
3. Citu is case sensitive: `agar` is a keyword, but `Agar` is an ID.
4. `3.14` is one REAL_CONST and `3` is one INT_CONST.
5. Any character that is not in the tables above, such as `#`, `@` or `{`, or `!` on its own, is a lexical error.

### 2.2 Syntax Rules

Notation: names starting with a capital letter are non-terminals. Lowercase words and symbols are terminals (tokens). The word `empty` means the rule matches nothing.

The grammar has no left recursion and is left factored, so it can be used directly by an LL(1) recursive descent parser. The parser can always choose the correct rule by looking only at the next token.

#### Program and statements

```
Program      -> StmtList EOF

StmtList     -> Stmt StmtList
              | empty

Stmt         -> Decl
              | Assign
              | While
              | If
              | Break
              | Print
              | Read
```

The parser chooses the statement type from its first token:

| First token                              | Statement |
| ---------------------------------------- | --------- |
| int16, int32, uint16, uint32, real, char | Decl      |
| id                                       | Assign    |
| jabtak                                   | While     |
| agar                                     | If        |
| nikal                                    | Break     |
| likho                                    | Print     |
| parho                                    | Read      |

#### Declarations

```
Decl         -> Type id ArrayPart InitPart ;

Type         -> int16 | int32 | uint16 | uint32 | real | char

ArrayPart    -> [ int_const ]
              | empty

InitPart     -> medalo Expr
              | empty
```

Examples: `int16 a[5];`, `int32 i medalo 0;`, `real avg;`

#### Assignment

```
Assign       -> id IndexPart medalo Expr ;

IndexPart    -> [ Expr ]
              | empty
```

Examples: `i medalo (i + 1);`, `a[0] medalo 7;`

#### Loop, condition and break

```
While        -> jabtak ( Expr ) shuro StmtList khatam

If           -> agar ( Expr ) shuro StmtList khatam ElsePart

ElsePart     -> warna shuro StmtList khatam
              | empty

Break        -> nikal ;
```

#### Input and output

```
Print        -> likho ( PrintItem ) ;

PrintItem    -> string
              | Expr

Read         -> parho ( id IndexPart ) ;
```

#### Expressions

```
Expr         -> AndExpr OrTail
OrTail       -> ya AndExpr OrTail
              | empty

AndExpr      -> RelExpr AndTail
AndTail      -> aur RelExpr AndTail
              | empty

RelExpr      -> AddExpr RelTail
RelTail      -> RelOp AddExpr
              | empty
RelOp        -> = | != | < | > | <= | >=

AddExpr      -> Term AddTail
AddTail      -> + Term AddTail
              | - Term AddTail
              | empty

Term         -> Factor TermTail
TermTail     -> * Factor TermTail
              | / Factor TermTail
              | % Factor TermTail
              | empty

Factor       -> ( Expr )
              | id IndexPart
              | int_const
              | real_const
              | char_const
              | - Factor
              | nahi Factor
```

#### Operator precedence

| Level       | Operators           | Associativity |
| ----------- | ------------------- | ------------- |
| 1 (highest) | ( ), [ ]            | none          |
| 2           | unary -, nahi       | right         |
| 3           | *, /, %             | left          |
| 4           | +, -                | left          |
| 5           | =, !=, <, >, <=, >= | none          |
| 6           | aur                 | left          |
| 7 (lowest)  | ya                  | left          |

For example, `a + b * c` means `a + (b * c)`, and `marks >= 70 aur marks < 85` means `(marks >= 70) aur (marks < 85)`.

#### Ambiguity

The grammar is unambiguous. Each precedence level has its own non-terminal (Expr, AndExpr, RelExpr, AddExpr, Term, Factor), so every expression has only one parse tree. The dangling else problem does not occur because every agar, warna and jabtak block must end with khatam.

#### Rules checked by the semantic analyzer

The grammar only checks the structure of the program. The following rules are checked later by the semantic analyzer:

1. A variable must be declared before it is used.
2. A variable cannot be declared twice.
3. Array size must be greater than 0, and an array cannot be given an initial value in its declaration.
4. nikal is only allowed inside a jabtak loop.
5. Types must be compatible. For example, assigning a real value to an int16 variable gives a warning.


## 3. Data Structures

All data structures are written in C. Text is stored in fixed size character arrays, and lists that grow are stored in arrays that are made bigger with `realloc` when they are full.

| Data structure          | Built by       | Used by                           |
| ----------------------- | -------------- | --------------------------------- |
| Token                   | Lexer          | Parser                            |
| Token list              | Lexer          | Parser                            |
| Keyword table           | Fixed in code  | Lexer                             |
| Symbol table            | Parser         | Semantic analyzer, code generator |
| Abstract syntax tree    | Parser         | Semantic analyzer, code generator |
| Three address code list | Code generator | Later phases                      |

### 3.1 Token

```
typedef struct {
    char type[16];
    char lexeme[256];
    int  line;
} Token;
```

| Field  | Description                    | Example   |
| ------ | ------------------------------ | --------- |
| type   | token type                     | KW_JABTAK |
| lexeme | text from the source code      | jabtak    |
| line   | line number in the source file | 13        |

### 3.2 Token List

A growing array of tokens in the same order as the source code, ending with an EOF token. The parser reads it from left to right using an index that points to the current token.

```
typedef struct {
    Token *items;
    int    count;
    int    capacity;
} TokenList;
```

| Field    | Description                             |
| -------- | --------------------------------------- |
| items    | array of tokens                         |
| count    | number of tokens in the array           |
| capacity | number of tokens the array has room for |

### 3.3 Keyword Table

A fixed array of pairs that maps each keyword to its token type, for example `jabtak` to `KW_JABTAK` and `int16` to `KW_INT16`. The lexer searches it to decide whether a word is a keyword or an ID.

```
typedef struct {
    const char *word;
    const char *type;
} Keyword;

Keyword KEYWORDS[] = {
    {"int16", "KW_INT16"},
    {"jabtak", "KW_JABTAK"},
    ...
};
```

### 3.4 Symbol Table

A growing array of Symbol structs, one for each declared variable, in the order they are declared. A variable is found by searching the array for its name.

```
typedef struct {
    char name[256];
    char type[256];
    int  isArray;
    int  size;
    int  line;
} Symbol;
```

| Field   | Description                                |
| ------- | ------------------------------------------ |
| name    | variable name                              |
| type    | int16, int32, uint16, uint32, real or char |
| isArray | 1 if the variable is an array, 0 otherwise |
| size    | array size, or 1 for a normal variable     |
| line    | line where the variable is declared        |

Example for Program 1:

| name | type  | isArray | size | line |
| ---- | ----- | ------- | ---- | ---- |
| SIZE | int32 | false   | 1    | 3    |
| a    | int16 | true    | 5    | 4    |
| i    | int32 | false   | 1    | 5    |

The symbol table is used to report undeclared variables, variables declared twice, and type mismatches. Citu has no functions, so there is only one global scope.

### 3.5 Abstract Syntax Tree

```
typedef struct Node {
    char kind[16];
    char value[256];
    int  line;
    struct Node **children;
    int  childCount;
    int  childCapacity;
} Node;
```

| Field         | Description                                                            |
| ------------- | ---------------------------------------------------------------------- |
| kind          | type of node, for example While, If, Assign, BinOp                     |
| value         | extra information, for example the operator, variable name or constant |
| line          | line number in the source file                                         |
| children      | array of pointers to the child nodes                                   |
| childCount    | number of children                                                     |
| childCapacity | number of children the array has room for                              |

Node kinds:

| Kind      | Value          | Children                                       |
| --------- | -------------- | ---------------------------------------------- |
| Program   | none           | statements                                     |
| StmtList  | none           | statements inside a block                      |
| Decl      | type name      | Id, optional ArraySize, optional initial value |
| Assign    | none           | target (Id or Index), expression               |
| While     | none           | condition, StmtList                            |
| If        | none           | condition, StmtList, optional Else             |
| Else      | none           | StmtList                                       |
| Break     | none           | none                                           |
| Print     | none           | String or expression                           |
| Read      | none           | target (Id or Index)                           |
| BinOp     | operator       | left operand, right operand                    |
| UnOp      | - or nahi      | operand                                        |
| Index     | none           | Id, index expression                           |
| Id        | variable name  | none                                           |
| Const     | constant value | none                                           |
| String    | string text    | none                                           |
| ArraySize | array size     | none                                           |

Example AST for `jabtak (i < SIZE) shuro i medalo (i + 1); khatam`:

```
While
  BinOp(<)
    Id(i)
    Id(SIZE)
  StmtList
    Assign
      Id(i)
      BinOp(+)
        Id(i)
        Const(1)
```

Parentheses and the keywords shuro and khatam are not stored in the AST, because the structure of the tree already shows the grouping.

### 3.6 Three Address Code List

A growing array of instructions. Each instruction has at most one operator.

```
typedef struct {
    char op[16];
    char arg1[256];
    char arg2[256];
    char result[256];
} Quad;
```

Example: the instruction `t4 = i + 1` is stored with op `+`, arg1 `i`, arg2 `1` and result `t4`.


## 4. Intermediate File Format

Each component of the compiler reads the file produced by the previous component and writes its own output file. For a source file named program1.citu:

| Component                   | Input file                 | Output files               |
| --------------------------- | -------------------------- | -------------------------- |
| Lexer                       | program1.citu              | program1.tok               |
| Parser                      | program1.tok               | program1.ast, program1.sym |
| Semantic analyzer           | program1.ast, program1.sym | program1.sem, program1.err |
| Intermediate code generator | program1.sem               | program1.tac               |

All files are plain text.

### 4.1 Lexer Output (.tok)

One token per line with three columns separated by tabs: line number, token type and lexeme.

```
<line>    <TOKEN_TYPE>    <lexeme>
```

Example for Program 1:

```
3    KW_INT32     int32
3    ID           SIZE
3    KW_MEDALO    medalo
3    INT_CONST    5
3    SEMICOLON    ;
4    KW_INT16     int16
4    ID           a
4    LBRACKET     [
4    INT_CONST    5
4    RBRACKET     ]
4    SEMICOLON    ;
5    KW_INT32     int32
5    ID           i
5    KW_MEDALO    medalo
5    INT_CONST    0
5    SEMICOLON    ;
...
13   KW_JABTAK    jabtak
13   LPAREN       (
13   ID           i
13   LT           <
13   ID           SIZE
13   RPAREN       )
13   KW_SHURO     shuro
...
26   KW_KHATAM    khatam
27   EOF          $
```

Comments and whitespace are not written to this file. The last line is always the EOF token with lexeme `$`. If a lexical error is found, the lexer stops and reports it in one of these formats:

```
<line>: LEXICAL ERROR: unknown character '<character>'
<line>: LEXICAL ERROR: unterminated string
<line>: LEXICAL ERROR: invalid character constant
<line>: LEXICAL ERROR: token too long
```

### 4.2 Parser Output (.ast)

The tree is written as indented text. Each node is on its own line, and each child is indented two spaces more than its parent. A node is written as `Kind` or `Kind(value)`, and statement nodes are followed by `@line`.

Example for Program 1:

```
Program
  Decl(int32) @3
    Id(SIZE)
    Const(5)
  Decl(int16) @4
    Id(a)
    ArraySize(5)
  Decl(int32) @5
    Id(i)
    Const(0)
  Assign @7
    Index
      Id(a)
      Const(0)
    Const(7)
  ...
  While @13
    BinOp(<)
      Id(i)
      Id(SIZE)
    StmtList
      If @14
        BinOp(=)
          Index
            Id(a)
            Id(i)
          Const(0)
        StmtList
          Break @15
      Assign @17
        Id(i)
        BinOp(+)
          Id(i)
          Const(1)
  If @20
    BinOp(<)
      Id(i)
      Id(SIZE)
    StmtList
      Print @21
        String("Pehla zero is index par hai: ")
      Print @22
        Id(i)
    Else
      StmtList
        Print @25
          String("Array mein koi zero nahi")
```

If a syntax error is found, the parser stops and reports it in this format:

```
<line>: SYNTAX ERROR: expected <token type>, found <token type> '<lexeme>'
```

When more than one token type is possible, the word `expression` or `statement` is written instead of a token type, for example `expected expression, found RPAREN ')'`.

### 4.3 Symbol Table File (.sym)

One variable per line with columns separated by `|`:

```
name | type | isArray | size | line
```

Example for Program 1:

```
SIZE | int32 | false | 1 | 3
a    | int16 | true  | 5 | 4
i    | int32 | false | 1 | 5
```

### 4.4 Semantic Analyzer Output (.sem and .err)

The .sem file uses the same format as the .ast file, but every expression node also shows its type in square brackets:

```
Assign @17
  Id(i) [int32]
  BinOp(+) [int32]
    Id(i) [int32]
    Const(1) [int32]
```

The .err file contains one error or warning per line:

```
<line>: <ERROR or WARNING>: <message>
```

Example:

```
12: ERROR: variable 'total' used but not declared
20: WARNING: real value assigned to int16 variable 'x'
```

If there are no errors, the .err file is empty and compilation continues. If there is at least one error, compilation stops.

### 4.5 Intermediate Code Output (.tac)

One instruction per line. The allowed instruction forms are:

| Form              | Meaning                     |
| ----------------- | --------------------------- |
| x = y op z        | binary operation            |
| x = op y          | unary operation (- or nahi) |
| x = y             | copy                        |
| x = a[i]          | read from array             |
| a[i] = x          | write to array              |
| L1:               | label                       |
| goto L1           | jump                        |
| ifFalse x goto L1 | jump if x is false          |
| print x           | output                      |
| read x            | input                       |

Temporary variables are named t1, t2, and so on. Labels are named L1, L2, and so on. In three address code, `==` is used for equality so that it is not confused with the copy instruction.

Example for the jabtak loop of Program 1:

```
L1:
    t1 = i < SIZE
    ifFalse t1 goto L2
    t2 = a[i]
    t3 = t2 == 0
    ifFalse t3 goto L3
    goto L2
L3:
    t4 = i + 1
    i = t4
    goto L1
L2:
```

L1 is the start of the loop. If the condition is false, control jumps to L2, which is after the loop. The nikal statement becomes `goto L2`. At the end of the loop body, control jumps back to L1.


## 5. Git Repository

Student ID: bscs23207

Repository URL: https://github.com/hafizafaseehanoor-design/citu-compiler

Commit Number:

Instructor and TA access: umarsuleman@gmail.com and mscs24052@itu.edu.pk added as collaborators.

Repository structure:

```
citu-compiler/
    README.md
    doc/
        Phase1_Citu_Language_Specification.md
    examples/
        program1_find_zero.citu
        program2_average.citu
        program3_pass_fail.citu
```
