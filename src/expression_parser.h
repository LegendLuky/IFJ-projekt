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

// Hlavní funkce pro zpracování výrazu precedenčním parserem
ErrorCode parse_expression(Token *current_token, AstNode **out_node);

#endif