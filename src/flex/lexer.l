%option noyywrap noinput nounput

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>

#ifdef WITH_PARSER
#include "flex/lexer.h"
#include "parser.h"
#else
/* 单独运行 flex 和 gcc 时不需要先生成 Bison 头文件。 */
enum Token {
    ID = 258, NUM, STRING, ERRORCHAR,
    INT, VOID, IF, ELSE, WHILE, DO, FOR, BREAK, CONTINUE, RETURN,
    LT, LE, GT, GE, EQ, NE, ASSIGN,
    ADD, SUB, MUL, DIV, MOD, XOR, INC, DEC,
    AND, OR, NOT, AMPERSAND,
    LPAREN, RPAREN, LBRACE, RBRACE, COMMA, SEMICOLON
};
#endif

int errorCount = 0;
int lineNumber = 1;
static int commentLine;
static void reportError(int line, const char *message, const char *text);
%}

letter      [A-Za-z_]
digit       [0-9]
id          {letter}({letter}|{digit})*
exponent    [eE][+-]?{digit}+
decimal     ({digit}+\.{digit}*|\.{digit}+)
number      (0[xX][0-9a-fA-F]+|({digit}+|{decimal}){exponent}?)
stringBody  ([^"\\\r\n]|\\[^\r\n])*

%x COMMENT

%%

  /* Flex 2.5.4 开启 yylineno 会限制长 Token，单独统计两种状态下的换行。 */
<INITIAL,COMMENT>(\r\n|\r|\n)  { ++lineNumber; }
[ \t\f\v]+              { /* 跳过其他空白 */ }
"//"[^\r\n]*            { /* 跳过单行注释 */ }
"/*"                    { commentLine = lineNumber; BEGIN(COMMENT); }
<COMMENT>"*/"           { BEGIN(INITIAL); }
<COMMENT>[^*\r\n]+      { /* 跳过注释正文 */ }
<COMMENT>"*"            { /* 单独的星号不会结束注释 */ }
<COMMENT><<EOF>>        {
                            reportError(commentLine, "unterminated block comment", "/*");
                            yyterminate();
                        }

  /* 关键字和标识符匹配长度相同时，排在前面的规则优先。 */
"int"                   { return INT; }
"void"                  { return VOID; }
"if"                    { return IF; }
"else"                  { return ELSE; }
"while"                 { return WHILE; }
"do"                    { return DO; }
"for"                   { return FOR; }
"break"                 { return BREAK; }
"continue"              { return CONTINUE; }
"return"                { return RETURN; }
{id}                    { return ID; }

  /* 正负号由语法分析器判断，只有指数部分可以自带符号。 */
{number}                { return NUM; }
({digit}|\.{digit})[A-Za-z0-9_.]* {
                            reportError(lineNumber, "invalid number", yytext);
                            return ERRORCHAR;
                        }
\"{stringBody}\"        { return STRING; }
\"{stringBody}\\?       {
                            reportError(lineNumber, "unterminated string", yytext);
                            return ERRORCHAR;
                        }

"<"                     { return LT; }
"<="                    { return LE; }
">"                     { return GT; }
">="                    { return GE; }
"=="                    { return EQ; }
"!="                    { return NE; }
"="                     { return ASSIGN; }

"+"                     { return ADD; }
"-"                     { return SUB; }
"*"                     { return MUL; }
"/"                     { return DIV; }
"%"                     { return MOD; }
"^"                     { return XOR; }
"++"                    { return INC; }
"--"                    { return DEC; }

"&&"                    { return AND; }
"||"                    { return OR; }
"!"                     { return NOT; }
"&"                     { return AMPERSAND; }

"("                     { return LPAREN; }
")"                     { return RPAREN; }
"{"                     { return LBRACE; }
"}"                     { return RBRACE; }
","                     { return COMMA; }
";"                     { return SEMICOLON; }

.                       {
                            reportError(lineNumber, "unexpected character", yytext);
                            return ERRORCHAR;
                        }

%%

static void reportError(int line, const char *message, const char *text) {
    fprintf(stderr, "Lexical error at line %d: %s '%s'\n", line, message, text);
    ++errorCount;
}

/* 上机报告中的单词名与 Bison 的内部 Token 分开，main 仍按 ID 交给语法分析器。 */
static const char *tokenName(int token) {
    switch (token) {
        case ID:        return "ID";
        case NUM:       return "NUMBER";
        case STRING:    return "STRING";
        case ERRORCHAR: return "ERRORCHAR";
        case INT:       return "TYPE";
        case VOID:      return "VOID";
        case IF:        return "IF";
        case ELSE:      return "ELSE";
        case WHILE:     return "WHILE";
        case DO:        return "DO";
        case FOR:       return "FOR";
        case BREAK:     return "BREAK";
        case CONTINUE:  return "CONTINUE";
        case RETURN:    return "RETURN";
        case LT:        return "LESS";
        case LE:        return "LESS_EQUAL";
        case GT:        return "GREATER";
        case GE:        return "GREATER_EQUAL";
        case EQ:        return "EQUAL";
        case NE:        return "NOT_EQUAL";
        case ASSIGN:    return "ASSIGN";
        case ADD:       return "ADD";
        case SUB:       return "SUB";
        case MUL:       return "MUL";
        case DIV:       return "DIV";
        case MOD:       return "MOD";
        case XOR:       return "XOR";
        case INC:       return "INC";
        case DEC:       return "DEC";
        case AND:       return "AND";
        case OR:        return "OR";
        case NOT:       return "NOT";
        case AMPERSAND: return "AMPERSAND";
        case LPAREN:    return "LP";
        case RPAREN:    return "RP";
        case LBRACE:    return "LBRACE";
        case RBRACE:    return "RBRACE";
        case COMMA:     return "COMMA";
        case SEMICOLON: return "SEMICOLON";
        default:        return "UNKNOWN";
    }
}

/* 词法阶段无需源程序符合文法。同一词素复用首次出现时的编号。 */
typedef struct Identifier {
    struct Identifier *next;
    unsigned long id;
    char name[];
} Identifier;

static unsigned long identifierId(Identifier **head) {
    for (Identifier *item = *head; item; item = item->next) {
        if (strcmp(item->name, yytext) == 0) return item->id;
    }
    Identifier *item = malloc(sizeof(*item) + yyleng + 1);
    if (!item) return 0;
    item->id = *head ? (*head)->id + 1 : 1;
    memcpy(item->name, yytext, yyleng + 1);
    item->next = *head;
    *head = item;
    return item->id;
}

static void writeNumber(void) {
    const int hex = yytext[0] == '0' && (yytext[1] == 'x' || yytext[1] == 'X');
    errno = 0;
    if (hex || !strpbrk(yytext, ".eE")) {
        const unsigned long long value = strtoull(yytext, NULL, hex ? 16 : 10);
        if (!errno) {
            fprintf(yyout, "%llu", value);
            return;
        }
    } else {
        const double value = strtod(yytext, NULL);
        if (!errno && isfinite(value)) {
            fprintf(yyout, "%.15g", value);
            return;
        }
    }
    fputs(yytext, yyout);
}

int dumpTokens(void) {
    Identifier *identifiers = NULL;
    int token;
    if (!yyout) yyout = stdout;
    fputs("单词            词素            属性\n", yyout);
    while ((token = yylex()) != 0) {
        const int isMain = token == ID && strcmp(yytext, "main") == 0;
        fprintf(yyout, "%-14s  ", isMain ? "MAIN" : tokenName(token));
        if (token == ID && !isMain) {
            unsigned long id = identifierId(&identifiers);
            if (!id) {
                reportError(lineNumber, "cannot store identifier", yytext);
                break;
            }
            fprintf(yyout, "%-14s  %lu", yytext, id);
        } else if (token == NUM) {
            fprintf(yyout, "%-14s  ", yytext);
            writeNumber();
        } else {
            fputs(yytext, yyout);
        }
        fputc('\n', yyout);
    }
    while (identifiers) {
        Identifier *next = identifiers->next;
        free(identifiers);
        identifiers = next;
    }
    if (errorCount > 0) {
        fprintf(stderr, "%d lexical error(s)\n", errorCount);
        return 1;
    }
    return 0;
}

#ifndef WITH_PARSER
int main(int argc, char **argv) {
    if (argc > 3) {
        fprintf(stderr, "Usage: %s [input [output]]\n", argv[0]);
        return 1;
    }
    if (argc == 3 && strcmp(argv[1], argv[2]) == 0) {
        fprintf(stderr, "Input and output must be different files.\n");
        return 1;
    }

    yyin = stdin;
    yyout = stdout;
    if (argc >= 2) {
        yyin = fopen(argv[1], "r");
        if (!yyin) {
            perror(argv[1]);
            return 1;
        }
    }
    if (argc == 3) {
        yyout = fopen(argv[2], "w");
        if (!yyout) {
            perror(argv[2]);
            fclose(yyin);
            return 1;
        }
    }

    int result = dumpTokens();
    if (yyin != stdin) {
        fclose(yyin);
    }
    if (yyout != stdout && fclose(yyout) != 0) {
        perror(argv[2]);
        return 1;
    }
    return result;
}
#endif
