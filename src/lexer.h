#ifndef LEXER_H
#define LEXER_H
#include "indent_stack.h"
#include "token.h"
#include <stdbool.h>

/**
 * @brief Struktura pro stavy lexeru
 */
typedef enum {
    // nekoncové stavy
    START,              /**< Počáteční stav */
    INV_ID,             /**< Neplatný identifikátor */
    INV_INT,            /**< Neplatný int */
    INV_DOUBLE_0,       /**< Neplatný double */
    INV_DOUBLE_1,       /**< Neplatný double */
    INV_DOUBLE_2,       /**< Neplatný double */
    INV_STR_0,          /**< Neplatný string */
    INV_STR_1,          /**< Neplatný string */
    INV_STR_2,          /**< Neplatný string */
    INV_STR_3,          /**< Neplatný string */
    INV_ML_STR_0,       /**< Neplatný víceřádkový string */
    INV_ML_STR_1,       /**< Neplatný víceřádkový string */
    INV_ML_STR_2,       /**< Neplatný víceřádkový string */
    INV_ML_STR_3,       /**< Neplatný víceřádkový string */
    INV_COMM,           /**< Neplatný komentář */
    MID_COMM,           /**< Uprostřed komentáře */
    MID_ML_COMM_0,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_1,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_2,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_3,      /**< Uprostřed blokového komentáře */
    ONLY_WS,            /**< Pouze bílé znaky */
    EMPTY_LINE,         /**< Prázdný řádek */
    NON_EMPTY_LINE_INV, /**< Neplatný neprázdný řádek */
    INV_MAIN_ANNOT_0,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_1,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_2,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_3,   /** Neplatná main anotace */

    // koncové stavy
    VALID_ID,            /**< Validní identifikátor */
    VALID_INT,           /**< Validní integer */
    VALID_INT_ZERO,      /**< Validní nulový integer */
    VALID_DOUBLE,        /**< Validní double */
    VALID_DOUBLE_EXP,    /**< Validní double s exponentem */
    VALID_DOUBLE_SUFFIX, /**< Validní double se suffixem d,D */
    VALID_STR,           /**< Validní řetězec */
    VALID_EMPTY_STRING,  /**< Validní prázdný řetězec */
    VALID_ML_STR,        /**< Validní víceřádkový řetězec */
    NO_TOKEN_1,          /**< Žádný token */
    NO_TOKEN_2,          /**< Žádný token */
    VALID_ANNOT_MAIN,    /**< Validní main anotace */
    DOT,                 /**< . */
    LBRACKET,            /**< ( */
    RBRACKET,            /**< ) */
    COLON,               /**< : */
    SEMICOLON,           /**< ; */
    ASSIGN,              /**< = */
    COMMA,               /**< , */
    INDENT,              /**< odsazení */
    DEDENT,              /**< zpětné odsazení */
    ADD,                 /**< + */
    SUB,                 /**< - */
    MUL,                 /**< * */
    DIV,                 /**< / */
    EQ,                  /**< == */
    NEQ,                 /**< != */
    LT,                  /**< < */
    GT,                  /**< > */
    LTE,                 /**< <= */
    GTE,                 /**< >= */
    EOL,                 /**< Konec řádku */
    EOF,                 /**<  Konec souboru */
    EOL_EOF              /**< Konec řádku a souboru zároveň  */
} lexer_state;

typedef struct Lexer {
    lexer_state state;
    bool line_empty;
    bool tab_on_start;
    bool contains_eol;
    unsigned int line;
    unsigned int comment_depth;
    unsigned int bracket_depth;
    unsigned int indent_count;
    Indent_stack indent_stack;
} Lexer;

Lexer *lexer_init();

/**
 * @brief Funkce implementovaná jako konečný automat (s pár rozšířeními)
 * @return vrací následující token
 */
Token get_next_token(Lexer *lexer);

#endif