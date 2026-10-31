#ifndef EXPRESSION_PARSER_H
#define EXPRESSION_PARSER_H

#include "token.h"

// Hlavní funkce pro zpracování výrazu precedenčním parserem
int parse_expression(Token *current_token);

#endif