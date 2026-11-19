/**
 * @file parser.c
 *
 * @brief Implementace syntaktického analyzátoru metodou rekurzivního sestupu a tvorba AST
 * @author Ondřej Švorčík (xsvorco00)
 */

#define _POSIX_C_SOURCE 200809L // kvůli používání strdup

#include "parser.h"
#include "error.h"
#include "expression_parser.h"
#include "lexer.h"
#include "token.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Lexer *current_lexer = NULL;

// Globální proměnná pro uchování aktuálně zpracovávaného tokenu
static Token current_token;

// Globální proměnná pro uložení nahlédnutého tokenu
static Token lookahead_token;
static bool is_token_peeked = false;

// Globální proměnná pro uložení chyby ze scanneru
static ErrorCode lexer_error;

// Prototypy privátních funkcí parseru

static ErrorCode parse_program(AstNode **out_ast);
static ErrorCode parse_prolog(void);
static ErrorCode parse_function_list(AstNode **out_list);
static ErrorCode parse_function_definition(AstNode **out_node);
static ErrorCode parse_function_next(AstNode **out_list);
static void parse_main_optional(void);
static ErrorCode parse_parameters_optional(AstNode **out_list);
static ErrorCode parse_return_type_optional(AstNode *func_node);
static ErrorCode parse_body(AstNode **out_node);
static ErrorCode parse_parameter_type(DataType *out_type);
static ErrorCode parse_parameter(AstNode **out_node);
static ErrorCode parse_parameter_next(AstNode **out_list);
static ErrorCode parse_block(AstNode **out_node);
static ErrorCode parse_statement_list(AstNode **out_list);
static ErrorCode parse_statement(AstNode **out_node);
static ErrorCode parse_statement_next(AstNode **out_list);
static ErrorCode parse_variable_definition(AstNode **out_node);
static ErrorCode parse_variable_type(DataType *out_type);
static ErrorCode parse_assignment(AstNode **out_node);
static ErrorCode parse_return_from_function(AstNode **out_node);
static ErrorCode parse_if_statement(AstNode **out_node);
static ErrorCode parse_while_statement(AstNode **out_node);
static ErrorCode parse_function_call(AstNode **out_node);
static ErrorCode parse_expression_or_call(AstNode **out_node);

Token parse_get_next_token(void);
static Token peek_next_token(void);

// Hlavní vstupní funkce parseru
ErrorCode parse(AstNode **out_ast, Lexer *lexer) {

    // Nastavení globálních promněnných
    lexer_error = ERR_OK;
    is_token_peeked = false;
    current_lexer = lexer;
    current_token.value = NULL;
    lookahead_token.value = NULL;

    current_token = parse_get_next_token();

    ErrorCode res = parse_program(out_ast);

    // Nastala chyba
    if (res != ERR_OK) {

        // Chyba z lexeru
        if (lexer_error != ERR_OK) {

            fprintf(stderr, "Lexikalni chyba na radku %d (token type: %d)\n", current_token.line, current_token.type);
            res = lexer_error;
        } else {
            fprintf(stderr, "Syntakticka chyba (kod %d) na radku %d u tokenu typu %d\n", res, current_token.line, current_token.type);
        }
    }

    // úklid hodnot tokenů
    free(current_token.value);
    current_token.value = NULL;

    if (is_token_peeked) {
        free(lookahead_token.value);
        lookahead_token.value = NULL;
        is_token_peeked = false;
    }

    return res;
}

/**
 * @brief Zpracuje počáteční pravidlo gramatiky: <PROGRAM> -> <PROLOG> <FUNCTION_LIST>, vytvoří kořenový uzel
 * AST_PROGRAM
 * @param out_ast Výstupní ukazatel na kořenový uzel celého programu (left: seznam funkcí)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_program(AstNode **out_ast) {
    // Program musí začínat prologem
    ErrorCode res = parse_prolog();

    if (res != ERR_OK) {
        return res;
    }

    // Vytvoříme hlavní uzel celého programu
    AstNode *program_node = ast_new(AST_PROGRAM, current_token.line);
    if (program_node == NULL) {
        return ERR_INTERNAL;
    }

    // Načteme seznam funkcí a dáme ho do prog_node->left
    res = parse_function_list(&(program_node->left));
    if (res != ERR_OK) {
        ast_free(program_node);
        return res;
    }

    // Po skončení všech funkcí musíme stát na konci souboru
    if (current_token.type != TOKEN_EOF) {
        ast_free(program_node);

        return ERR_SYNTAX;
    }

    // Předáme vytvořený uzel ven
    *out_ast = program_node;
    return ERR_OK;
}

/**
 * @brief Zkontroluje povinný prolog programu (import ifj26.*)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_prolog(void) {

    if (current_token.type != TOKEN_IMPORT) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    if (current_token.value == NULL || strcmp(current_token.value, "ifj26") != 0) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_DOT) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_MUL) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    // Přeskočení EOL za importem
    if (current_token.type == TOKEN_EOL) {
        current_token = parse_get_next_token();
    }

    return ERR_OK;
}

/**
 * @brief Zpracuje seznam definic funkcí programu: <FUNCTION_LIST> -> <FUNCTION_DEF> <FUNCTION_NEXT>
 * @param out_list Výstupní ukazatel na první uzel seznamu funkcí propojené přes next
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_function_list(AstNode **out_list) {

    // Pokud nenásleduje definice funkce ani @main, seznam funkcí je prázdný (ε)
    if (current_token.type != TOKEN_DEF && current_token.type != TOKEN_MAIN) {
        *out_list = NULL;
        return ERR_OK;
    }

    AstNode *function_node = NULL;

    // Získáme uzel pro první funkci
    ErrorCode res = parse_function_definition(&function_node);
    if (res != ERR_OK) {
        return res;
    }

    // Nastavím první funkci jako začátek seznamu (prog_node->left)
    *out_list = function_node;

    // Rekurzivní načtení dalších funkcí a připojení na první funkci přes next
    res = parse_function_next(out_list);
    if (res != ERR_OK) {
        return res;
    }

    return ERR_OK;
}

/**
 * @brief Zpracuje definici jedné funkce: [@main] def id(<PARAMETERS_OPTIONAL>)[<RETURN_TYPE_OPTIONAL>] = <BODY>
 * Vytvoří uzel AST_FUNC nebo AST_MAIN_FUNC
 * @param out_node Výstupní ukazatel na vytvořený uzel funkce (left: parametry, right: tělo funkce)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_function_definition(AstNode **out_node) {
    bool is_main = false;
    int line = current_token.line;

    // Volitelný main
    if (current_token.type == TOKEN_MAIN) {
        is_main = true;
    }
    parse_main_optional();

    // Kontrola klíčového slova "def"
    if (current_token.type != TOKEN_DEF) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    // Kontrola názvu funkce
    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    char *function_name = strdup(current_token.value); // Uložíme název funkce
    current_token = parse_get_next_token();

    // Vytvoříme uzel pro funkci
    AstNode *function_node = NULL;
    if (is_main == true) {
        function_node = ast_new(AST_MAIN_FUNC, line);
    } else {
        function_node = ast_new(AST_FUNC, line);
    }
    if (function_node == NULL) {
        free(function_name);
        return ERR_INTERNAL;
    }
    function_node->value = function_name;

    // Kontrola levé závorky
    if (current_token.type != TOKEN_LBRACKET) {
        ast_free(function_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    // zpracování parametrů -> zapíše se do function_node->left
    ErrorCode res = parse_parameters_optional(&(function_node->left));
    if (res != ERR_OK) {
        ast_free(function_node);
        return res;
    }

    // Kontrola pravé závorky
    if (current_token.type != TOKEN_RBRACKET) {
        ast_free(function_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    // Zpracování návratového typu
    res = parse_return_type_optional(function_node);
    if (res != ERR_OK) {
        ast_free(function_node);
        return res;
    }

    // Kontrola "="
    if (current_token.type != TOKEN_ASSIGN) {
        ast_free(function_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    // Zpracování těla funkce -> jde do func_node->right
    res = parse_body(&(function_node->right));
    if (res != ERR_OK) {
        ast_free(function_node);
        return res;
    }

    *out_node = function_node;
    return ERR_OK;
}

/**
 * @brief Rekurzivně zpracuje definice funkcí v seznamu: <FUNCTION_NEXT> -> <FUNCTION_DEF> <FUNCTION_NEXT> | ε
 * @param out_list Ukazatel na začátek seznamu funkcí, propojené přes next
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_function_next(AstNode **out_list) {
    // Pokračuji pokud je další token "def" nebo "@main"
    if (current_token.type == TOKEN_DEF || current_token.type == TOKEN_MAIN) {

        AstNode *next_function_node = NULL;

        ErrorCode res = parse_function_definition(&next_function_node);
        if (res != ERR_OK) {
            return res;
        }

        // Připojí novou funkci na konec seznamu přes node->next
        ast_list_append(out_list, next_function_node);

        return parse_function_next(out_list);
    }

    // Žádné další funkce
    return ERR_OK;
}

/**
 * @brief Kontrola volitelného tokenu @main před definicí funkce
 */
static void parse_main_optional() {
    // @main EOL | @main | ε
    if (current_token.type == TOKEN_MAIN) {
        current_token = parse_get_next_token();

        if (current_token.type == TOKEN_EOL) {
            current_token = parse_get_next_token();
        }
    }
    // Pokud tam @main nebyl, uplatní se pravidlo ε
}

/**
 * @brief Zpracuje volitelný návratový typ funkce (: <PARAMETER_TYPE> | ε) a uloží ho do uzlu funkce
 * @param func_node Uzel definice funkce, do kterého se vloží návratový datový typ
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_return_type_optional(AstNode *func_node) {
    // kontrola ":" před typem
    if (current_token.type == TOKEN_COLON) {
        current_token = parse_get_next_token();

        DataType data_type;
        ErrorCode res = parse_parameter_type(&data_type);
        if (res != ERR_OK) {
            return res;
        }

        func_node->data_type = data_type;
    } else {
        // Funkce je bez návratového typu
        func_node->data_type = TYPE_NONE;
    }

    return ERR_OK;
}

/**
 * @brief Zpracuje volitelné parametry funkce: <PARAM> <PARAM_NEXT> | ε
 * @param out_list Výstupní ukazatel na první uzel seznamu parametrů, nebo NULL u funkce bez parametrů
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_parameters_optional(AstNode **out_list) {
    // kontrola zda se nachazi alespoň jeden parametr
    if (current_token.type == TOKEN_IDENTIFIER) {

        AstNode *param_node = NULL;

        ErrorCode res = parse_parameter(&param_node);
        if (res != ERR_OK) {
            return res;
        }

        *out_list = param_node;

        res = parse_parameter_next(out_list);
        if (res != ERR_OK) {
            return res;
        }
    }

    // Funkce je bez parametrů (*out_list zůstane NULL)
    return ERR_OK;
}

/**
 * @brief Rekurzivně zpracuje parametry funkce oddělené čárkou včetně koncové čárky před ")"
 * @param out_list Ukazatel na začátek seznamu parametrů, propojené přes next
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_parameter_next(AstNode **out_list) {
    // Kontrola ","
    if (current_token.type == TOKEN_COMMA) {

        unsigned int comma_line = current_token.line;
        current_token = parse_get_next_token();

        // Pokud následuje uzavírací závorka -> konec parametrů s koncovou čárkou
        if (current_token.type == TOKEN_RBRACKET) {

            if (comma_line == current_token.line) {
                return ERR_SYNTAX; // Koncová čárka bez konce řádku před ')'
            }
            return ERR_OK;
        }

        AstNode *next_param = NULL;
        ErrorCode res = parse_parameter(&next_param);
        if (res != ERR_OK) {
            return res;
        }

        // Připojíme nový parametr na konec seznamu přes node->next
        ast_list_append(out_list, next_param);

        return parse_parameter_next(out_list);
    }

    // Konec parametrů
    return ERR_OK;
}

/**
 * @brief Zpracuje parametr funkce: IDENTIFIER : <PARAMETER_TYPE>, a vytvoří uzel AST_PARAM
 * @param out_node Výstupní ukazatel na uzel parametru se jménem a datovým typem.
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_parameter(AstNode **out_node) {
    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }

    // Uložíme si jméno parametru
    char *param_name = strdup(current_token.value);
    int line = current_token.line;

    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_COLON) {
        free(param_name);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    DataType data_type;
    ErrorCode res = parse_parameter_type(&data_type);
    if (res != ERR_OK) {
        free(param_name);
        return res;
    }

    AstNode *node = ast_new(AST_PARAM, line);
    if (node == NULL) {
        free(param_name);
        return ERR_INTERNAL;
    }
    node->value = param_name;
    node->data_type = data_type;

    *out_node = node;

    return ERR_OK;
}

/**
 * @brief Zpracuje tělo funkce: víceřádkový blok, jednořádkový výraz nebo volání funkce
 * @param out_node Výstupní ukazatel na uzel těla funkce (AST_BLOCK, AST_CALL nebo výraz)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_body(AstNode **out_node) {

    if (current_token.type == TOKEN_EOL) {
        current_token = parse_get_next_token();
        return parse_block(out_node);
    }

    int line = current_token.line;

    // Jednořádkové tělo -> zpracujeme výraz nebo volání funkce
    AstNode *expr_node = NULL;
    ErrorCode res = parse_expression_or_call(&expr_node);
    if (res != ERR_OK) {
        return res;
    }

    // Víceřádkový blok přeskočí EOL kvůli DEDENT, u jednořádkového bloku by nám zůstal
    if (current_token.type == TOKEN_EOL) {
        current_token = parse_get_next_token();
    }

    // Obalíme výraz do AST_EXPR_STMT a ten do AST_BLOCK, aby každá funkce měla v right AST_BLOCK
    AstNode *stmt_node = ast_new(AST_EXPR_STMT, line);
    if (stmt_node == NULL) {
        ast_free(expr_node);
        return ERR_INTERNAL;
    }
    stmt_node->left = expr_node;

    AstNode *block_node = ast_new(AST_BLOCK, line);
    if (block_node == NULL) {
        ast_free(stmt_node); // uvolní i expr_node přes return_node->left
        return ERR_INTERNAL;
    }
    block_node->left = stmt_node;

    *out_node = block_node;
    return ERR_OK;
}

/**
 * @brief Zpracuje blok příkazů: INDENT <STATEMENT_LIST> DEDENT, vytvoří uzel AST_BLOCK
 * @param out_node Výstupní ukazatel na vytvořený uzel bloku (left: seznam příkazů)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_block(AstNode **out_node) {
    int line = current_token.line;

    // Blok musí začínat nárůstem odsazení
    if (current_token.type != TOKEN_INDENT) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *block_node = ast_new(AST_BLOCK, line);
    if (block_node == NULL) {
        return ERR_INTERNAL;
    }

    // Načteme seznam příkazů uvnitř bloku
    ErrorCode res = parse_statement_list(&(block_node->left));
    if (res != ERR_OK) {
        ast_free(block_node);
        return res;
    }

    // Blok musí končit poklesem odsazení
    if (current_token.type != TOKEN_DEDENT) {
        ast_free(block_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    *out_node = block_node;
    return ERR_OK;
}

/**
 * @brief Zpracuje neprázdný seznam příkazů bloku: <STATEMENT> <STATEMENT_NEXT>
 * @param out_list Výstupní ukazatel na první uzel seznamu příkazů propojených přes next
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_statement_list(AstNode **out_list) {
    AstNode *statement_node = NULL;

    ErrorCode res = parse_statement(&statement_node);
    if (res != ERR_OK) {
        return res;
    }

    // Kontrola zda není blok prázdný
    if (statement_node == NULL) {
        return ERR_SYNTAX;
    }

    *out_list = statement_node;

    res = parse_statement_next(out_list);
    if (res != ERR_OK) {
        return res;
    }

    return ERR_OK;
}

/**
 * @brief Rekurzivně zpracuje příkazy v bloku oddělené EOL / středníkem nebo navazující za příkazem (if / while)
 * @param out_list Výstupní ukazatel na začátek seznamu příkazů propojených přes next
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_statement_next(AstNode **out_list) {
    // Příkazy mohou být odděleny buď EOL, nebo středníkem
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON) {

        // Přeskočení EOL nebo středníku
        bool was_semicolon = false;
        if (current_token.type == TOKEN_SEMICOLON) {
            was_semicolon = true;
        }
        current_token = parse_get_next_token();

        // Pokud jsme přeskočili středník musíme přeskočit EOL
        if (was_semicolon && current_token.type == TOKEN_EOL) {
            current_token = parse_get_next_token();
        }

        // Pokud po EOL hned následuje DEDENT, ukončíme seznam příkazů bloku
        if (current_token.type == TOKEN_DEDENT) {
            return ERR_OK;
        }

        // Jinak načteme další příkaz
        AstNode *next_statement = NULL;
        ErrorCode res = parse_statement(&next_statement);
        if (res != ERR_OK) {
            return res;
        }

        if (next_statement != NULL) {
            ast_list_append(out_list, next_statement);
        }

        return parse_statement_next(out_list);
    }

    // Pokud předchozí příkaz skončil DEDENT, aktuální token je rovnou začátek dalšího příkazu
    // Pokud nejsme na konci bloku (TOKEN_DEDENT/TOKEN_EOF), tak načteme příkaz
    if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF && current_token.type != TOKEN_ELSE) {

        // Najdeme poslední příkaz v seznamu
        AstNode *last = *out_list;
        while (last != NULL && last->next != NULL) {
            last = last->next;
        }

        // Bez oddělovače smí navázat příkaz jen za if / while
        if (last == NULL || (last->type != AST_IF && last->type != AST_WHILE)) {
            return ERR_SYNTAX;
        }

        AstNode *next_statement = NULL;
        ErrorCode res = parse_statement(&next_statement);
        if (res != ERR_OK) {
            return res;
        }

        if (next_statement != NULL) {
            ast_list_append(out_list, next_statement);
        }

        return parse_statement_next(out_list);
    }

    // Konec příkazů
    return ERR_OK;
}

/**
 * @brief Zpracuje typ aktuálního příkazu podle prvního tokenu a vytvoří příslušný AST uzel (nebo NULL na konci bloku)
 * @param out_node Výstupní ukazatel na uzel příkazu
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_statement(AstNode **out_node) {
    switch (current_token.type) {
    case TOKEN_VAL:
    case TOKEN_VAR:
        return parse_variable_definition(out_node);

    case TOKEN_IF:
        return parse_if_statement(out_node);

    case TOKEN_WHILE:
        return parse_while_statement(out_node);

    case TOKEN_RETURN:
        return parse_return_from_function(out_node);

    case TOKEN_IDENTIFIER:
        // Pokud za identifikátorem následuje "=", jedná se o přiřazení
        if (peek_next_token().type == TOKEN_ASSIGN) {
            return parse_assignment(out_node);
        }
        // Jinak jde o samostatný výraz začínající identifikátorem
        {
            AstNode *expression_node = NULL;

            // Precedenční parser zpracuje výraz nebo volání a postaví jeho AST strom
            ErrorCode res = parse_expression_or_call(&expression_node);
            if (res != ERR_OK) {
                return res;
            }

            // Výraz nebo volání obalíme do AST_EXPR_STMT
            AstNode *statement = ast_new(AST_EXPR_STMT, current_token.line);
            if (statement == NULL) {
                ast_free(expression_node);
                return ERR_INTERNAL;
            }

            // Zapojíme vytvořený výraz do levého podstromu příkazového uzlu
            statement->left = expression_node;
            // Předáme uzel příkazu ven volající funkci
            *out_node = statement;
            return ERR_OK;
        }

    // Pokud řádek začíná přímo číslem, řetězcem otevřenou závorkou nebo bin operátorem
    case TOKEN_SUB:
    case TOKEN_INT_LITERAL:
    case TOKEN_DOUBLE_LITERAL:
    case TOKEN_STRING_LITERAL:
    case TOKEN_LBRACKET: {
        AstNode *expression_node = NULL;

        // Precedenční parser zpracuje literál/výraz
        ErrorCode res = parse_expression(&current_token, &expression_node);
        if (res != ERR_OK) {
            return res;
        }

        // Obalíme samostatný výraz do AST_EXPR_STMT
        AstNode *statement = ast_new(AST_EXPR_STMT, current_token.line);
        if (statement == NULL) {
            ast_free(expression_node);
            return ERR_INTERNAL;
        }

        // Vložíme výraz pod uzel příkazu
        statement->left = expression_node;
        // Vrátíme vytvořený příkaz
        *out_node = statement;
        return ERR_OK;
    }

    // Tyto tokeny znamenají konec bloku nebo funkce
    case TOKEN_ELSE:
    case TOKEN_EOF:
    case TOKEN_DEF:
    case TOKEN_MAIN:
    case TOKEN_DEDENT:
        *out_node = NULL;
        return ERR_OK;

    default:
        return ERR_SYNTAX;
    }
}

/**
 * @brief Zpracuje definici proměnné: (val|var) id[: <VARIABLE_TYPE>] = <EXPRESSION|CALL>
 * Vytvoří uzel AST_VAR_DEF nebo AST_VAL_DEF
 * @param out_node Výstupní ukazatel na vytvořený uzel definice proměnné (left: výraz nebo volání)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_variable_definition(AstNode **out_node) {
    bool is_var = (current_token.type == TOKEN_VAR);
    int line = current_token.line;

    // Proměnná musí začínat "val" nebo "var"
    if (current_token.type != TOKEN_VAL && current_token.type != TOKEN_VAR) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    char *var_name = strdup(current_token.value);
    current_token = parse_get_next_token();

    DataType data_type = TYPE_NONE;

    ErrorCode res = parse_variable_type(&data_type);
    if (res != ERR_OK) {
        free(var_name);
        return res;
    }

    if (current_token.type != TOKEN_ASSIGN) {
        free(var_name);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *expression_node = NULL;
    res = parse_expression_or_call(&expression_node);
    if (res != ERR_OK) {
        free(var_name);
        return res;
    }

    AstNode *node;
    if (is_var == true) {
        node = ast_new(AST_VAR_DEF, line);
    } else {
        node = ast_new(AST_VAL_DEF, line);
    }

    if (node == NULL) {
        free(var_name);
        ast_free(expression_node);
        return ERR_INTERNAL;
    }

    node->value = var_name;
    node->data_type = data_type;
    node->left = expression_node;

    *out_node = node;
    return ERR_OK;
}

/**
 * @brief Zpracuje volitelný typ proměnné (: <PARAMETER_TYPE> | ε)
 * @param out_type Výstupní ukazatel na datový typ (TYPE_NONE, pokud typ není)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_variable_type(DataType *out_type) {
    // Kontrola ":"
    if (current_token.type == TOKEN_COLON) {
        current_token = parse_get_next_token();
        return parse_parameter_type(out_type);
    }

    // Proměnná nemá typ
    *out_type = TYPE_NONE;
    return ERR_OK;
}

/**
 * @brief Převede aktuální token datového typu na hodnotu DataType
 * @param out_type Výstupní ukazatel na rozpoznaný datový typ
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_parameter_type(DataType *out_type) {

    if (current_token.type == TOKEN_INT) {
        *out_type = TYPE_INT;
    } else if (current_token.type == TOKEN_DOUBLE) {
        *out_type = TYPE_DOUBLE;
    } else if (current_token.type == TOKEN_STRING) {
        *out_type = TYPE_STRING;
    } else if (current_token.type == TOKEN_UNIT) {
        *out_type = TYPE_UNIT;
    } else if (current_token.type == TOKEN_IDENTIFIER) {
        *out_type = TYPE_UNDEFINED;
    } else {
        return ERR_SYNTAX; // Neplatný datový typ
    }

    current_token = parse_get_next_token();
    return ERR_OK;
}

/**
 * @brief Zpracuje příkaz přiřazení do proměnné (IDENTIFIER = <EXPRESSION | CALL>), vytvoří uzel AST_ASSIGN
 * @param out_node Výstupní ukazatel na vytvořený uzel přiřazení (value: jméno proměnné, left: pravá strana)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_assignment(AstNode **out_node) {

    if (current_token.type != TOKEN_IDENTIFIER) {
        return ERR_SYNTAX;
    }
    char *var_name = strdup(current_token.value);
    int line = current_token.line;

    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_ASSIGN) {
        free(var_name);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *expression_node = NULL;
    // Může následovat výraz nebo volání funkce
    ErrorCode res = parse_expression_or_call(&expression_node);
    if (res != ERR_OK) {
        free(var_name);
        return res;
    }

    AstNode *node = ast_new(AST_ASSIGN, line);
    if (node == NULL) {
        free(var_name);
        ast_free(expression_node);
        return ERR_INTERNAL;
    }
    node->value = var_name;
    node->left = expression_node;

    *out_node = node;
    return ERR_OK;
}

/**
 * @brief Zpracuje návrat z funkce (return [<EXPRESSION | CALL>]), vytvoří uzel AST_RETURN
 * @param out_node Výstupní ukazatel na uzel return (left: výraz / volání, NULL u samostatného return)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_return_from_function(AstNode **out_node) {
    int line = current_token.line;

    if (current_token.type != TOKEN_RETURN) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *node = ast_new(AST_RETURN, line);
    if (node == NULL) {
        return ERR_INTERNAL;
    }

    // Pokud za return ihned následuje konec příkazu (EOL, středník, odsazení, EOF), jde o samostatný return
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON ||
        current_token.type == TOKEN_DEDENT || current_token.type == TOKEN_EOF) {

        *out_node = node;
        return ERR_OK;
    }

    // Jinak za return následuje výraz
    AstNode *expression_node = NULL;
    ErrorCode res = parse_expression_or_call(&expression_node);
    if (res != ERR_OK) {
        ast_free(node);
        return res;
    }

    node->left = expression_node;
    *out_node = node;

    return ERR_OK;
}

/**
 * @brief Zpracuje podmíněný příkaz (if <EXPRESSION> then EOL <BLOCK> else EOL <BLOCK>), vytvoří uzel AST_IF
 * @param out_node Výstupní ukazatel na uzel podmínky (left: podmínka, right: blok then, third: blok else)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_if_statement(AstNode **out_node) {
    int line = current_token.line;

    if (current_token.type != TOKEN_IF) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *cond_node = NULL;
    ErrorCode res = parse_expression(&current_token, &cond_node);
    if (res != ERR_OK) {
        return res;
    }

    if (current_token.type != TOKEN_THEN) {
        ast_free(cond_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_EOL) {
        ast_free(cond_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token(); // Posunu se na další token (INDENT) který zkonzumuje parse_block

    AstNode *then_block_node = NULL;
    res = parse_block(&then_block_node);
    if (res != ERR_OK) {
        ast_free(cond_node);
        return res;
    }

    // Pokud po bloku stojíme na EOL, přeskočíme ho
    if (current_token.type == TOKEN_EOL) {
        current_token = parse_get_next_token();
    }

    if (current_token.type != TOKEN_ELSE) {
        ast_free(cond_node);
        ast_free(then_block_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_EOL) {
        ast_free(cond_node);
        ast_free(then_block_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *else_block_node = NULL;
    res = parse_block(&else_block_node);
    if (res != ERR_OK) {
        ast_free(cond_node);
        ast_free(then_block_node);
        return res;
    }

    AstNode *if_node = ast_new(AST_IF, line);
    if (if_node == NULL) {
        ast_free(cond_node);
        ast_free(then_block_node);
        ast_free(else_block_node);
        return ERR_INTERNAL;
    }

    if_node->left = cond_node;
    if_node->right = then_block_node;
    if_node->third = else_block_node;

    *out_node = if_node;
    return ERR_OK;
}

/**
 * @brief Zpracuje příkaz cyklu (while <EXPRESSION> do EOL <BLOCK>), vytvoří uzel AST_WHILE
 * @param out_node Výstupní ukazatel na uzel cyklu (left: podmínka, right: blok těla)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_while_statement(AstNode **out_node) {
    int line = current_token.line;

    if (current_token.type != TOKEN_WHILE) {
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *cond_node = NULL;
    ErrorCode res = parse_expression(&current_token, &cond_node);
    if (res != ERR_OK) {
        return res;
    }

    if (current_token.type != TOKEN_DO) {
        ast_free(cond_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    if (current_token.type != TOKEN_EOL) {
        ast_free(cond_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    AstNode *body_block_node = NULL;
    res = parse_block(&body_block_node);
    if (res != ERR_OK) {
        ast_free(cond_node);
        return res;
    }

    AstNode *while_node = ast_new(AST_WHILE, line);
    if (while_node == NULL) {
        ast_free(cond_node);
        ast_free(body_block_node);
        return ERR_INTERNAL;
    }

    while_node->left = cond_node;
    while_node->right = body_block_node;

    *out_node = while_node;

    return ERR_OK;
}

/**
 * @brief Zpracuje volání funkce (IDENTIFIER(<ARGUMENT_LIST>)) a vytvoří uzel AST_CALL
 * @param out_node Výstupní ukazatel na uzel volání funkce (value: jméno funkce, left: zřetězený seznam argumentů)
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_function_call(AstNode **out_node) {
    int line = current_token.line;

    // Uložíme jméno funkce
    char *function_name = strdup(current_token.value);
    current_token = parse_get_next_token();

    // Levá závorka
    current_token = parse_get_next_token();

    // Vytvoříme uzel pro volání funkce
    AstNode *call_node = ast_new(AST_CALL, line);
    if (call_node == NULL) {
        free(function_name);
        return ERR_INTERNAL;
    }
    call_node->value = function_name;

    // Volání bez argumentů
    if (current_token.type == TOKEN_RBRACKET) {
        call_node->left = NULL;
        current_token = parse_get_next_token(); // Přeskočíme ")"
        *out_node = call_node;
        return ERR_OK;
    }

    // Zpracování prvního argumentu (pokud existuje)
    AstNode *arg_node = NULL;
    ErrorCode res = parse_expression(&current_token, &arg_node);
    if (res != ERR_OK) {
        ast_free(call_node);
        return res;
    }
    call_node->left = arg_node; // Připojíme první argument

    // Zpracování dalších argumentů oddělené čárkou
    while (current_token.type == TOKEN_COMMA) {
        unsigned int comma_line = current_token.line;
        current_token = parse_get_next_token(); // Přeskočíme ","

        // Pokud následuje uzavírací závorka -> koncová čárka argumentů
        if (current_token.type == TOKEN_RBRACKET) {
            if (comma_line == current_token.line) {
                ast_free(call_node);
                return ERR_SYNTAX; // Koncová čárka bez konce řádku před ')'
            }
            break;
        }

        AstNode *next_arg = NULL;
        res = parse_expression(&current_token, &next_arg);
        if (res != ERR_OK) {
            ast_free(call_node);
            return res;
        }
        // Zřetězení argumentů jako u příkazů
        ast_list_append(&(call_node->left), next_arg);
    }

    // Kontrola a přeskočení pravé závorky ')'
    if (current_token.type != TOKEN_RBRACKET) {
        ast_free(call_node);
        return ERR_SYNTAX;
    }
    current_token = parse_get_next_token();

    *out_node = call_node;
    return ERR_OK;
}

/**
 * @brief Rozliší volání funkce (IDENTIFIER()) od výrazu
 * @param out_node Výstupní ukazatel na kořenový uzel AST volání funkce (AST_CALL) nebo výrazu
 * @return ERR_OK při úspěchu, jinak chybový kód
 */
static ErrorCode parse_expression_or_call(AstNode **out_node) {
    if (current_token.type == TOKEN_IDENTIFIER && peek_next_token().type == TOKEN_LBRACKET) {
        // Pokud za identifikátorem následuje závorka -> jedná se o volání funkce
        return parse_function_call(out_node);
    }
    return parse_expression(&current_token, out_node);
}

// Interní funkce pro získání dalšího tokenu s kontrolou erroru z lexeru
Token parse_get_next_token(void) {

    // Uvolníme hodnotu tokenu, který opouštíme
    free(current_token.value);
    current_token.value = NULL;

    // Pokud máme načtený token dopředu, vrátíme ho
    if (is_token_peeked == true) {
        is_token_peeked = false;
        Token token = lookahead_token;      // zkopírujeme token
        lookahead_token.value = NULL;       // lookahead už hodnotu nevlastní
        return token;
    }

    // Jinak zavoláme klasicky o nový token přímo lexer
    Token token = get_next_token(current_lexer);

    // Kontrola zda lexer nevyhodil chybový token
    if (token.type == TOKEN_ERROR) {
        lexer_error = ERR_LEXICAL;
    } else if (token.type == INDENT_ERROR) {
        lexer_error = ERR_SYNTAX;
    } else if (token.type == INTERNAL_ERROR) {
        lexer_error = ERR_INTERNAL;
    }

    return token;
}

/**
 * @brief Nahlédne na následující token bez jeho zpracování
 * @return Následující token uložený v lookahead bufferu
 */
static Token peek_next_token(void) {

    // Kontrola zda nemáme uloženej token z minulého nahlédnutí
    if (is_token_peeked == false) {
        // Pokud ne -> čteme přímo z lexeru, parse_get_next_token by uvolnil current_token
        lookahead_token = get_next_token(current_lexer);

        // Kontrola zda lexer nevyhodil chybový token
        if (lookahead_token.type == TOKEN_ERROR) {
            lexer_error = ERR_LEXICAL;
        } else if (lookahead_token.type == INDENT_ERROR) {
            lexer_error = ERR_SYNTAX;
        } else if (lookahead_token.type == INTERNAL_ERROR) {
            lexer_error = ERR_INTERNAL;
        }

        is_token_peeked = true;
    }

    // Pokud ano -> vrátíme ten samý token (je možno nahlédneut pouze o jeden token dopředu)
    return lookahead_token;
}
