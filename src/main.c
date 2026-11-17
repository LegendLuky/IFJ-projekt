#include "parser.h"
#include "lexer.h"
#include <stdio.h>


int main() {

    Lexer *lexer = lexer_init();

    AstNode *ast = NULL;

    int result = parse(&ast, lexer);

    if (result != ERR_OK) {
        return result;
    }

    lexer_cleanup(&lexer);

    printf("Vse OK");

    return 0;
}
