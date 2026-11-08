#include "parser.h"
#include "token.h"
#include "expression_parser.h"
#include "error.h"

#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>



static Token current_token;

// Prototypy privátních funkcí parseru
static int parse_program(void);
static int parse_prolog(void);
static int parse_function_list(void);
static int parse_function_definition(void);
static int parse_function_next(void);
static int parse_main_optional(void);
static int parse_parameters_optional(void);
static int parse_return_type_optional(void);
static int parse_body(void);
static int parse_parameter_type(void);
static int parse_parameter(void);
static int parse_parameter_next(void);
static int parse_block(void);
static int parse_statement_list(void);
static int parse_statement(void);
static int parse_statement_next(void);
static int parse_variable_definition(void);
static int parse_variable_type(void);
static int parse_assignment(void);
static int parse_return_from_function(void);
static int parse_if_statement(void);
static int parse_while_statement(void);

// Hlavní vstupní bod parseru
int parse(void) {
    current_token = get_next_token();
    return parse_program();
}

/**
 * Počáteční pravidlo gramatiky: <PROGRAM> -> <PROLOG> <FUNCTION_LIST>
 */
static int parse_program() {
    int res = parse_prolog();
    if (res != 0) {
        return res;
    }

    res = parse_function_list();
    if (res != 0) {
        return res;
    }

    // Po skončení všech funkcí musíme stát na konci souboru
    if (current_token.type != TOKEN_EOF) {
        return ERR_SYNTAX;
    }

    return ERR_OK;
}

/**
 * Kontrola importu na začátku programu
 */
static int parse_prolog() {

    if (current_token.type != TOKEN_IMPORT) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_DOT) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_MUL) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Přeskočení EOL za importem
    if (current_token.type == TOKEN_EOL) {
        current_token = get_next_token();
    }

    return ERR_OK;
}

/**
 * Zpracování seznamu definicí funkcí
 */
static int parse_function_list() {

    int res = parse_function_definition();
    if (res != 0) {
        return res;
    }

    res = parse_function_next();
    if (res != 0) {
        return res;
    }

    return ERR_OK;
}

/**
 * Definice jedné funkce: @main def function(parameters): return_type = <BODY>
 */
static int parse_function_definition() {
    int res = parse_main_optional();
    if (res != 0) {
        return ERR_SYNTAX;
    }

    // Kontrola klíčového slova "def"
    if (current_token.type != TOKEN_DEF) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Kontrola názvu funkce
    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Kontrola závorky
    if (current_token.type != TOKEN_LBRACKET) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // zpracování parametrů
    res = parse_parameters_optional();
    if (res != 0) {
        return ERR_SYNTAX;
    }

    // Kontrola závorky
    if (current_token.type != TOKEN_RBRACKET) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Zpracování návratového typu
    res = parse_return_type_optional();
    if (res != 0) {
        return ERR_SYNTAX;
    }

    // Kontrola "="
    if (current_token.type != TOKEN_ASSIGN) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Zpracování těla funkce
    return parse_body();
}

/**
 * Rekurzivní zpracování všech funkcí v seznamu
 */
static int parse_function_next() {
    // Pokračuji pokud je další token "def" nebo "@main"
    if (current_token.type == TOKEN_DEF || current_token.type == TOKEN_MAIN) {
        int res = parse_function_definition();
        if (res != 0) {
            return res;
        }

        return parse_function_next();
    }

    // Žádné další funkce
    return ERR_OK;
}

/**
 * Kontrola volitelného tokenu @main před funkcí
 */
static int parse_main_optional() {
    //@main EOL | @main | ε
    if (current_token.type == TOKEN_MAIN) {
        current_token = get_next_token();

        if (current_token.type == TOKEN_EOL) {
            current_token = get_next_token();
        }
    }
    // Pokud tam @main nebyl, uplatní se pravidlo ε
    // V obou případech vracíme 0
    return ERR_OK;
}

/**
 * Volitelný návratový typ funkce
 */
static int parse_return_type_optional() {
    // kontrola ":" před typem
    if (current_token.type == TOKEN_COLON) {
        current_token = get_next_token();

        int res = parse_parameter_type();
        if (res != 0) {
            return res;
        }
    }

    // Funkce je bez návratového typu
    return ERR_OK;
}

/**
 * Volitelné parametry funkce
 */
static int parse_parameters_optional() {
    // kontrola zda se nachazi alespoň jeden parametr

    if (current_token.type == TOKEN_IDENTIFIER) {

        int res = parse_parameter();
        if (res != 0) {
            return res;
        }

        res = parse_parameter_next();
        if (res != 0) {
            return res;
        }
    }

    // Funkce je bez parametrů
    return ERR_OK;
}

/**
 * Rekurentní zpracování všech parametrů funkce
 */
static int parse_parameter_next() {
    // Kontrola ","
    if (current_token.type == TOKEN_COMMA) {
        current_token = get_next_token();
        int res = parse_parameter();
        if (res != 0) {
            return res;
        }

        return parse_parameter_next();
    }

    // Konec parametrů
    return ERR_OK;
}

/**
 * Zpracování jednotlivích parametrů funkce: IDENTIFIER:TYPE
 */
static int parse_parameter() {
    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_COLON) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    int res = parse_parameter_type();
    if (res != 0) {
        return res;
    }
    return ERR_OK;
}

/**
 * Zpracování těla funkce
 */
static int parse_body() {

    if (current_token.type == TOKEN_EOL) {
        current_token = get_next_token();
        return parse_block();
    }

    // jednořádkové tělo s výrazem
    AstNode *expr_node = NULL;
    return parse_expression(&current_token, &expr_node);
}

/**
 * zpracování bloku příkazů
 */
static int parse_block() {

    int res = parse_statement_list();
    if (res != 0) {
        return res;
    }

    return ERR_OK;
}

/**
 * Zpracování seznamu příkazů v bloku
 */
static int parse_statement_list() {
    int res = parse_statement();
    if (res != 0) {
        return res;
    }

    res = parse_statement_next();
    if (res != 0) {
        return res;
    }

    return ERR_OK;
}

/**
 * rekurentní zpracování všech příkazů v seznamu
 */
static int parse_statement_next() {
    // Příkazy mohou být odděleny buď EOL, nebo středníkem
    if (current_token.type == TOKEN_EOL ||
        current_token.type == TOKEN_SEMICOLON) {
        current_token = get_next_token();

        int res = parse_statement();
        if (res != 0) {
            return res;
        }

        return parse_statement_next();
    }

    // Konec příkazů
    return ERR_OK;
}

/**
 * Rozhodnutí o typu příkazu
 */
static int parse_statement() {
    switch (current_token.type) {
    case TOKEN_VAL:
    case TOKEN_VAR:
        return parse_variable_definition();

    case TOKEN_IF:
        return parse_if_statement();

    case TOKEN_WHILE:
        return parse_while_statement();

    case TOKEN_RETURN:
        return parse_return_from_function();

    case TOKEN_IDENTIFIER:
        if (peek_next_token().type == TOKEN_ASSIGN) {
            return parse_assignment();
        }
        AstNode *expr_node = NULL;
        return parse_expression(&current_token, &expr_node);

    case TOKEN_INT_LITERAL:
    case TOKEN_DOUBLE_LITERAL:
    case TOKEN_STRING_LITERAL:
    case TOKEN_LBRACKET:
        return parse_expression(&current_token, &expr_node);

    // Tyto tokeny znamenají konec bloku nebo funkce
    case TOKEN_ELSE:
    case TOKEN_EOF:
    case TOKEN_DEF:
    case TOKEN_MAIN:
        return ERR_OK;

    default:
        return ERR_SYNTAX;
    }
}

/**
 * zpracování definice proměnné: var|var IDENTIFIER = expression
 */
static int parse_variable_definition() {
    // Proměnná musí začínat "val" nebo "var"
    if (current_token.type != TOKEN_VAL && current_token.type != TOKEN_VAR) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    int res = parse_variable_type();
    if (res != 0) {
        return res;
    }

    if (current_token.type != TOKEN_ASSIGN) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    AstNode *expr_node = NULL;
    return parse_expression(&current_token, &expr_node);
}

/**
 * Volitelný typ proměnné
 */
static int parse_variable_type() {
    // Kontrola ":"
    if (current_token.type == TOKEN_COLON) {
        current_token = get_next_token();
        return parse_parameter_type();
    }

    // Proměnná nemá typ
    return ERR_OK;
}

/**
 * Kontrola datového typu
 */
static int parse_parameter_type() {
    if (current_token.type == TOKEN_INT || current_token.type == TOKEN_DOUBLE ||
        current_token.type == TOKEN_STRING ||
        current_token.type == TOKEN_UNIT) {

        current_token = get_next_token();
        return ERR_OK;
    }

    return ERR_SYNTAX; // Neplatný datový typ
}

/**
 * Kontrola přiřazení do proměnné: IDENTIFIER = expression
 */
static int parse_assignment() {

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_ASSIGN) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    AstNode *expr_node = NULL;
    return parse_expression(&current_token, &expr_node);
}

/**
 * Zpracování návratu z funkce
 */
static int parse_return_from_function() {

    if (current_token.type != TOKEN_RETURN) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    // Pokud za return ihned následuje konec příkazu (EOL, středník), jde o
    // samostatný return
    if (current_token.type == TOKEN_EOL ||
        current_token.type == TOKEN_SEMICOLON) {
        return ERR_OK;
    }

    // Jinak za return následuje výraz
    AstNode *expr_node = NULL;
    int res = parse_expression(&current_token, &expr_node);
    if (res != 0) {
        return res;
    }

    return ERR_OK;
}

/**
 * Zpracování podmíněného příkazu: if expression then EOL <block> EOL else EOL
 * <block>
 */
static int parse_if_statement() {

    if (current_token.type != TOKEN_IF) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    AstNode *expr_node = NULL;
    int res = parse_expression(&current_token, &expr_node);
    if (res != 0) {
        return res;
    }

    if (current_token.type != TOKEN_THEN) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_EOL) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    res = parse_block();
    if (res != 0) {
        return res;
    }

    // Pokud po bloku stojíme na EOL, přeskočíme ho
    if (current_token.type == TOKEN_EOL) {
        current_token = get_next_token();
    }

    if (current_token.type != TOKEN_ELSE) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_EOL) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    return parse_block();
}

/**
 * Zpracování cyklusu: while expression do EOL <block>
 */
static int parse_while_statement() {

    if (current_token.type != TOKEN_WHILE) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    AstNode *expr_node = NULL;
    int res = parse_expression(&current_token, &expr_node);
    if (res != 0) {
        return res;
    }

    if (current_token.type != TOKEN_DO) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    if (current_token.type != TOKEN_EOL) {
        return ERR_SYNTAX;
    }
    current_token = get_next_token();

    res = parse_block();
    if (res != 0) {
        return res;
    }
    return ERR_OK;
}
