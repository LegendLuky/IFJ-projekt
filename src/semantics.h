/**
 * @file semantics.h
 *
 * @brief Hlavičkový soubor obsahující veřejnou funkci na zahájení sémantické analýzy
 * @author David Jonák (xjonakd00)
 */

#ifndef SEMANTICS_H
#define SEMANTICS_H
#include "ast.h"
#include "error.h"

/**
 * @brief Provede sémantickou analýzu celého AST (tedy celého programu)
 *
 * @param program Kořen AST (uzel AST_PROGRAM)
 * @return Odpovídající chybový kód
 */
ErrorCode sem_analyze(AstNode *program);

#endif