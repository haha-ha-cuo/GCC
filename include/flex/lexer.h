#pragma once

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

extern FILE *yyin;
extern char *yytext;
extern int lineNumber;
extern int errorCount;

int yylex(void);
int dumpTokens(void);

#ifdef __cplusplus
}
#endif
