/**
 * @file token.h
 *
 * @brief Hlavičkový soubor definující strukturu tokenu
 * @author Lukáš Zwetz (xzwetzl00), Ondřej Švorčík (xsvorco00)
 */

#ifndef TOKEN_H
#define TOKEN_H

/**
 * @brief Výčet všech typů tokenů pro lexikální analyzátor
 */
typedef enum {
    // Konec souboru
    TOKEN_EOF, /**< Konec souboru (End of File) */

    // Klíčová slova
    TOKEN_IMPORT, /**< Klíčové slovo "import" */
    TOKEN_DEF,    /**< Klíčové slovo "def" pro definici funkce */
    TOKEN_VAL,    /**< Klíčové slovo "val" pro deklaraci neměnné proměnné */
    TOKEN_VAR,    /**< Klíčové slovo "var" pro deklaraci proměnné */
    TOKEN_IF,     /**< Klíčové slovo "if" */
    TOKEN_ELSE,   /**< Klíčové slovo "else" */
    TOKEN_THEN,   /**< Klíčové slovo "then" */
    TOKEN_WHILE,  /**< Klíčové slovo "while" */
    TOKEN_DO,     /**< Klíčové slovo "do" */
    TOKEN_RETURN, /**< Klíčové slovo "return" */

    // Datové typy
    TOKEN_INT,    /**< Datový typ "Int" */
    TOKEN_DOUBLE, /**< Datový typ "Double" */
    TOKEN_STRING, /**< Datový typ "String" */
    TOKEN_UNIT,   /**< Datový typ "Unit" */

    // Identifikátor a literály
    TOKEN_IDENTIFIER,     /**< Identifikátor (jméno proměnné nebo funkce) */
    TOKEN_INT_LITERAL,    /**< Celočíselný literál */
    TOKEN_DOUBLE_LITERAL, /**< Desetinný literál */
    TOKEN_STRING_LITERAL, /**< Řetězcový literál */

    // Operátory a oddělovače
    TOKEN_MAIN,       /**< Speciální anotace "@main" pro hlavní funkci */
    TOKEN_DOT,        /**< Tečka "." pro import balíčku */
    TOKEN_NOT,        /**< Vykřičník "!" pro negaci výrazu */
    TOKEN_LBRACKET,   /**< Otevírací závorka */
    TOKEN_RBRACKET,   /**< Uzavírací závorka */
    TOKEN_COLON,      /**< Dvojtečka ":" pro určení typu */
    TOKEN_SEMICOLON,  /**< Středník ";" oddělovač příkazů */
    TOKEN_ASSIGN,     /**< Operátor přiřazení "=" */
    TOKEN_COMMA,      /**< Čárka "," pro oddělení parametrů */
    TOKEN_UNDERSCORE, /**< Podtržítko "_" samotné mimo identifikátory nebo čísla */
    TOKEN_EOL,        /**< Konec řádku (End of Line) */

    // Aritmetické operátory
    TOKEN_ADD, /**< Operátor sčítání "+" */
    TOKEN_SUB, /**< Operátor odčítání "-" */
    TOKEN_MUL, /**< Operátor násobení "*" */
    TOKEN_DIV, /**< Operátor dělení "/" */

    // Porovnávací operátory
    TOKEN_EQ,  /**< Relační operátor rovnosti "==" */
    TOKEN_NEQ, /**< Relační operátor nerovnosti "!=" */
    TOKEN_LT,  /**< Relační operátor menší než "<" */
    TOKEN_GT,  /**< Relační operátor větší než ">" */
    TOKEN_LTE, /**< Relační operátor menší nebo rovno než "<=" */
    TOKEN_GTE, /**< Relační operátor větší nebo rovno než ">=" */

    // Odsazení
    TOKEN_INDENT, /**< Zvýšení úrovně odsazení */
    TOKEN_DEDENT, /**< Snížení úrovně odsazení */

    // Chybové stavy z lexeru
    TOKEN_ERROR,    /**< Chyba v tokenu == lexikální chyba */
    INDENT_ERROR,   /**< Chyba v odsazení == syntaktická chyba */
    INTERNAL_ERROR, /**< Interní chyba překladače nastalá v lexeru */

    // Interní token pouze pro precedenční parser
    TOKEN_SUB_UNARY /**< Unární operace minus */
} TokenType;

/**
 * @brief Struktura reprezentující jeden token načtený scannerem
 */
typedef struct {
    TokenType type;    /**< Přesný typ tokenu */
    char *value;       /**< Textová hodnota pro identifikátory nebo literály */
    unsigned int line; /**< Číslo řádku ve zdrojovém kódu na kterém se token nachází */
} Token;

#endif
