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
#include "lexer.h"

/**
 * @brief Spustí syntaktickou analýzu a vygeneruje AST strom.
 * @param out_ast Výstupní ukazatel na kořen vygenerovaného AST stromu.
 * @param lexer Ukazatel na strukturu lexikálního analyzátoru.
 * @return ERR_OK při úspěchu, jinak chybový kód (ERR_LEXICAL, ERR_SYNTAX nebo ERR_INTERNAL).
 */
ErrorCode parse(AstNode **out_ast, Lexer *lexer);

/**
 * @brief Načte další token z lexikálního analyzátoru a vrátí případnou lexikální chybu.
 * @return Načtený token.
 */
Token parse_get_next_token(void);

/**
 * @brief Nahlédne na následující token bez jeho zpracování
 * @return Následující token uložený v lookahead bufferu
 */
Token peek_next_token(void);

/**
 * @brief Zpracuje volání funkce (IDENTIFIER(<ARGUMENT_LIST>)) a vytvoří uzel AST_CALL
 * @param out_node Výstupní ukazatel na uzel volání funkce (value: jméno funkce, left: zřetězený seznam argumentů)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
ErrorCode parse_function_call(AstNode **out_node);

#endif
