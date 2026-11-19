/**
 * @file error.h
 *
 * @brief Hlavičkový soubor definující jednotlivé návratové/chybové kódy překladače
 * @author David Jonák (xjonakd00)
 */

#ifndef ERROR_H
#define ERROR_H

/**
 * @brief Enum reprezentující chybový kód
 */
typedef enum {
    // Bez chyby
    ERR_OK = 0, /**< Reprezentuje stav bez chyby */

    // Lexikální analýza
    ERR_LEXICAL = 1, /**< Reprezentuje lexikální chybu */

    // Syntaktická analýza
    ERR_SYNTAX = 2, /**< Reprezentuje syntaktickou chybu */

    // Sémantická analýza
    ERR_SEM_UNDEFINED = 3,    /**< Reprezentuje použití nedefinované funkce, typu proměnné... */
    ERR_SEM_REDEFINITION = 4, /**< Reprezentuje redefinici, typu, proměnné... */
    ERR_SEM_ARGUMENTS = 5,    /**< Reprezentuje nesprávný počet nebo typ argumentů funkce*/
    ERR_SEM_TYPE = 6,         /**< Reprezentuje chybnou typovou kompatibilitu, chybné přiřazení */
    ERR_SEM_IMMUTABLE = 7,    /**< Reprezentuje zápis do nemodifikovatelné proměnné */
    ERR_SEM_OTHER = 10,       /**< Reprezentuje ostatní sémantické chyby */

    // Interní chyba překladače
    ERR_INTERNAL = 99 /**< Reprezentuje interní chybu překladače (nezdařená
                         alokace, chyba v kódu překladače...) */
} ErrorCode;

#endif