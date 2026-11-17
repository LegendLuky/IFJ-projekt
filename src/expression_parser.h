/**
 * @file expression_parser.h
 *
 * @brief Hlavičkový soubor precedenčního syntaktického analyzátoru výrazů
 * @author Ondřej Švorčík (xsvorco00)
 */

#ifndef EXPRESSION_PARSER_H
#define EXPRESSION_PARSER_H

#include "token.h"
#include "ast.h"
#include "error.h"

/**
 * Hlavní funkce precedenčního parseru pro vyhodnocení výrazu
 * @param current_token Ukazatel na aktuálně zpracovávaný token
 * @param out_node Výstupní ukazatel, do kterého se uloží vytvořený kořenový uzel AST
 * @return ERR_OK při úspěchu, jinak chybový kód.
 */
ErrorCode parse_expression(Token *current_token, AstNode **out_node);

#endif