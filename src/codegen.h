/**
 * @file codegen.h
 *
 * @brief Hlavičkový soubor obsahující veřejnou funkci na generování z AST
 * @author Filip Kvasnička (xkvasnf00)
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"

/**
 * @brief Hlavní funkce generátoru která projde abstraktní syntaktický strom a vygeneruje cílový kód IFJcode26
 * @param node Ukazatel na kořenový uzel AST celého programu
 */
void cg_generate_from_ast(AstNode *node);

#endif