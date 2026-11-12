#include <stdio.h>
#include <stddef.h>
#include "../src/parser.h"
#include "../src/token.h"
#include "../src/ast.h"

#include <stdbool.h>

// Převod AstType na čitelný název (doplň podle začátku tvého enum AstType v ast.h)
static const char *ast_type_to_str(AstType type) {
    switch (type) {
        case 0:  return "PROGRAM";
        case 1:  return "FUNC_DEF";
        case 2:  return "FUNC_CALL"; // uprav podle ast.h
        case 3:  return "MAIN_DEF";
        case 4:  return "PARAM";
        case 5:  return "BLOCK";
        // Tyto už odpovídají přesně tvému ast.h:
        case AST_ASSIGN:     return "ASSIGN";
        case AST_RETURN:     return "RETURN";
        case AST_EXPR_STMT:  return "EXPR_STMT";
        case AST_INT2DOUBLE: return "INT2DOUBLE";
        case AST_IF:         return "IF";
        case AST_WHILE:      return "WHILE";
        case AST_INT_LIT:    return "INT_LIT";
        case AST_DOUBLE_LIT: return "DOUBLE_LIT";
        case AST_STRING_LIT: return "STRING_LIT";
        case AST_UNIT_LIT:   return "UNIT_LIT";
        case AST_ID:         return "ID";
        case AST_UNARY:      return "UNARY";
        case AST_BINARY:     return "BINARY";
        case AST_VAR_DEF:    return "VAR_DEF";
        case AST_VAL_DEF:    return "VAL_DEF";
        default:             return "UNKNOWN";
    }
}

// Převod operátoru na čitelný symbol
static const char *ast_op_to_str(AstOp op) {
    switch (op) {
        case OP_ADD:    return "+";
        case OP_SUB:    return "-";
        case OP_MUL:    return "*";
        case OP_DIV:    return "/";
        case OP_EQ:     return "==";
        case OP_NEQ:    return "!=";
        case OP_LT:     return "<";
        case OP_GT:     return ">";
        case OP_LTE:    return "<=";
        case OP_GTE:    return ">=";
        case OP_UMINUS: return "u-";
        default:        return NULL;
    }
}

// Rekurzivní vykreslení stromu s větvemi
static void print_ast_pretty_rec(AstNode *node, const char *prefix, bool is_last, const char *edge_label) {
    if (node == NULL) return;

    // 1. Vykreslíme větev a popisek hrany (např. [L], [R], [ELSE], [NEXT])
    printf("%s", prefix);
    printf("%s", is_last ? "`-- " : "|-- ");
    if (edge_label != NULL) {
        printf("[%s] ", edge_label);
    }

    // 2. Vypíšeme název uzlu, operátor (pokud má) a hodnotu (pokud má)
    printf("%s", ast_type_to_str(node->type));
    
    const char *op_str = ast_op_to_str(node->op);
    if (op_str != NULL) {
        printf(" (%s)", op_str);
    }
    if (node->value != NULL) {
        printf(" : '%s'", node->value);
    }
    printf("\n");

    // 3. Připravíme odsazení pro potomky (svislá čára pokud uzel není poslední)
    char next_prefix[512];
    snprintf(next_prefix, sizeof(next_prefix), "%s%s", prefix, is_last ? "    " : "|   ");

    // 4. Posbíráme všechny existující potomky, abychom poznali, který je poslední (kvůli └──)
    AstNode *children[4];
    const char *labels[4];
    int count = 0;

    if (node->left != NULL) {
        children[count] = node->left;
        labels[count] = "L";
        count++;
    }
    if (node->right != NULL) {
        children[count] = node->right;
        labels[count] = "R";
        count++;
    }
    if (node->third != NULL) {
        children[count] = node->third;
        labels[count] = "ELSE";
        count++;
    }
    if (node->next != NULL) {
        children[count] = node->next;
        labels[count] = "NEXT";
        count++;
    }

    // 5. Rekurzivně vykreslíme všechny potomky
    for (int i = 0; i < count; i++) {
        print_ast_pretty_rec(children[i], next_prefix, (i == count - 1), labels[i]);
    }
}

// Pomocná rekurzivní funkce pro vytištění AST
void print_ast_pretty(AstNode *root) {
    if (root == NULL) {
        printf("(prázdný AST strom)\n");
        return;
    }
    printf("%s\n", ast_type_to_str(root->type));
    
    // Kořen může mít left (seznam funkcí) nebo next
    if (root->left != NULL) {
        print_ast_pretty_rec(root->left, "", root->next == NULL, "L");
    }
    if (root->next != NULL) {
        print_ast_pretty_rec(root->next, "", true, "NEXT");
    }
}



// Mock scanneru pro automatické testy parseru
Token test_tokens[] = {
    // 1. Povinný prolog: import ifj26.*
    {.type = TOKEN_IMPORT, .value = NULL, .line = 1},
    {.type = TOKEN_IDENTIFIER, .value = "ifj26", .line = 1},
    {.type = TOKEN_DOT, .value = NULL, .line = 1},
    {.type = TOKEN_MUL, .value = NULL, .line = 1},
    {.type = TOKEN_EOL, .value = NULL, .line = 1},

    // 2. Jednořádková funkce s odvozeným návratovým typem a více parametry:
    // def calc(a: Int, b: Double) = -a + b * (2.5 - 1)
    {.type = TOKEN_DEF, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "calc", .line = 3},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 3},
    {.type = TOKEN_COLON, .value = NULL, .line = 3},
    {.type = TOKEN_INT, .value = NULL, .line = 3},
    {.type = TOKEN_COMMA, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "b", .line = 3},
    {.type = TOKEN_COLON, .value = NULL, .line = 3},
    {.type = TOKEN_DOUBLE, .value = NULL, .line = 3},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 3},
    {.type = TOKEN_SUB, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "a", .line = 3},
    {.type = TOKEN_ADD, .value = NULL, .line = 3},
    {.type = TOKEN_IDENTIFIER, .value = "b", .line = 3},
    {.type = TOKEN_MUL, .value = NULL, .line = 3},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_DOUBLE_LITERAL, .value = "2.5", .line = 3},
    {.type = TOKEN_SUB, .value = NULL, .line = 3},
    {.type = TOKEN_INT_LITERAL, .value = "1", .line = 3},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 3},
    {.type = TOKEN_EOL, .value = NULL, .line = 3},

    // 3. Víceřádková funkce s explicitním návratovým typem, if-else, while a return:
    // def check(s: String, limit: Int): Unit =
    {.type = TOKEN_DEF, .value = NULL, .line = 5},
    {.type = TOKEN_IDENTIFIER, .value = "check", .line = 5},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 5},
    {.type = TOKEN_IDENTIFIER, .value = "s", .line = 5},
    {.type = TOKEN_COLON, .value = NULL, .line = 5},
    {.type = TOKEN_STRING, .value = NULL, .line = 5},
    {.type = TOKEN_COMMA, .value = NULL, .line = 5},
    {.type = TOKEN_IDENTIFIER, .value = "limit", .line = 5},
    {.type = TOKEN_COLON, .value = NULL, .line = 5},
    {.type = TOKEN_INT, .value = NULL, .line = 5},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 5},
    {.type = TOKEN_COLON, .value = NULL, .line = 5},
    {.type = TOKEN_UNIT, .value = NULL, .line = 5},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 5},
    {.type = TOKEN_EOL, .value = NULL, .line = 5},

    // Tělo funkce check (INDENT)
    {.type = TOKEN_INDENT, .value = NULL, .line = 6},
    // var i: Int = -5; var msg = "start" (dva příkazy oddělené středníkem na jednom řádku)
    {.type = TOKEN_VAR, .value = NULL, .line = 6},
    {.type = TOKEN_IDENTIFIER, .value = "i", .line = 6},
    {.type = TOKEN_COLON, .value = NULL, .line = 6},
    {.type = TOKEN_INT, .value = NULL, .line = 6},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 6},
    {.type = TOKEN_SUB, .value = NULL, .line = 6},
    {.type = TOKEN_INT_LITERAL, .value = "5", .line = 6},
    {.type = TOKEN_SEMICOLON, .value = NULL, .line = 6},
    {.type = TOKEN_VAR, .value = NULL, .line = 6},
    {.type = TOKEN_IDENTIFIER, .value = "msg", .line = 6},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 6},
    {.type = TOKEN_STRING_LITERAL, .value = "start", .line = 6},
    {.type = TOKEN_EOL, .value = NULL, .line = 6},

    // while i <= limit do
    {.type = TOKEN_WHILE, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "i", .line = 7},
    {.type = TOKEN_LTE, .value = NULL, .line = 7},
    {.type = TOKEN_IDENTIFIER, .value = "limit", .line = 7},
    {.type = TOKEN_DO, .value = NULL, .line = 7},
    {.type = TOKEN_EOL, .value = NULL, .line = 7},

    // Tělo while (INDENT)
    {.type = TOKEN_INDENT, .value = NULL, .line = 8},
    // if i == 0 then
    {.type = TOKEN_IF, .value = NULL, .line = 8},
    {.type = TOKEN_IDENTIFIER, .value = "i", .line = 8},
    {.type = TOKEN_EQ, .value = NULL, .line = 8},
    {.type = TOKEN_INT_LITERAL, .value = "0", .line = 8},
    {.type = TOKEN_THEN, .value = NULL, .line = 8},
    {.type = TOKEN_EOL, .value = NULL, .line = 8},

    // Tělo then (INDENT): return
    {.type = TOKEN_INDENT, .value = NULL, .line = 9},
    {.type = TOKEN_RETURN, .value = NULL, .line = 9},
    {.type = TOKEN_EOL, .value = NULL, .line = 9},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 10},

    // else
    {.type = TOKEN_ELSE, .value = NULL, .line = 10},
    {.type = TOKEN_EOL, .value = NULL, .line = 10},

    // Tělo else (INDENT): print(s)
    {.type = TOKEN_INDENT, .value = NULL, .line = 11},
    {.type = TOKEN_IDENTIFIER, .value = "print", .line = 11},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 11},
    {.type = TOKEN_IDENTIFIER, .value = "s", .line = 11},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 11},
    {.type = TOKEN_EOL, .value = NULL, .line = 11},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 12},

    // i = i + 1 (stále uvnitř while)
    {.type = TOKEN_IDENTIFIER, .value = "i", .line = 12},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 12},
    {.type = TOKEN_IDENTIFIER, .value = "i", .line = 12},
    {.type = TOKEN_ADD, .value = NULL, .line = 12},
    {.type = TOKEN_INT_LITERAL, .value = "1", .line = 12},
    {.type = TOKEN_EOL, .value = NULL, .line = 12},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 13},

    // Samostatný výraz jako poslední příkaz bloku: ()
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 13},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 13},
    {.type = TOKEN_EOL, .value = NULL, .line = 13},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 14},

    // 4. Funkce s návratovým výrazem přes return:
    // def neg(x: Int): Int =
    {.type = TOKEN_DEF, .value = NULL, .line = 15},
    {.type = TOKEN_IDENTIFIER, .value = "neg", .line = 15},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 15},
    {.type = TOKEN_IDENTIFIER, .value = "x", .line = 15},
    {.type = TOKEN_COLON, .value = NULL, .line = 15},
    {.type = TOKEN_INT, .value = NULL, .line = 15},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 15},
    {.type = TOKEN_COLON, .value = NULL, .line = 15},
    {.type = TOKEN_INT, .value = NULL, .line = 15},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 15},
    {.type = TOKEN_EOL, .value = NULL, .line = 15},
    {.type = TOKEN_INDENT, .value = NULL, .line = 16},
    // return -x / 2
    {.type = TOKEN_RETURN, .value = NULL, .line = 16},
    {.type = TOKEN_SUB, .value = NULL, .line = 16},
    {.type = TOKEN_IDENTIFIER, .value = "x", .line = 16},
    {.type = TOKEN_DIV, .value = NULL, .line = 16},
    {.type = TOKEN_INT_LITERAL, .value = "2", .line = 16},
    {.type = TOKEN_EOL, .value = NULL, .line = 16},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 17},

    // 5. Vstupní funkce @main (anotace na samostatném řádku před def):
    // @main
    // def runMain(): Unit =
    {.type = TOKEN_MAIN, .value = NULL, .line = 18},
    {.type = TOKEN_EOL, .value = NULL, .line = 18},
    {.type = TOKEN_DEF, .value = NULL, .line = 19},
    {.type = TOKEN_IDENTIFIER, .value = "runMain", .line = 19},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 19},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 19},
    {.type = TOKEN_COLON, .value = NULL, .line = 19},
    {.type = TOKEN_UNIT, .value = NULL, .line = 19},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 19},
    {.type = TOKEN_EOL, .value = NULL, .line = 19},

    // Tělo runMain (INDENT)
    {.type = TOKEN_INDENT, .value = NULL, .line = 20},
    // val u: Unit = ()
    {.type = TOKEN_VAL, .value = NULL, .line = 20},
    {.type = TOKEN_IDENTIFIER, .value = "u", .line = 20},
    {.type = TOKEN_COLON, .value = NULL, .line = 20},
    {.type = TOKEN_UNIT, .value = NULL, .line = 20},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 20},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 20},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 20},
    {.type = TOKEN_EOL, .value = NULL, .line = 20},

    // val res = calc(10, 3.14,)
    {.type = TOKEN_VAL, .value = NULL, .line = 21},
    {.type = TOKEN_IDENTIFIER, .value = "res", .line = 21},
    {.type = TOKEN_ASSIGN, .value = NULL, .line = 21},
    {.type = TOKEN_IDENTIFIER, .value = "calc", .line = 21},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 21},
    {.type = TOKEN_INT_LITERAL, .value = "10", .line = 21},
    {.type = TOKEN_COMMA, .value = NULL, .line = 21},
    {.type = TOKEN_DOUBLE_LITERAL, .value = "3.14", .line = 21},
    {.type = TOKEN_COMMA, .value = NULL, .line = 21},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 21},
    {.type = TOKEN_EOL, .value = NULL, .line = 21},

    // check("ok", 5)
    {.type = TOKEN_IDENTIFIER, .value = "check", .line = 22},
    {.type = TOKEN_LBRACKET, .value = NULL, .line = 22},
    {.type = TOKEN_STRING_LITERAL, .value = "ok", .line = 22},
    {.type = TOKEN_COMMA, .value = NULL, .line = 22},
    {.type = TOKEN_INT_LITERAL, .value = "5", .line = 22},
    {.type = TOKEN_RBRACKET, .value = NULL, .line = 22},
    {.type = TOKEN_EOL, .value = NULL, .line = 22},
    {.type = TOKEN_DEDENT, .value = NULL, .line = 23},

    // Konec souboru
    {.type = TOKEN_EOF, .value = NULL, .line = 23}
};


static size_t token_index = 0;

Token get_next_token(void) {
    return test_tokens[token_index++];
}



int main(void) {

    AstNode *ast = NULL;
    int res = parse(&ast);

    if (res == 0 && ast != NULL) {
        printf("\n--- Vygenerovany AST strom ---\n");
        print_ast_pretty(ast);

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