#ifndef PARSER_H
#define PARSER_H

#include "token.h"
#include "ast.h"

/**
 * @brief Spustí syntaktickou analýzu programu a vygeneruje AST strom.
 * 
 * @param out_ast Výstupní ukazatel na kořen vygenerovaného AST stromu
 * @return int ERR_OK při úspěchu, chybový kód při syntaktické nebo interní chybě
 */
int parse(AstNode **out_ast);

// Prototypy funkcí scanneru (poskytne je scanner)
Token get_next_token(void);
Token peek_next_token(void);

#endif
