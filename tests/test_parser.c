#include "ast.h"
#include "error.h"
#include "lexer.h"
#include "parser.h"
#include "token.h"

#include <stdio.h>

Token get_next_token(Lexer *lexer) {
    if (lexer == NULL || lexer->tokens == NULL || lexer->pos >= lexer->count) {
        Token eof = {.type = TOKEN_EOF, .value = NULL, .line = 0};
        return eof;
    }
    return lexer->tokens[lexer->pos++];
}

static const char *ast_type_name(AstType type) {
    switch (type) {
        case AST_PROGRAM:    return "AST_PROGRAM";
        case AST_FUNC:       return "AST_FUNC";
        case AST_CALL:       return "AST_CALL";
        case AST_MAIN_FUNC:  return "AST_MAIN_FUNC";
        case AST_PARAM:      return "AST_PARAM";
        case AST_BLOCK:      return "AST_BLOCK";
        case AST_VAL_DEF:    return "AST_VAL_DEF";
        case AST_VAR_DEF:    return "AST_VAR_DEF";
        case AST_ASSIGN:     return "AST_ASSIGN";
        case AST_RETURN:     return "AST_RETURN";
        case AST_EXPR_STMT:  return "AST_EXPR_STMT";
        case AST_INT2DOUBLE: return "AST_INT2DOUBLE";
        case AST_IF:         return "AST_IF";
        case AST_WHILE:      return "AST_WHILE";
        case AST_INT_LIT:    return "AST_INT_LIT";
        case AST_DOUBLE_LIT: return "AST_DOUBLE_LIT";
        case AST_STRING_LIT: return "AST_STRING_LIT";
        case AST_UNIT_LIT:   return "AST_UNIT_LIT";
        case AST_ID:         return "AST_ID";
        case AST_UNARY:      return "AST_UNARY";
        case AST_BINARY:     return "AST_BINARY";
        default:             return "AST_UNKNOWN";
    }
}

static const char *ast_op_name(AstOp op) {
    switch (op) {
        case OP_ADD:    return "+";
        case OP_SUB:    return "-";
        case OP_MUL:    return "*";
        case OP_DIV:    return "/";
        case OP_UMINUS: return "u-";
        case OP_EQ:     return "==";
        case OP_NEQ:    return "!=";
        case OP_LT:     return "<";
        case OP_GT:     return ">";
        case OP_LTE:    return "<=";
        case OP_GTE:    return ">=";
        default:        return "";
    }
}

static const char *data_type_name(DataType dt) {
    switch (dt) {
        case TYPE_INT:    return "Int";
        case TYPE_DOUBLE: return "Double";
        case TYPE_STRING: return "String";
        case TYPE_UNIT:   return "Unit";
        case TYPE_BOOL:   return "Bool";
        case TYPE_ANY:    return "Any";
        default:          return "";
    }
}

static void print_indent(int depth) {
    for (int i = 0; i < depth; i++) {
        printf("  ");
    }
}

static void print_ast(const AstNode *node, int depth, const char *branch) {
    if (node == NULL) {
        return;
    }

    print_indent(depth);
    printf("[%s] %s (line %d)", branch, ast_type_name(node->type), node->line);

    if (node->value != NULL) {
        printf(" value=\"%s\"", node->value);
    }
    if (node->op != OP_NONE) {
        printf(" op=\"%s\"", ast_op_name(node->op));
    }
    if (node->data_type != TYPE_NONE) {
        printf(" type=%s", data_type_name(node->data_type));
    }
    printf("\n");

    print_ast(node->left, depth + 1, "left");
    print_ast(node->right, depth + 1, "right");
    print_ast(node->third, depth + 1, "third");
    print_ast(node->next, depth, "next");
}

int main(void) {
    /* Simulace programu:
     * import ifj26.*
     *
     * def add(a: Int, b: Int): Int = a + b * 2
     *
     * @main
     * def main() =
     *     var x: Int = add(3, 4)
     *     if x > 5 then
     *         x = x - 1
     *     else
     *         return
     */
    Token tokens[] = {
        {TOKEN_IMPORT, "import", 1}, {TOKEN_IDENTIFIER, "ifj26", 1}, {TOKEN_DOT, ".", 1}, {TOKEN_MUL, "*", 1}, {TOKEN_EOL, NULL, 1},

        {TOKEN_DEF, "def", 3}, {TOKEN_IDENTIFIER, "add", 3}, {TOKEN_LBRACKET, "(", 3},
        {TOKEN_IDENTIFIER, "a", 3}, {TOKEN_COLON, ":", 3}, {TOKEN_INT, "Int", 3}, {TOKEN_COMMA, ",", 3},
        {TOKEN_IDENTIFIER, "b", 3}, {TOKEN_COLON, ":", 3}, {TOKEN_INT, "Int", 3},
        {TOKEN_RBRACKET, ")", 3}, {TOKEN_COLON, ":", 3}, {TOKEN_INT, "Int", 3}, {TOKEN_ASSIGN, "=", 3},
        {TOKEN_IDENTIFIER, "a", 3}, {TOKEN_ADD, "+", 3}, {TOKEN_IDENTIFIER, "b", 3}, {TOKEN_MUL, "*", 3}, {TOKEN_INT_LITERAL, "2", 3},
        {TOKEN_EOL, NULL, 3},

        {TOKEN_MAIN, "@main", 5}, {TOKEN_EOL, NULL, 5},
        {TOKEN_DEF, "def", 6}, {TOKEN_IDENTIFIER, "main", 6}, {TOKEN_LBRACKET, "(", 6}, {TOKEN_RBRACKET, ")", 6}, {TOKEN_ASSIGN, "=", 6}, {TOKEN_EOL, NULL, 6},
        {TOKEN_INDENT, NULL, 7},
            {TOKEN_VAR, "var", 7}, {TOKEN_IDENTIFIER, "x", 7}, {TOKEN_COLON, ":", 7}, {TOKEN_INT, "Int", 7}, {TOKEN_ASSIGN, "=", 7},
            {TOKEN_IDENTIFIER, "add", 7}, {TOKEN_LBRACKET, "(", 7}, {TOKEN_INT_LITERAL, "3", 7}, {TOKEN_COMMA, ",", 7}, {TOKEN_INT_LITERAL, "4", 7}, {TOKEN_RBRACKET, ")", 7},
            {TOKEN_EOL, NULL, 7},

            {TOKEN_IF, "if", 8}, {TOKEN_IDENTIFIER, "x", 8}, {TOKEN_GT, ">", 8}, {TOKEN_INT_LITERAL, "5", 8}, {TOKEN_THEN, "then", 8}, {TOKEN_EOL, NULL, 8},
            {TOKEN_INDENT, NULL, 9},
                {TOKEN_IDENTIFIER, "x", 9}, {TOKEN_ASSIGN, "=", 9}, {TOKEN_IDENTIFIER, "x", 9}, {TOKEN_SUB, "-", 9}, {TOKEN_INT_LITERAL, "1", 9}, {TOKEN_EOL, NULL, 9},
            {TOKEN_DEDENT, NULL, 10},
            {TOKEN_ELSE, "else", 10}, {TOKEN_EOL, NULL, 10},
            {TOKEN_INDENT, NULL, 11},
                {TOKEN_RETURN, "return", 11}, {TOKEN_EOL, NULL, 11},
            {TOKEN_DEDENT, NULL, 12},
        {TOKEN_DEDENT, NULL, 12},

        {TOKEN_EOF, NULL, 12}
    };

    Lexer lexer = {
        .tokens = tokens,
        .count = sizeof(tokens) / sizeof(tokens[0]),
        .pos = 0
    };

    AstNode *ast = NULL;
    ErrorCode err = parse(&ast, &lexer);

    if (err != ERR_OK) {
        fprintf(stderr, "Chyba parsovani: %d\n", err);
        return err;
    }

    printf("=== VYGENEROVANY AST STROM ===\n");
    print_ast(ast, 0, "root");

    ast_free(ast);
    return 0;
}