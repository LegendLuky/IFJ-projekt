#ifndef EXPRESSION_PARSER_H
#define EXPRESSION_PARSER_H

#include "token.h"
#include "ast.h"

// Hlavní funkce pro zpracování výrazu precedenčním parserem
int parse_expression(Token *current_token, AstNode **out_node);

#endif