%{
#include "bison/ast.hpp"
#include "flex/lexer.h"

static int yylex(SyntaxTree *tree);
static void yyerror(SyntaxTree *tree, const char *message);
%}

/* parser.h 也供 C 语言编译的 Flex 扫描器使用，只暴露结构体指针。 */
%code requires {
    struct AstNode;
    struct SyntaxTree;
}
%code provides {
    int yyparse(struct SyntaxTree *tree);
}

%parse-param {struct SyntaxTree *tree}
%lex-param {struct SyntaxTree *tree}
%locations
%error-verbose
%expect 0
%start program

%union {
    struct AstNode *node;
}

%token <node> ID "identifier" NUM "number" STRING "string"
%token ERRORCHAR
%token INT "int" VOID "void" IF "if" ELSE "else" WHILE "while" DO "do"
%token FOR "for" BREAK "break" CONTINUE "continue" RETURN "return"
%token LT "<" LE "<=" GT ">" GE ">=" EQ "==" NE "!=" ASSIGN "="
%token ADD "+" SUB "-" MUL "*" DIV "/" MOD "%" XOR "^" INC "++" DEC "--"
%token AND "&&" OR "||" NOT "!" AMPERSAND "&"
%token LPAREN "(" RPAREN ")" LBRACE "{" RBRACE "}" COMMA "," SEMICOLON ";"

%type <node> translation_unit external type parameters parameter_list parameter
%type <node> declaration declarator_list declarator block block_items block_item
%type <node> statement for_init optional_expression expression binary unary postfix
%type <node> primary arguments argument_list

/* 优先级从低到高。else 总是与最近的、还没有 else 的 if 配对。 */
%nonassoc IF_WITHOUT_ELSE
%nonassoc ELSE
%left OR
%left AND
%left XOR
%left AMPERSAND
%left EQ NE
%left LT LE GT GE
%left ADD SUB
%left MUL DIV MOD

%%

program
    : translation_unit { tree->root = $1; }
    ;

translation_unit
    : external                  { $$ = tree->make("Program", @1.first_line)->append($1); }
    | translation_unit external { $$ = $1->append($2); }
    ;

external
    : declaration
    | type ID LPAREN parameters RPAREN block
        { $$ = tree->make("Function", @1.first_line, "", {$1, $2, $4, $6}); }
    ;

type
    : INT  { $$ = tree->make("Type", @1.first_line, "int"); }
    | VOID { $$ = tree->make("Type", @1.first_line, "void"); }
    ;

parameters
    : /* empty */    { $$ = tree->make("Parameters", @$.first_line); }
    | VOID           { $$ = tree->make("Parameters", @1.first_line); }
    | parameter_list
    ;

parameter_list
    : parameter                      { $$ = tree->make("Parameters", @1.first_line)->append($1); }
    | parameter_list COMMA parameter { $$ = $1->append($3); }
    ;

parameter
    : type ID { $$ = tree->make("Parameter", @1.first_line, "", {$1, $2}); }
    ;

declaration
    : type declarator_list SEMICOLON
        { $$ = tree->make("Declaration", @1.first_line, "", {$1, $2}); }
    ;

declarator_list
    : declarator                       { $$ = tree->make("Declarators", @1.first_line)->append($1); }
    | declarator_list COMMA declarator { $$ = $1->append($3); }
    ;

declarator
    : ID                   { $$ = tree->make("Variable", @1.first_line, "", {$1}); }
    | ID ASSIGN expression { $$ = tree->make("Variable", @1.first_line, "", {$1, $3}); }
    ;

block
    : LBRACE block_items RBRACE { $$ = $2; }
    ;

block_items
    : /* empty */            { $$ = tree->make("Block", @$.first_line); }
    | block_items block_item { $$ = $1->append($2); }
    ;

block_item
    : declaration
    | statement
    ;

statement
    : block
    | SEMICOLON            { $$ = tree->make("Empty", @1.first_line); }
    | expression SEMICOLON { $$ = $1; }
    | IF LPAREN expression RPAREN statement %prec IF_WITHOUT_ELSE
        { $$ = tree->make("If", @1.first_line, "", {$3, $5}); }
    | IF LPAREN expression RPAREN statement ELSE statement
        { $$ = tree->make("If", @1.first_line, "", {$3, $5, $7}); }
    | WHILE LPAREN expression RPAREN statement
        { $$ = tree->make("While", @1.first_line, "", {$3, $5}); }
    | DO statement WHILE LPAREN expression RPAREN SEMICOLON
        { $$ = tree->make("DoWhile", @1.first_line, "", {$2, $5}); }
    | FOR LPAREN for_init optional_expression SEMICOLON optional_expression RPAREN statement
        { $$ = tree->make("For", @1.first_line, "", {$3, $4, $6, $8}); }
    | BREAK SEMICOLON   { $$ = tree->make("Break", @1.first_line); }
    | CONTINUE SEMICOLON { $$ = tree->make("Continue", @1.first_line); }
    | RETURN optional_expression SEMICOLON
        { $$ = tree->make("Return", @1.first_line, "", {$2}); }
    ;

/* for 的三个位置即使省略也保留 Empty 节点，便于后续生成跳转指令。 */
for_init
    : declaration
    | optional_expression SEMICOLON { $$ = $1; }
    ;

optional_expression
    : /* empty */ { $$ = tree->make("Empty", @$.first_line); }
    | expression
    ;

/* 赋值右结合，a = b = 1 等价于 a = (b = 1)。 */
expression
    : ID ASSIGN expression { $$ = tree->make("Assign", @2.first_line, "=", {$1, $3}); }
    | binary
    ;

binary
    : unary
    | binary OR binary        { $$ = tree->make("Binary", @2.first_line, "||", {$1, $3}); }
    | binary AND binary       { $$ = tree->make("Binary", @2.first_line, "&&", {$1, $3}); }
    | binary XOR binary       { $$ = tree->make("Binary", @2.first_line, "^", {$1, $3}); }
    | binary AMPERSAND binary { $$ = tree->make("Binary", @2.first_line, "&", {$1, $3}); }
    | binary EQ binary        { $$ = tree->make("Binary", @2.first_line, "==", {$1, $3}); }
    | binary NE binary        { $$ = tree->make("Binary", @2.first_line, "!=", {$1, $3}); }
    | binary LT binary        { $$ = tree->make("Binary", @2.first_line, "<", {$1, $3}); }
    | binary LE binary        { $$ = tree->make("Binary", @2.first_line, "<=", {$1, $3}); }
    | binary GT binary        { $$ = tree->make("Binary", @2.first_line, ">", {$1, $3}); }
    | binary GE binary        { $$ = tree->make("Binary", @2.first_line, ">=", {$1, $3}); }
    | binary ADD binary       { $$ = tree->make("Binary", @2.first_line, "+", {$1, $3}); }
    | binary SUB binary       { $$ = tree->make("Binary", @2.first_line, "-", {$1, $3}); }
    | binary MUL binary       { $$ = tree->make("Binary", @2.first_line, "*", {$1, $3}); }
    | binary DIV binary       { $$ = tree->make("Binary", @2.first_line, "/", {$1, $3}); }
    | binary MOD binary       { $$ = tree->make("Binary", @2.first_line, "%", {$1, $3}); }
    ;

unary
    : postfix
    | SUB unary       { $$ = tree->make("Unary", @1.first_line, "-", {$2}); }
    | ADD unary       { $$ = tree->make("Unary", @1.first_line, "+", {$2}); }
    | NOT unary       { $$ = tree->make("Unary", @1.first_line, "!", {$2}); }
    | AMPERSAND unary { $$ = tree->make("Unary", @1.first_line, "&", {$2}); }
    | INC unary       { $$ = tree->make("Prefix", @1.first_line, "++", {$2}); }
    | DEC unary       { $$ = tree->make("Prefix", @1.first_line, "--", {$2}); }
    ;

postfix
    : primary
    | postfix INC { $$ = tree->make("Postfix", @2.first_line, "++", {$1}); }
    | postfix DEC { $$ = tree->make("Postfix", @2.first_line, "--", {$1}); }
    | ID LPAREN arguments RPAREN { $$ = tree->make("Call", @1.first_line, "", {$1, $3}); }
    ;

primary
    : ID
    | NUM
    | STRING
    | LPAREN expression RPAREN { $$ = $2; }
    ;

arguments
    : /* empty */   { $$ = tree->make("Arguments", @$.first_line); }
    | argument_list
    ;

argument_list
    : expression                     { $$ = tree->make("Arguments", @1.first_line)->append($1); }
    | argument_list COMMA expression { $$ = $1->append($3); }
    ;

%%

/* 调用 Flex 的无参 yylex，在下一次扫描覆盖 yytext 前保存词素。 */
static int yylex(SyntaxTree *tree) {
    int token = yylex();
    yylloc.first_line = yylloc.last_line = lineNumber;
    switch (token) {
        case ID:     yylval.node = tree->make("Identifier", lineNumber, yytext); break;
        case NUM:    yylval.node = tree->make("Number", lineNumber, yytext); break;
        case STRING: yylval.node = tree->make("String", lineNumber, yytext); break;
        default:     yylval.node = nullptr;
    }
    return token;
}

static void yyerror(SyntaxTree *, const char *message) {
    // 词法错误已经由 Flex 报告，避免对同一位置重复报错。
    if (!errorCount) {
        fprintf(stderr, "Line %d: %s\n", lineNumber, message);
    }
}
