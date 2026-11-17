#include "lexer.h"
#include "parser.h"
#include "semantics.h"
#include <stdio.h>

#include "ast.h"
#include <stdio.h>
#include <stdlib.h>

#include "lexer.h"
#include "parser.h"
#include "semantics.h"
#include <stdio.h>

#include "ast.h"
#include <stdlib.h>

// Pomocná funkce pro převod AstType na řetězec
const char *ast_type_to_string(AstType type) {
    switch (type) {
    case AST_PROGRAM:
        return "AST_PROGRAM";
    case AST_FUNC:
        return "AST_FUNC";
    case AST_CALL:
        return "AST_CALL";
    case AST_MAIN_FUNC:
        return "AST_MAIN_FUNC";
    case AST_PARAM:
        return "AST_PARAM";
    case AST_BLOCK:
        return "AST_BLOCK";
    case AST_VAL_DEF:
        return "AST_VAL_DEF";
    case AST_VAR_DEF:
        return "AST_VAR_DEF";
    case AST_ASSIGN:
        return "AST_ASSIGN";
    case AST_RETURN:
        return "AST_RETURN";
    case AST_EXPR_STMT:
        return "AST_EXPR_STMT";
    case AST_INT2DOUBLE:
        return "AST_INT2DOUBLE";
    case AST_IF:
        return "AST_IF";
    case AST_WHILE:
        return "AST_WHILE";
    case AST_INT_LIT:
        return "AST_INT_LIT";
    case AST_DOUBLE_LIT:
        return "AST_DOUBLE_LIT";
    case AST_STRING_LIT:
        return "AST_STRING_LIT";
    case AST_UNIT_LIT:
        return "AST_UNIT_LIT";
    case AST_ID:
        return "AST_ID";
    case AST_UNARY:
        return "AST_UNARY";
    case AST_BINARY:
        return "AST_BINARY";
    default:
        return "UNKNOWN_TYPE";
    }
}

// Pomocná funkce pro převod AstOp na řetězec
const char *ast_op_to_string(AstOp op) {
    switch (op) {
    case OP_NONE:
        return "NONE";
    case OP_ADD:
        return "+";
    case OP_SUB:
        return "-";
    case OP_MUL:
        return "*";
    case OP_DIV:
        return "/";
    case OP_UMINUS:
        return "- (unary)";
    case OP_EQ:
        return "==";
    case OP_NEQ:
        return "!=";
    case OP_LT:
        return "<";
    case OP_GT:
        return ">";
    case OP_LTE:
        return "<=";
    case OP_GTE:
        return ">=";
    default:
        return "?";
    }
}

// Pomocná funkce pro převod DataType na řetězec
const char *datatype_to_string(DataType dt) {
    switch (dt) {
    case TYPE_NONE:
        return "TYPE_NONE";
    case TYPE_UNDEFINED:
        return "TYPE_UNDEFINED";
    case TYPE_ANY:
        return "TYPE_ANY";
    case TYPE_INT:
        return "TYPE_INT";
    case TYPE_DOUBLE:
        return "TYPE_DOUBLE";
    case TYPE_STRING:
        return "TYPE_STRING";
    case TYPE_UNIT:
        return "TYPE_UNIT";
    case TYPE_BOOL:
        return "TYPE_BOOL";
    default:
        return "UNKNOWN_TYPE";
    }
}

/**
 * @brief Rekurzivně vytiskne AST strom
 *
 * @param node Ukazatel na aktuální uzel
 * @param indent Aktuální úroveň odsazení (pro vizuální stromovou strukturu)
 */
void ast_print(AstNode *node, int indent) {
    if (node == NULL) {
        return;
    }

    // Vytiskneme odsazení pro aktuální úroveň
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }

    // Vytiskneme typ uzlu a řádek
    printf("|- %s", ast_type_to_string(node->type));

    // Pokud má uzel hodnotu (jméno proměnné, literál), vypíšeme ji
    if (node->value != NULL) {
        printf(" [value: \"%s\"]", node->value);
    }

    // Vypíšeme operátor (pokud je nastavený a není to čistě výchozí OP_NONE, nebo jej lze vypsat vždy)
    if (node->op != OP_NONE) {
        printf(" [op: %s]", ast_op_to_string(node->op));
    }

    // Vypíšeme datový typ uzlu
    printf(" [type: %s]", datatype_to_string(node->data_type));

    printf(" (line: %d)\n", node->line);

    // Rekurzivní průchod poduzly s větším odsazením
    if (node->left != NULL) {
        for (int i = 0; i <= indent; i++)
            printf("  ");
        printf("L->\n");
        ast_print(node->left, indent + 2);
    }

    if (node->right != NULL) {
        for (int i = 0; i <= indent; i++)
            printf("  ");
        printf("R->\n");
        ast_print(node->right, indent + 2);
    }

    if (node->third != NULL) {
        for (int i = 0; i <= indent; i++)
            printf("  ");
        printf("3rd-> (else)\n");
        ast_print(node->third, indent + 2);
    }

    // Ukazatel 'next' je na stejné úrovni (např. další příkaz v bloku, další parametr)
    if (node->next != NULL) {
        ast_print(node->next, indent);
    }
}

int main() {

    Lexer *lexer = lexer_init();

    AstNode *ast = NULL;

    int result = parse(&ast, lexer);

    lexer_cleanup(&lexer);

    printf("err code: %i\n", result);
    // 2. Vytištění stromu
    printf("--- AST STROM BEFORE SEM ANALYZE---\n");
    ast_print(ast, 0);

    if (result != ERR_OK) {
        return result;
    }

    result = sem_analyze(ast);

    // 2. Vytištění stromu
    printf("--- AST STROM AFTER SEM ANALYZE ---\n");
    ast_print(ast, 0);

    printf("err code: %i\n", result);
    if (result != ERR_OK) {
        return result;
    }

    // 3. Uvolnění paměti
    ast_free(ast);
    printf("Vse OK");

    return 0;
}