/**
 * @file parser.h
 *
 * @brief Hlavičkový soubor syntaktického analyzátoru
 * @author Ondřej Švorčík (xsvorco00)
 */

#ifndef PARSER_H
#define PARSER_H

#include "token.h"
#include "ast.h"
#include "error.h"

/**
 * @brief Spustí syntaktickou analýzu programu a vygeneruje AST strom.
 * 
 * @param out_ast Výstupní ukazatel na kořen vygenerovaného AST stromu
 * @return int ERR_OK při úspěchu, chybový kód při syntaktické nebo interní chybě
 */
ErrorCode parse(AstNode **out_ast);

// Funkce pro načtení dalšího tokenu
Token parse_get_next_token(void);

// Funkce pro načtení dalšího tokenu (poskytne scanner)
Token get_next_token(void);

#endif
