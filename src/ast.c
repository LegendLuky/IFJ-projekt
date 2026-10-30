#include "ast.h"
#include <stdio.h>
#include <stdlib.h>

AstNode *ast_new(AstType type, int line) {
    AstNode *node = calloc(1, sizeof(AstNode));

    if (node == NULL) {
        fprintf(stderr, "ERROR: alokace AST uzlu se nezdařila\n");
        return NULL;
    }

    node->type = type;
    node->line = line;

    return node;
}

void ast_list_append(AstNode **head, AstNode *node) {
    if (head == NULL || node == NULL) {
        fprintf(stderr, "ERROR: vložen prázdný ukazatel jako parametr funkce "
                        "ast_list_append\n");
        return;
    }

    // Pokud je seznam prázdný, nastavíme hlavu
    if (*head == NULL) {
        *head = node;
        return;
    }

    // Pokud seznam prázdný není, celý ho projedeme až na konec
    AstNode *current = *head;
    while (current->next != NULL) {
        current = current->next;
    }
    current->next = node;
}

void ast_free(AstNode *root) {
    if (root == NULL) {
        return;
    }

    // Rekurzivně uvolníme všechny potomky
    ast_free(root->left);
    ast_free(root->right);
    ast_free(root->third);
    ast_free(root->next);

    if (root->value != NULL) {
        free(root->value);
    }

    free(root);
}
