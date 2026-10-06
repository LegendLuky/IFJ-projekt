#include "parser.h"
#include <stddef.h>



// ============================================================================
// SIMULACE LEXERU - Dočasný kód před napojením reálného scanneru
// ============================================================================

typedef enum {
    TOKEN_EOF = 0,
    SYNTAX_ERROR = 2,
    
    // Klíčová slova
    TOKEN_IMPORT,
    TOKEN_DEF,
    TOKEN_VAL,
    TOKEN_VAR,
    TOKEN_IF,
    TOKEN_ELSE,
    TOKEN_THEN,
    TOKEN_WHILE,
    TOKEN_DO,
    TOKEN_RETURN,
    TOKEN_INT,
    TOKEN_DOUBLE,
    TOKEN_STRING,
    TOKEN_UNIT,
    
    // Identifikátory a literály
    TOKEN_IDENTIFIER,
    TOKEN_INT_LITERAL,
    TOKEN_DOUBLE_LITERAL,
    TOKEN_STRING_LITERAL,
    
    // Operátory a oddělovače
    TOKEN_MAIN,      // @main
    TOKEN_DOT,       // .
    TOKEN_ASTERISK,  // *
    TOKEN_LPAREN,    // (
    TOKEN_RPAREN,    // )
    TOKEN_COLON,     // :
    TOKEN_SEMICOLON, // ;
    TOKEN_ASSIGN,    // =
    TOKEN_COMMA,     // ,
    TOKEN_EOL        // Konec řádku
} TokenType;

typedef struct {
    TokenType type;
    char *attribute; // Pro text identifikátorů nebo literálů
} Token;

// Globální (nebo statická) proměnná představující aktuálně načtený token
static Token current_token = { .type = TOKEN_EOF, .attribute = NULL };

// Simulace funkce pro posun na další token
static void get_next_token(void) {
    // Zatím nedělá nic
}
static Token peek_next_token(void) {
    // Zatím nedělá nic
}

// ============================================================================
// KONEC SIMULACE
// ============================================================================




//Prototypy privátních funkcí parseru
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

//Precedenční parser výrazů
static int parse_expression(void);

//Hlavní vstupní bod parseru
int parse(void) {
    return parse_program();
}


/**
 * Počáteční pravidlo gramatiky: <PROGRAM> -> <PROLOG> <FUNCTION_LIST>
 */
static int parse_program() {
    int res = parse_prolog();
    if(res != 0) {
        return res;
    }

    res = parse_function_list();
    if(res != 0) {
        return res;
    }

    return 0;
}


/**
 * Kontrola importu na začátku programu
 */
static int parse_prolog() {
    if(current_token.type != TOKEN_IMPORT) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_IDENTIFIER) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_DOT) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_ASTERISK) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    return 0;
}


/**
 * Zpracování seznamu definicí funkcí
 */
static int parse_function_list() {

    int res = parse_function_definition();
    if(res != 0) {
        return res;
    }

    res = parse_function_next();
    if(res != 0) {
        return res;
    }

    return 0;
}

/**
 * Definice jedné funkce: @main def function(parameters): return_type = <BODY>
 */
static int parse_function_definition() {
    int res = parse_main_optional();
    if(res != 0) {
        return SYNTAX_ERROR;
    }

    //Kontrola klíčového slova "def"
    if(current_token.type != TOKEN_DEF) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    //Kontrola názvu funkce
    if(current_token.type != TOKEN_IDENTIFIER) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    //Kontrola závorky
    if(current_token.type != TOKEN_LPAREN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    //zpracování parametrů
    res = parse_parameters_optional();
    if(res != 0) {
        return SYNTAX_ERROR;
    }

    //Kontrola závorky
    if(current_token.type != TOKEN_RPAREN) {
        return SYNTAX_ERROR;
    }
    get_next_token();
    
    //Zpracování návratového typu
    res = parse_return_type_optional();
    if(res != 0) {
        return SYNTAX_ERROR;
    }

    //Kontrola "="
    if(current_token.type != TOKEN_ASSIGN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    //Zpracování těla funkce
    return parse_body();
}

/**
 * Rekurzivní zpracování všech funkcí v seznamu
 */
static int parse_function_next() {
    //Pokračuji pokud je další token "def" nebo "@main"
    if(current_token.type == TOKEN_DEF || current_token.type == TOKEN_MAIN) {
        int res = parse_function_definition();
        if(res != 0) {
            return res;
        }

        return parse_function_next();
    }

    //Žádné další funkce
    return 0;
}

/**
 * Kontrola volitelného tokenu @main před funkcí
 */
static int parse_main_optional() {
    //@main EOL | @main | ε
    if(current_token.type == TOKEN_MAIN) {
        get_next_token();

        if(current_token.type == TOKEN_EOL) {
            get_next_token();
        }
    }
    // Pokud tam @main nebyl, uplatní se pravidlo ε
    // V obou případech vracíme 0
    return 0;
}

/**
 * Volitelný návratový typ funkce
 */
static int parse_return_type_optional() {
    //kontrola ":" před typem
    if(current_token.type == TOKEN_COLON) {
        get_next_token();

        int res = parse_parameter_type();
        if(res != 0) {
            return res;
        }
    }

    //Funkce je bez návratového typu
    return 0;
}

/**
 * Volitelné parametry funkce
 */
static int parse_parameters_optional() {
    //kontrola zda se nachazi alespoň jeden parametr

    if(current_token.type == TOKEN_IDENTIFIER) {

        int res = parse_parameter();
        if(res != 0) {
            return res;
        }

        res = parse_parameter_next();
        if(res != 0) {
            return res;
        }

    }

    //Funkce je bez parametrů
    return 0;
}

/**
 * Rekurentní zpracování všech parametrů funkce
 */
static int parse_parameter_next() {
    //Kontrola ","
    if(current_token.type == TOKEN_COMMA) {
        get_next_token();
        int res = parse_parameter();
        if(res != 0) {
            return res;
        }

        return parse_parameter_next();
    }

    //Konec parametrů
    return 0;
}

/**
 * Zpracování jednotlivích parametrů funkce: IDENTIFIER:TYPE
 */
static int parse_parameter() {
    if(current_token.type != TOKEN_IDENTIFIER) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_COLON) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    int res = parse_parameter_type();
    if(res != 0) {
        return res;
    }
    return 0;
}

/**
 * Zpracování těla funkce
 */
static int parse_body() {

    if(current_token.type == TOKEN_EOL) {
        get_next_token();
        return parse_block();
    }

    //jednořádkové tělo s výrazem
    return parse_expression();
}

/**
 * zpracování bloku příkazů
 */
static int parse_block() {

    int res = parse_statement_list();
    if(res != 0) {
        return res;
    }

    return 0;
}

/**
 * Zpracování seznamu příkazů v bloku
 */
static int parse_statement_list() {
    int res = parse_statement();
    if(res != 0) {
        return res;
    }

    res = parse_statement_next();
    if(res != 0) {
        return res;
    }
    
    return 0;
}

/**
 * rekurentní zpracování všech příkazů v seznamu
 */
static int parse_statement_next() {
    //Příkazy mohou být odděleny buď EOL, nebo středníkem
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON) {
        get_next_token();

        int res = parse_statement();
        if (res != 0) {
            return res;
        }

        return parse_statement_next();
    }

    //Konec příkazů
    return 0;
}

/**
 * Rozhodnutí o typu příkazu
 */
static int parse_statement() {
    switch(current_token.type) {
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
            if(peek_next_token().type == TOKEN_ASSIGN) {
                return parse_assignment();
            }
            return parse_expression();

        case TOKEN_INT_LITERAL:
        case TOKEN_DOUBLE_LITERAL:
        case TOKEN_STRING_LITERAL:
        case TOKEN_LPAREN:
            return parse_expression();

        default:
            return SYNTAX_ERROR;
    }
}

/**
 * zpracování definice proměnné: var|var IDENTIFIER = expression
 */
static int parse_variable_definition() {
    //Proměnná musí začínat "val" nebo "var"
    if(current_token.type != TOKEN_VAL && current_token.type != TOKEN_VAR) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_IDENTIFIER) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    int res = parse_variable_type();
    if(res != 0) {
        return res;
    }

    if(current_token.type != TOKEN_ASSIGN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    return parse_expression();
}

/**
 * Volitelný typ proměnné
 */
static int parse_variable_type() {
    //Kontrola ":"
    if(current_token.type == TOKEN_COLON) {
        get_next_token();
        return parse_parameter_type();
    }
    
    //Proměnná nemá typ
    return 0;
}

/**
 * Kontrola datového typu
 */
static int parse_parameter_type() {
    if (current_token.type == TOKEN_INT ||
        current_token.type == TOKEN_DOUBLE ||
        current_token.type == TOKEN_STRING ||
        current_token.type == TOKEN_UNIT) {
        
        get_next_token();
        return 0;
    }

    return SYNTAX_ERROR; // Neplatný datový typ
}

/**
 * Kontrola přiřazení do proměnné: IDENTIFIER = expression
 */
static int parse_assignment() {

    if(current_token.type != TOKEN_IDENTIFIER) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_ASSIGN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    return parse_expression();
}

/**
 * Zpracování návratu z funkce
 */
static int parse_return_from_function() {

    if(current_token.type != TOKEN_RETURN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    // Pokud za return ihned následuje konec příkazu (EOL, středník), jde o samostatný return
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON) {
        return 0;
    }

    // Jinak za return následuje výraz
    int res = parse_expression();
    if (res != 0) {
        return res;
    }
    
    return 0;
}

/**
 * Zpracování podmíněného příkazu: if expression then EOL <block> EOL else EOL <block>
 */
static int parse_if_statement() {

    if(current_token.type != TOKEN_IF) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    int res = parse_expression();
    if (res != 0) {
        return res;
    }
    
    if(current_token.type != TOKEN_THEN) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_EOL) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    res = parse_block();
    if (res != 0) {
        return res;
    }

    //Pokud po bloku stojíme na EOL, přeskočíme ho
    if (current_token.type == TOKEN_EOL) {
        get_next_token();
    }

    if(current_token.type != TOKEN_ELSE) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_EOL) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    res = parse_block();
    if (res != 0) {
        return res;
    }

    return 0;
}

/**
 * Zpracování cyklusu: while expression do EOL <block>
 */
static int parse_while_statement() {

    if(current_token.type != TOKEN_WHILE) {
        return SYNTAX_ERROR;
    }
    get_next_token();
    
    int res = parse_expression();
    if (res != 0) {
        return res;
    }

    if(current_token.type != TOKEN_DO) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    if(current_token.type != TOKEN_EOL) {
        return SYNTAX_ERROR;
    }
    get_next_token();

    res = parse_block();
    if (res != 0) {
        return res;
    }
    return 0;
}

/**
 * Vyhodnocení výrazu (předáno precedenčnímu parseru)
 */
static int parse_expression() {
    //IDENTIFIER | LITERAL | TERM | CALL
    return 0;
}
