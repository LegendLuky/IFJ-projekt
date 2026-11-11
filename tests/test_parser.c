#include <stdio.h>
#include <stddef.h>
#include "../src/parser.h"
#include "../src/token.h"
#include "../src/ast.h"


// Pomocná rekurzivní funkce pro vytištění AST
void ast_print(AstNode *node, int indent) {
    if (node == NULL) return;

    for (int i = 0; i < indent; i++) printf("  ");

    // Vytiskneme typ uzlu a hodnotu, pokud ji uzel má
    printf("Node type: %d", node->type);
    if (node->value) {
        printf(" (val: '%s')", node->value);
    }
    printf("\n");

    // Rekurzivně projdeme podstromy
    if (node->left) {
        for (int i = 0; i < indent; i++) printf("  ");
        printf(" [LEFT]:\n");
        ast_print(node->left, indent + 2);
    }
    if (node->right) {
        for (int i = 0; i < indent; i++) printf("  ");
        printf(" [RIGHT]:\n");
        ast_print(node->right, indent + 2);
    }
    if (node->third) {
        for (int i = 0; i < indent; i++) printf("  ");
        printf(" [THIRD]:\n");
        ast_print(node->third, indent + 2);
    }

    // Sourozence v seznamu (příkazy, parametry, funkce) projdeme přes next
    if (node->next) {
        for (int i = 0; i < indent; i++) printf("  ");
        printf(" [NEXT]:\n");
        ast_print(node->next, indent);
    }
}



// Mock scanneru pro automatické testy parseru
static Token test_tokens[] = {
    // 1. Prolog: import ifj26.* EOL
    {.type = TOKEN_IMPORT, .value = NULL, .line = 1},
    {.type = TOKEN_IDENTIFIER, .value = "ifj26", .line = 1},
    {.type = TOKEN_DOT, .value = NULL, .line = 1},
    {.type = TOKEN_MUL, .value = NULL, .line = 1},
    {.type = TOKEN_EOL, .value = NULL, .line = 1},

    // 2. Funkce: def add(a: Int, b: Int): Int = EOL
    {.type = TOKEN_DEF, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "add", .line = 3},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 3},
    {.type = TOKEN_COLON, .value = NULL, .line = 3},
    {.type = TOKEN_INT, .value = NULL, .line = 3},
    {.type = TOKEN_COMMA, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "b", .line = 3},
    {.type = TOKEN_COLON, .value = NULL, .line = 3},
    {.type = TOKEN_INT, .value = NULL, .line = 3},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_COLON, .value = NULL, .line = 3},
    {.type = TOKEN_INT, .value = NULL, .line = 3},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 3},
    {.type = TOKEN_EOL, .value = NULL, .line = 3},

    // Tělo funkce add (INDENT ... EOL DEDENT)
    {.type = TOKEN_INDENT, .value = NULL, .line = 4},
    {.type = TOKEN_RETURN, .value = NULL, .line = 4},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 4},
    {.type = TOKEN_ADD, .value = NULL, .line = 4},
    {.type = TOKEN_IDENTIFIER, .value = "b", .line = 4},
    {.type = TOKEN_EOL, .value = NULL, .line = 4},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 5},

    // 3. Hlavní funkce: @main def run(): Unit = EOL
    {.type = TOKEN_MAIN, .value = NULL, .line = 6},
    {.type = TOKEN_DEF, .value = NULL, .line = 6},
    {.type = TOKEN_IDENTIFIER, .value = "run", .line = 6},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 6},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 6},
    {.type = TOKEN_COLON, .value = NULL, .line = 6},
    {.type = TOKEN_UNIT, .value = NULL, .line = 6},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 6},
    {.type = TOKEN_EOL, .value = NULL, .line = 6},

    // Tělo hlavního bloku (INDENT)
    {.type = TOKEN_INDENT, .value = NULL, .line = 7},

    // val x: Int = 10 EOL
    {.type = TOKEN_VAL, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "x", .line = 7},
    {.type = TOKEN_COLON, .value = NULL, .line = 7},
    {.type = TOKEN_INT, .value = NULL, .line = 7},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 7},
    {.type = TOKEN_INT_LITERAL, .value = "10", .line = 7},
    {.type = TOKEN_EOL, .value = NULL, .line = 7},

    // val a = foo()
    {.type = TOKEN_VAL, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 7},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "foo", .line = 7},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 7},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 7},
    {.type = TOKEN_EOL, .value = NULL, .line = 7},

    // foo(a, b)
    {.type = TOKEN_IDENTIFIER, .value = "foo", .line = 7},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 7},
    {.type = TOKEN_COMMA, .value = "a", .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "b", .line = 7},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 7},
    {.type = TOKEN_EOL, .value = NULL, .line = 7},

    // var res = x * (2 + 3) EOL
    {.type = TOKEN_VAR, .value = NULL, .line = 8},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 8},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 8},
    {.type = TOKEN_IDENTIFIER, .value = "x", .line = 8},
    {.type = TOKEN_MUL, .value = NULL, .line = 8},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 8},
    {.type = TOKEN_INT_LITERAL, .value = "2", .line = 8},
    {.type = TOKEN_ADD, .value = NULL, .line = 8},
    {.type = TOKEN_INT_LITERAL, .value = "3", .line = 8},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 8},
    {.type = TOKEN_EOL, .value = NULL, .line = 8},

    // if res > 20 then EOL
    {.type = TOKEN_IF, .value = NULL, .line = 9},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 9},
    {.type = TOKEN_GT, .value = NULL, .line = 9},
    {.type = TOKEN_INT_LITERAL, .value = "20", .line = 9},
    {.type = TOKEN_THEN, .value = NULL, .line = 9},
    {.type = TOKEN_EOL, .value = NULL, .line = 9},

    // THEN blok: INDENT ... EOL DEDENT
    {.type = TOKEN_INDENT, .value = NULL, .line = 10},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 10},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 10},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 10},
    {.type = TOKEN_ADD, .value = NULL, .line = 10},
    {.type = TOKEN_INT_LITERAL, .value = "1", .line = 10},
    {.type = TOKEN_EOL, .value = NULL, .line = 10},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 11},

    // else EOL
    {.type = TOKEN_ELSE, .value = NULL, .line = 11},
    {.type = TOKEN_EOL, .value = NULL, .line = 11},

    // ELSE blok: INDENT ... EOL DEDENT
    {.type = TOKEN_INDENT, .value = NULL, .line = 12},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 12},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 12},
    {.type = TOKEN_INT_LITERAL, .value = "0", .line = 12},
    {.type = TOKEN_EOL, .value = NULL, .line = 12},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 13}, 

    // hned začíná while res < 50 do EOL
    {.type = TOKEN_WHILE, .value = NULL, .line = 14},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 14},
    {.type = TOKEN_LT, .value = NULL, .line = 14},
    {.type = TOKEN_INT_LITERAL, .value = "50", .line = 14},
    {.type = TOKEN_DO, .value = NULL, .line = 14},
    {.type = TOKEN_EOL, .value = NULL, .line = 14},

    // WHILE blok: INDENT ... EOL DEDENT
    {.type = TOKEN_INDENT, .value = NULL, .line = 15},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 15},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 15},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 15},
    {.type = TOKEN_ADD, .value = NULL, .line = 15},
    {.type = TOKEN_INT_LITERAL, .value = "10", .line = 15},
    {.type = TOKEN_EOL, .value = NULL, .line = 15},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 16},

    // return EOL
    {.type = TOKEN_RETURN, .value = NULL, .line = 17},
    {.type = TOKEN_EOL, .value = NULL, .line = 17},

    // Konec hlavního bloku DEDENT
    {.type = TOKEN_DEDENT, .value = NULL, .line = 18},

    // Konec souboru
    {.type = TOKEN_EOF, .value = NULL, .line = 19}
};


static size_t token_index = 0;

Token get_next_token(void) {
    return test_tokens[token_index++];
}

Token peek_next_token(void) {
    return test_tokens[token_index];
}

int main(void) {
    
    AstNode *ast = NULL;
    int res = parse(&ast);

    if (res == 0 && ast != NULL) {
        printf("\n--- Vygenerovany AST strom ---\n");
        ast_print(ast, 0);

        // Ověříme, že ast_free nespadne na zacyklení nebo neplatném ukazateli
        ast_free(ast);
        printf("\nAST uspesne uvolnen z pameti.\n");
    }

    if (res == 0) {
        printf("SUCCESS: Syntakticka analyza probehla v poradku!\n");
    } else {
        printf("ERROR: Syntakticka chyba! Kod chyby: %d\n", res);
    }

    return res;
}