#include <stdio.h>
#include <stddef.h>
#include "../src/parser.h"
#include "../src/token.h"

// Mock scanneru pro automatické testy parseru
static Token test_tokens[] = {
    // Prolog
    {.type = TOKEN_IMPORT, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "ifj26"},
    {.type = TOKEN_DOT, .value = NULL},
    {.type = TOKEN_MUL, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // 1. Funkce: def foo(a : Int, b : String) : Int =
    {.type = TOKEN_DEF, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "foo"},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "a"},
    {.type = TOKEN_COLON, .value = NULL},
    {.type = TOKEN_INT, .value = NULL},
    {.type = TOKEN_COMMA, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "b"},
    {.type = TOKEN_COLON, .value = NULL},
    {.type = TOKEN_STRING, .value = NULL},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_COLON, .value = NULL},
    {.type = TOKEN_INT, .value = NULL},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Tělo foo(): if a then ... else ...
    {.type = TOKEN_IF, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "a"},
    {.type = TOKEN_THEN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // IF větev
    {.type = TOKEN_VAL, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "x"},
    {.type = TOKEN_COLON, .value = NULL},
    {.type = TOKEN_INT, .value = NULL},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "10"},
    {.type = TOKEN_EOL, .value = NULL},

    {.type = TOKEN_IDENTIFIER, .value = "x"},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "20"},
    {.type = TOKEN_EOL, .value = NULL},

    // ELSE větev
    {.type = TOKEN_ELSE, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},
    {.type = TOKEN_RETURN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // 2. Funkce: @main def main() =
    {.type = TOKEN_MAIN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},
    {.type = TOKEN_DEF, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "main"},
    {.type = TOKEN_LBRACKET, .value = NULL},
    {.type = TOKEN_RBRACKET, .value = NULL},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Tělo main(): var i = 0
    {.type = TOKEN_VAR, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "i"},
    {.type = TOKEN_ASSIGN, .value = NULL},
    {.type = TOKEN_INT_LITERAL, .value = "0"},
    {.type = TOKEN_EOL, .value = NULL},

    // while i do ...
    {.type = TOKEN_WHILE, .value = NULL},
    {.type = TOKEN_IDENTIFIER, .value = "i"},
    {.type = TOKEN_DO, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Volání funkce uvnitř while
    {.type = TOKEN_IDENTIFIER, .value = "foo"},
    {.type = TOKEN_EOL, .value = NULL},

    {.type = TOKEN_RETURN, .value = NULL},
    {.type = TOKEN_EOL, .value = NULL},

    // Konec souboru
    {.type = TOKEN_EOF, .value = NULL}
};

static size_t token_index = 0;

Token get_next_token(void) {
    return test_tokens[token_index++];
}

Token peek_next_token(void) {
    return test_tokens[token_index];
}

int main(void) {
    int result = parse();
    if (result == 0) {
        printf("SUCCESS: Syntakticka analyza probehla v poradku!\n");
    } else {
        printf("ERROR: Syntakticka chyba! Kod chyby: %d\n", result);
    }

    return result;
}