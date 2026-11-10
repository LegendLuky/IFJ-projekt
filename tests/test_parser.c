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
    // Prolog
    {.type = TOKEN_IMPORT, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "ifj26"},
    {.type = TOKEN_DOT, .value = NULL},
    {.type = TOKEN_MUL, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Funkce: def test_expressions() =
    {.type = TOKEN_DEF, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "test_expressions"},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // 1. Test priority: a + b * c
    {.type = TOKEN_VAL, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "res1"},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "a"},
    {.type = TOKEN_ADD, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "b"},
    {.type = TOKEN_MUL, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "c"},
    {.type = TOKEN_EOL, .value = NULL},

    // 2. Test závorek: (a + b) * (c - d)
    {.type = TOKEN_VAL, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "res2"},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "a"},
    {.type = TOKEN_ADD, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "b"},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_MUL, .value = NULL},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "c"},
    {.type = TOKEN_SUB, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "d"},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // 3. Test zanořených závorek: ((a + 1) / 2)
    {.type = TOKEN_VAL, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "res3"},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "a"},
    {.type = TOKEN_ADD, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "1"},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_DIV, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "2"},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // 4. Test relace ve while: while x + 1 < y * 2 do ...
    {.type = TOKEN_WHILE, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "x"},
    {.type = TOKEN_ADD, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "1"},
    {.type = TOKEN_LT, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "y"},
    {.type = TOKEN_MUL, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "2"},
    {.type = TOKEN_DO, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    {.type = TOKEN_RETURN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Konec souboru
    {.type = TOKEN_EOF, .value = NULL}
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