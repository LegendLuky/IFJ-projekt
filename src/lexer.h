#ifndef LEXER_H
#define LEXER_H

#include "token.h"
#include <stddef.h>

/**
 * @brief Mock struktura lexeru pro lokální testování parseru
 */
typedef struct {
    const Token *tokens;
    size_t count;
    size_t pos;
} Lexer;

/**
 * @brief Vrátí další token ze zadaného proudu tokenů
 */
Token get_next_token(Lexer *lexer);

#endif
