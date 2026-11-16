#ifndef LEXER_DEBUG_H
#define LEXER_DEBUG_H
#include "lexer.h"
#include "token.h"

/**
 * @brief Vrati nazev typu tokenu jako retezec (napr. TOKEN_IDENTIFIER -> "TOKEN_IDENTIFIER")
 * @param type Typ tokenu
 * @return Staticky retezec (neuvolnovat), pro neplatnou hodnotu "UNKNOWN"
 */
const char *token_type_to_string(TokenType type);

/**
 * @brief Vrati nazev stavu lexeru jako retezec (napr. VALID_ID -> "VALID_ID")
 * @param state Stav konecneho automatu lexeru
 * @return Staticky retezec (neuvolnovat), pro neplatnou hodnotu "UNKNOWN"
 */
const char *lexer_state_to_string(lexer_state state);

#endif
