#ifndef LEXER_H
#define LEXER_H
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
    VALID_ID,
    VALID_INT,
    VALID_INT_ZERO,
    VALID_DOUBLE,
    VALID_DOUBLE_EXP,
    VALID_DOUBLE_SUFFIX,
    VALID_STR,
    VALID_EMPTY_STRING,
    VALID_ML_STR,
    NO_TOKEN_1,
    NO_TOKEN_2,
    VALID_ANNOT_MAIN,
    DOT,
    LBRACKET,
    RBRACKET,
    COLON,
    SEMICOLON,
    ASSIGN,
    COMMA,
    INDENT,
    DEDENT,
    ADD,
    SUB,
    MUL,
    DIV,
    EQ,
    NEQ,
    LT,
    GT,
    LTE,
    GTE,
    EOL,
    EOF,
    EOL_EOF
} lexer_state;

#endif