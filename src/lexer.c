#include "lexer.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Lexer *lexer_init() {
    Lexer *lexer = calloc(1, sizeof(Lexer));

    if (lexer == NULL) {
        return NULL;
    }

    if (indent_push(0, &(lexer->indent_stack)) != ERR_OK) {
        free(lexer);
        return NULL;
    }

    lexer->line_empty = true;

    return lexer;
}

Token create_token(TokenType type, char *value, unsigned int line) {
    Token token;
    token.type = type;
    token.value = strdup(value);
    token.line = line;
    return token;
}

Token get_next_token(Lexer *lexer) {
    if (lexer == NULL) {
        Token error = create_token(TOKEN_ERROR, "", lexer->line);
        return error;
    }

    int input = getchar();
    switch (input) {
    case EOF:
        return create_token(TOKEN_EOF, NULL, lexer->line);
    case EOL:
        if (!lexer->line_empty && lexer->bracket_depth == 0) {
            return create_token(TOKEN_EOL, NULL, lexer->line);
        }
        break;
    }
}