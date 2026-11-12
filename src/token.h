#ifndef TOKEN_H
#define TOKEN_H

typedef enum {
    // Konec souboru
    TOKEN_EOF,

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

    // Datové typy
    TOKEN_INT,
    TOKEN_DOUBLE,
    TOKEN_STRING,
    TOKEN_UNIT,

    // Identifikátor a literály
    TOKEN_IDENTIFIER,
    TOKEN_INT_LITERAL,
    TOKEN_DOUBLE_LITERAL,
    TOKEN_STRING_LITERAL,

    // Operátory a oddělovače
    TOKEN_MAIN,      // @main
    TOKEN_DOT,       // .
    TOKEN_NOT,       // !
    TOKEN_LBRACKET,  // (
    TOKEN_RBRACKET,  // )
    TOKEN_COLON,     // :
    TOKEN_SEMICOLON, // ;
    TOKEN_ASSIGN,    // =
    TOKEN_COMMA,     // ,
    TOKEN_EOL,       // Konec řádku

    TOKEN_INDENT, // odsazení
    TOKEN_DEDENT, // zpětné odsazení

    // Aritmetické operátory
    TOKEN_ADD, // +
    TOKEN_SUB, // -
    TOKEN_MUL, // *
    TOKEN_DIV, // /

    // Porovnávací operátory
    TOKEN_EQ,  // ==
    TOKEN_NEQ, // !=
    TOKEN_LT,  // <
    TOKEN_GT,  // >
    TOKEN_LTE, // <=
    TOKEN_GTE, // >=

    // Chybové tokeny
    TOKEN_ERROR,
    INDENT_ERROR,
    INTERNAL_ERROR
} TokenType;

typedef struct {
    TokenType type;
    char *value;       // Pro text identifikátorů nebo literálů
    unsigned int line; // řádek, na kterém se token nachází
} Token;

#endif