/*
 * dump_tokens.c - vypise vsechny tokeny, ktere lexer vrati pro vstup ze stdin
 *
 * Preklad:
 *   gcc -std=gnu11 -Wall -Wextra -g -o dump_tokens dump_tokens.c lexer.c \
 *       indent_stack.c symtable.c temp_hash.c token_queue.c
 *
 * Pouziti:
 *   ./dump_tokens < ukazka.ifj26            # vsechny tokeny
 *   ./dump_tokens -s < ukazka.ifj26         # jen souhrn (kolik kterych tokenu)
 *   ./dump_tokens -q < ukazka.ifj26         # jen EOL/INDENT/DEDENT skryt
 *
 * Navratovy kod: 0 = dojelo se po EOF bez chyby, 1 = lexikalni chyba.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "token.h"

#define N(t) [t] = #t
static const char *NAMES[] = {
    N(TOKEN_EOF),        N(TOKEN_IMPORT),         N(TOKEN_DEF),          N(TOKEN_VAL),
    N(TOKEN_VAR),        N(TOKEN_IF),             N(TOKEN_ELSE),         N(TOKEN_THEN),
    N(TOKEN_WHILE),      N(TOKEN_DO),             N(TOKEN_RETURN),       N(TOKEN_INT),
    N(TOKEN_DOUBLE),     N(TOKEN_STRING),         N(TOKEN_UNIT),         N(TOKEN_IDENTIFIER),
    N(TOKEN_INT_LITERAL), N(TOKEN_DOUBLE_LITERAL), N(TOKEN_STRING_LITERAL), N(TOKEN_MAIN),
    N(TOKEN_DOT),        N(TOKEN_NOT),            N(TOKEN_LBRACKET),     N(TOKEN_RBRACKET),
    N(TOKEN_COLON),      N(TOKEN_SEMICOLON),      N(TOKEN_ASSIGN),       N(TOKEN_COMMA),
    N(TOKEN_EOL),        N(TOKEN_INDENT),         N(TOKEN_DEDENT),       N(TOKEN_ADD),
    N(TOKEN_SUB),        N(TOKEN_MUL),            N(TOKEN_DIV),          N(TOKEN_EQ),
    N(TOKEN_NEQ),        N(TOKEN_LT),             N(TOKEN_GT),           N(TOKEN_LTE),
    N(TOKEN_GTE),        N(TOKEN_ERROR),          N(INDENT_ERROR),       N(INTERNAL_ERROR),
};

static void print_value(const char *v) {
    putchar('"');
    for (; *v; v++) {
        unsigned char c = (unsigned char)*v;
        if (c == '\n')
            fputs("\\n", stdout);
        else if (c == '\t')
            fputs("\\t", stdout);
        else if (c == '\r')
            fputs("\\r", stdout);
        else if (c == '\\')
            fputs("\\\\", stdout);
        else if (c == '"')
            fputs("\\\"", stdout);
        else
            putchar(c);
    }
    putchar('"');
}

int main(int argc, char **argv) {
    int summary_only = 0, quiet = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-s") == 0)
            summary_only = 1;
        else if (strcmp(argv[i], "-q") == 0)
            quiet = 1;
    }

    Lexer *lexer = lexer_init();
    if (!lexer) {
        fputs("lexer_init selhal\n", stderr);
        return 99;
    }

    int counts[sizeof NAMES / sizeof NAMES[0]] = {0};
    int total = 0, rc = 0;
    for (;;) {
        Token t = get_next_token(lexer);
        total++;
        counts[t.type]++;
        int layout = t.type == TOKEN_EOL || t.type == TOKEN_INDENT || t.type == TOKEN_DEDENT;
        if (!summary_only && !(quiet && layout)) {
            printf("%4u  %-22s", t.line, NAMES[t.type]);
            if (t.value) {
                putchar(' ');
                print_value(t.value);
            }
            putchar('\n');
        }
        int is_err = t.type == TOKEN_ERROR || t.type == INDENT_ERROR || t.type == INTERNAL_ERROR;
        if (is_err)
            fprintf(stderr, "\n!! lexikalni chyba na radku %u (%s)\n", t.line, NAMES[t.type]);
        int is_eof = t.type == TOKEN_EOF;
        free(t.value); /* hodnotu tokenu vlastni volajici */
        if (is_err) {
            rc = 1;
            break;
        }
        if (is_eof)
            break;
    }

    printf("\n==== souhrn: %d tokenu ====\n", total);
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++)
        if (counts[i])
            printf("%-22s %d\n", NAMES[i], counts[i]);

    lexer_cleanup(&lexer);
    return rc;
}
