#include "ast.h"
#include "codegen.h"
#include "lexer.h"
#include "parser.h"
#include "semantics.h"
#include <stdio.h>

int main() {

    Lexer *lexer = lexer_init(); // inicializujeme lexikální analyzátor

    AstNode *ast = NULL; // deklarujeme proměnnou pro abstraktní syntaktický strom

    int result = parse(&ast, lexer); // uložíme si výsledek lexikální a syntaktické analýzy

    lexer_cleanup(&lexer); // lexikální analyzátor dokončil svou práci, můžeme ho uvolnit

    // zkontrolujeme výsledek lexikánlí a syntaktické analýzy
    if (result != ERR_OK) {
        return result;
    }

    result = sem_analyze(ast); // vygenerovaný abstraktní syntaktický strom pošleme na kontrolu sémantickému analyzátoru

    // zkontrolujeme výsledek sémantické analýzy
    if (result != ERR_OK) {
        return result;
    }

    result = cg_generate_from_ast(ast); // můžeme generovat cílový kód

    // zkontrolujeme výsledek generování kódu (může nastat ERR_INTERNAL)
    if (result != ERR_OK) {
        return result;
    }

    ast_free(ast); // nakonec uvolníme abstraktní syntaktický strom

    return 0;
}