#ifndef ERROR_H
#define ERROR_H

typedef enum {
    // Bez chyby
    ERR_OK = 0,

    // Lexikální analýza
    ERR_LEXICAL = 1,

    // Syntaktická analýza
    ERR_SYNTAX = 2,

    // Sémantická analýza
    ERR_SEM_UNDEFINED = 3,    // použití nedefinované funkce, typu proměnné...
    ERR_SEM_REDEFINITION = 4, // nepovolená redefinice, typu, proměnné...
    ERR_SEM_ARGUMENTS = 5,    // nesprávný počet nebo typ argumentů funkce
    ERR_SEM_TYPE = 6,         // chybná typová kompatibilita, přiřazení
    ERR_SEM_IMMUTABLE = 7,    // zápis do nemodifikovatelné proměnné
    ERR_SEM_OTHER = 10,       // ostatní sémantické chyby

    // Interní chyba překladače
    ERR_INTERNAL = 99
} ErrorCode;

#endif