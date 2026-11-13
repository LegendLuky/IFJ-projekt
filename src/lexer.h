#ifndef LEXER_H
#define LEXER_H
#include "indent_stack.h"
#include "symtable.h"
#include "token.h"
#include "token_queue.h"
#include <stdbool.h>

/**
 * @brief Struktura pro stavy lexeru
 */
typedef enum {
    // nekoncové stavy
    START,              /**< Počáteční stav */
    INV_ID,             /**< Neplatný identifikátor */
    INV_NUM,            /**< Neplatný zápis čísla */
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
    NOT,                 /**< ! */
    INDENT,              /**< odsazení */
    DEDENT,              /**< zpětné odsazení */
    L_ADD,               /**< + */
    L_SUB,               /**< - */
    L_MUL,               /**< * */
    L_DIV,               /**< / */
    L_EQ,                /**< == */
    L_NEQ,               /**< != */
    L_LT,                /**< < */
    L_GT,                /**< > */
    L_LTE,               /**< <= */
    L_GTE,               /**< >= */
    L_EOL,               /**< Konec řádku */
    L_EOF,               /**<  Konec souboru */
    L_EOL_EOF,           /**< Konec řádku a souboru zároveň  */

    // speicální stav
    MULTIPLE_TOKEN /**< V případě kdy je potřeba uložit více tokenů naráz */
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
    LL_Token_queue token_queue;
    unsigned int lexem_size;
    char *lexem;
    TTable *keyword_table;
} Lexer;

Lexer *lexer_init();

/**
 * @brief Funkce implementovaná jako konečný automat (s pár rozšířeními)
 * @return vrací následující token
 */
Token get_next_token(Lexer *lexer);

int append_char(char **str, char to_be_appended, unsigned int *str_size);

#endif