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
 * @param root Kořenový uzel AST celého programu
 * @return 0 při úspěchu, 99 při interní chybě 
 */
int cg_generate_from_ast(AstNode *root);

#endif