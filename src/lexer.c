/**
 * @file lexer.c
 *
 * @brief Hlavní soubor implmenetující lexikální analyzátor
 * @author Lukáš Zwetz (xzwetzl00)
 */
#define _POSIX_C_SOURCE 200809L // kvůli používání strdup
#include "lexer.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ############################################################
// #                                                          #
// #                 PROTOTYPY STATIC FUNKCÍ                  #
// #                                                          #
// ############################################################

/**
 * @brief Vytvoří hotový token
 * @param type Konkrétní druh tokenu
 * @param *value Aktuální lexém (pouze u klíčových slov/identifikátorů a čísel)
 * @param line Aktuánlí řádek, na kterém se token nachází
 * @return Hotový konkrétní token (případně chybový)
 */
static Token create_token(TokenType type, char *value, unsigned int line);

/**
 * @brief Pomocná funkce pro určení konkrétního klíčového slova
 * @param *str Lexém, u kterého se jedná o klíčové slovo
 * @return Konkrétní druh tokenu daného klíčového slova
 */
static TokenType which_keyword(char *str);

/**
 * @brief Funkce pro rozpoznání platné escape sekvence
 * @param input Znak po zpětném lomítku u sekvence (např. \t = t)
 * @param *resolved Konkrétní rozpoznaný znak ekvivalentní k dané sekvenci (např. \t = tabulátor)
 * @return true pokud byla zadaná escape sekvence platná, jinak false
 */
static bool is_valid_escape_sequence(char input, char *resolved);

/**
 * @brief Připojí znak na konec řetězce (případně zvětší pokud dosáhne řetězec své maximální délky)
 * @param **str Adresa řetězce, ke kterému se připojí znak
 * @param to_be_appended Znak, který se připojí na konec řetězce
 * @param *str_size Maximální velikost řetězce (dynamická)
 * @return Při úspěšném připojení (případně realokace řetězce) ERR_OK, jinak ERR_INTERNAL
 */
static int append_char(char **str_addr, char to_be_appended, unsigned int *str_size);

// ############################################################
// #                                                          #
// #              IMPLEMENTACE STATIC FUNKCÍ                  #
// #                                                          #
// ############################################################

static Token create_token(TokenType type, char *value, unsigned int line) {

    Token token;
    token.type = type;

    if (value == NULL) {
        token.value = NULL;
    } else {
        token.value = strdup(value);

        if (token.value == NULL) {
            token.type = INTERNAL_ERROR;
        }
    }

    token.line = line;
    return token;
}

static TokenType which_keyword(char *str) {

    if (str != NULL) {

        switch (str[0]) {
            // porovnáváme klíčová slova podle společného prefixu, následně podle prvního neshodného znaku
        case 'd':
            switch (str[1]) {
            case 'e':
                return TOKEN_DEF;
            case 'o':
                return TOKEN_DO;
            }
            break;

        case 'D':
            return TOKEN_DOUBLE;
        case 'e':
            return TOKEN_ELSE;

        case 'i':
            switch (str[1]) {
            case 'f':
                return TOKEN_IF;
            case 'm':
                return TOKEN_IMPORT;
            }
            break;

        case 'I':
            return TOKEN_INT;
        case 'r':
            return TOKEN_RETURN;
        case 'S':
            return TOKEN_STRING;
        case 't':
            return TOKEN_THEN;
        case 'U':
            return TOKEN_UNIT;

        case 'v':
            switch (str[2]) {
            case 'l':
                return TOKEN_VAL;
            case 'r':
                return TOKEN_VAR;
            }
            break;

        case 'w':
            return TOKEN_WHILE;

        default:
            return INTERNAL_ERROR;
        }
    }

    return INTERNAL_ERROR;
}

static bool is_valid_escape_sequence(char input, char *resolved) {

    switch (input) {
    case 'n':
        *resolved = '\n';
        return true;
    case 't':
        *resolved = '\t';
        return true;
    case 'r':
        *resolved = '\r';
        return true;
    case '\\':
        *resolved = '\\';
        return true;
    case '"':
        *resolved = '"';
        return true;
    // pokud nebyla žádná shoda, jedná se o neplatnou escape sekvenci
    default:
        return false;
    }
}

static int append_char(char **str_addr, char to_be_appended, unsigned int *str_size) {

    if (str_addr == NULL || *str_addr == NULL || str_size == NULL) {
        return ERR_INTERNAL;
    }

    char *str = *str_addr; // vytvoříme si alias, pro jednodušší odkazování

    unsigned int current_len = (unsigned int)strlen(str); // uložíme si délku aktuálního lexému

    if (current_len >= *str_size - 1) { // pokud délka lexému dosáhla maximální velikosti

        char *temp = realloc(str, *str_size + 10);

        if (temp == NULL) {
            return ERR_INTERNAL;
        }

        // pokud se realloc povedl
        *str_addr = temp; // přepojíme ukazatel
        str = temp;       // přepojíme také alias
        *str_size += 10;  // přepíšeme maximální velikost
    }

    str[current_len] = to_be_appended; // připojíme znak
    str[current_len + 1] = '\0';       // za něj přidáme ukončující znak
    return ERR_OK;
}

// ############################################################
// #                                                          #
// #              IMPLEMENTACE VEŘEJNÝCH FUNKCÍ               #
// #                                                          #
// ############################################################

Lexer *lexer_init() {
    Lexer *lexer = calloc(1, sizeof(Lexer));

    if (lexer == NULL) {
        return NULL;
    }

    lexer->lexem_size = 51; // bereme 50 + 1 znaků kvůli ukončujícímu znaku '\0'
    lexer->line_empty = true;
    lexer->line = 1;

    if (indent_push(0, &(lexer->indent_stack)) != ERR_OK) { // začínáme na nulovém odsazení
        free(lexer);
        return NULL;
    }

    lexer->lexem = calloc(lexer->lexem_size, sizeof(char));

    if (lexer->lexem == NULL) {
        indent_stack_cleanup(&(lexer->indent_stack));
        free(lexer);
        return NULL;
    }

    lexer->keyword_table = table_ctor(31); // alokujeme 31 místo pouze potřebných 14, aby nenastaly hash kolize

    if (lexer->keyword_table == NULL) {
        indent_stack_cleanup(&(lexer->indent_stack));
        free(lexer->lexem);
        free(lexer);
        return NULL;
    }

    char *keywords[14] = {"def",    "do",     "Double", "else", "if",  "import", "Int",
                          "return", "String", "then",   "Unit", "val", "var",    "while"};

    unsigned const int keyword_count = sizeof(keywords) / sizeof(keywords[0]);

    for (unsigned int i = 0; i < keyword_count; i++) {

        int check = insert_variable(&(lexer->keyword_table), keywords[i], TYPE_STRING, false);

        if (check < TABLE_OK) {
            indent_stack_cleanup(&(lexer->indent_stack));
            free(lexer->lexem);
            table_dtor(&(lexer->keyword_table));
            free(lexer);
            return NULL;
        }
    }

    return lexer;
}

void lexer_cleanup(Lexer **lexer_addr) {

    if (lexer_addr == NULL || *lexer_addr == NULL) {
        return;
    }

    Lexer *lexer = *lexer_addr; // vytvoříme si alias pro jednodušší odkazování

    indent_stack_cleanup(&(lexer->indent_stack)); // vyčistíme zásobník odsazení
    token_queue_cleanup(&(lexer->token_queue));   // vyčistíme frontu tokenů

    free(lexer->lexem); // uvolníme paměť ukládaného lexému
    lexer->lexem = NULL;

    table_dtor(&(lexer->keyword_table)); // vyčistíme tabulku klíčových slov

    free(lexer); // nakonec uvolníme samotný lexer
    *lexer_addr = NULL;
}

Token get_next_token(Lexer *lexer) {

    if (lexer == NULL) {
        return create_token(INTERNAL_ERROR, NULL, 0);
    }

    while (true) {
        int input = getchar();
        int check = ERR_OK;

        switch (lexer->state) {
        case START:

            if (!(0 <= input && input <= 127) && input != EOF) {
                // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii znak i tak přidáme,
                // pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            lexer->lexem[0] = '\0'; // v počátečním stavu si vždy vyprázdníme buffer pro ukládání lexému

            if (lexer->line_empty && input != '/' && input != ' ' && input != '\t' && input != '\n' && input != EOF) {
                // jakmile se načte první nebílý znak, vyhodnotí se nejdříve odsazení
                ungetc(input, stdin);
                lexer->line_empty = false;
                lexer->state = NON_EMPTY_LINE_INV;
                break;
            }

            switch (input) {
            case '\t':
                if (lexer->line_empty) {
                    lexer->tab_on_start = true; // kontrola pro tab na začátku potenciálně neprázdného řádku
                }
                break;

            case ' ':
                if (lexer->line_empty) {
                    lexer->indent_count++; // počítání odsazení pro porvnání aktuální úrovně
                }
                break;

            case '_':
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                lexer->state = INV_ID;
                break;

            case '0':
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                lexer->state = VALID_INT_ZERO;
                break;

            case '.':
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                lexer->state = DOT;
                break;

            case '@':
                lexer->state = INV_MAIN_ANNOT_0;
                break;

            case '"':
                lexer->state = INV_STR_0;
                break;

            case '\n':
                lexer->state = L_EOL;
                break;

            case EOF:
                ungetc(input, stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor
                lexer->state = L_EOF;
                break;

            case ';':
                return create_token(TOKEN_SEMICOLON, NULL, lexer->line);

            case ':':
                return create_token(TOKEN_COLON, NULL, lexer->line);

            case ',':
                return create_token(TOKEN_COMMA, NULL, lexer->line);

            case '(':
                lexer->bracket_depth++;
                return create_token(TOKEN_LBRACKET, NULL, lexer->line);

            case ')':
                if (lexer->bracket_depth > 0) {
                    lexer->bracket_depth--;
                }
                return create_token(TOKEN_RBRACKET, NULL, lexer->line);

            case '+':
                return create_token(TOKEN_ADD, NULL, lexer->line);

            case '-':
                return create_token(TOKEN_SUB, NULL, lexer->line);

            case '*':
                return create_token(TOKEN_MUL, NULL, lexer->line);

            case '/':
                lexer->state = L_DIV;
                break;
            case '=':
                lexer->state = ASSIGN;
                break;
            case '!':
                lexer->state = NOT;
                break;
            case '<':
                lexer->state = L_LT;
                break;
            case '>':
                lexer->state = L_GT;
                break;

            default:
                if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z')) {

                    check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                    if (check != ERR_OK) {
                        fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                        return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                    }
                    lexer->state = VALID_ID;

                } else if ('1' <= input && input <= '9') {

                    check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                    if (check != ERR_OK) {
                        fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                        return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                    }
                    lexer->state = VALID_INT;

                } else {
                    // pokud jsme došli až sem, neexistuje pro daný vstup přechod a tudíž se jedná o nepodporvaný znak
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                }
                break;
            }

            break;

        case L_EOF:
            lexer->indent_count = 0;
            if (lexer->indent_count < lexer->indent_stack.top->value) {
                ungetc(input, stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor
                lexer->state = DEDENT;
                break;
            }
            return create_token(TOKEN_EOF, NULL, lexer->line);

        case L_EOL:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->tab_on_start = false;
            lexer->indent_count = 0;
            lexer->state = START;

            if (!(lexer->line_empty) &&
                lexer->bracket_depth ==
                    0) { // na prázdném řádku nebo mezi závorkami se konec řádku chová jako bílý znak
                lexer->line_empty = true;
                return create_token(TOKEN_EOL, NULL, lexer->line++);
            }

            lexer->line_empty = true;
            lexer->line++;
            break;

        case L_EOL_EOF:
            if (lexer->line_empty) {
                return create_token(TOKEN_EOF, NULL, lexer->line);
            } else {
                ungetc(input, stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor
                lexer->state = L_EOF;
                return create_token(TOKEN_EOL, NULL, lexer->line);
            }
            break;

        case ASSIGN:
            lexer->state = START;
            if (input == '=') {
                return create_token(TOKEN_EQ, NULL, lexer->line);
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                return create_token(TOKEN_ASSIGN, NULL, lexer->line);
            }

        case INDENT:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            indent_push(lexer->indent_count, &(lexer->indent_stack));
            lexer->indent_count = 0;
            lexer->state = START;
            return create_token(TOKEN_INDENT, NULL, lexer->line);

        case DEDENT:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            Token dedent = create_token(TOKEN_DEDENT, NULL, lexer->line);

            while (lexer->indent_count < lexer->indent_stack.top->value) {
                // generujeme tolik DEDENT tokenů o kolik úrovní odsazení se aktuálně vracíme
                indent_pop(&(lexer->indent_stack));
                token_enqueue(dedent, &(lexer->token_queue));
            }

            if (lexer->indent_count > lexer->indent_stack.top->value) {
                // poklud jsme nyní na vrcholu zásobníku narazili na menší odsazení než je aktuální, jedná se o
                // uzavírání bloku, který nebyl nikdy otevřen
                return create_token(INDENT_ERROR, NULL, lexer->line);
            }

            if (lexer->token_queue.first == lexer->token_queue.last) {
                // pokud jsme vrátili pouze jeden DEDENT, můžeme ho vrátit rovnou zde
                token_dequeue(&(lexer->token_queue));
                lexer->state = START;
                return create_token(TOKEN_DEDENT, NULL, lexer->line);
            } else {
                lexer->state = MULTIPLE_TOKEN;
            }
            break;

        case L_DIV:
            if (input == '/') {
                lexer->state = MID_COMM;
            } else if (input == '*') {
                lexer->comment_depth++;
                lexer->state = MID_ML_COMM_0;
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->line_empty = false;
                lexer->state = START;
                return create_token(TOKEN_DIV, NULL, lexer->line);
            }
            break;

        case NOT:
            lexer->state = START;
            if (input == '=') {
                return create_token(TOKEN_NEQ, NULL, lexer->line);
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                return create_token(TOKEN_NOT, NULL, lexer->line);
            }

        case L_LT:
            lexer->state = START;
            if (input == '=') {
                return create_token(TOKEN_LTE, NULL, lexer->line);
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                return create_token(TOKEN_LT, NULL, lexer->line);
            }

        case L_GT:
            lexer->state = START;
            if (input == '=') {
                return create_token(TOKEN_GTE, NULL, lexer->line);
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                return create_token(TOKEN_GT, NULL, lexer->line);
            }

        case INV_MAIN_ANNOT_0:
            if (input == 'm') {
                lexer->state = INV_MAIN_ANNOT_1;
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_MAIN_ANNOT_1:
            if (input == 'a') {
                lexer->state = INV_MAIN_ANNOT_2;
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_MAIN_ANNOT_2:
            if (input == 'i') {
                lexer->state = INV_MAIN_ANNOT_3;
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_MAIN_ANNOT_3:
            if (input == 'n') {
                lexer->state = VALID_ANNOT_MAIN;
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_ANNOT_MAIN:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_MAIN, lexer->lexem, lexer->line);
            break;

        case INV_ID:
            if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z') || ('0' <= input && input <= '9')) {
                lexer->state = VALID_ID;
            } else if (input != '_') {
                lexer->state = START;
                return create_token(TOKEN_UNDERSCORE, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_ID:
            if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z') || ('0' <= input && input <= '9') ||
                (input == '_')) {

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

            } else {
                // pokud pro daný vstupní znak neexistuje přechod
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu

                TokenType type;
                int is_keyword =
                    search_symbol(lexer->keyword_table, lexer->lexem); // zjistíme zda se jedná o klíčové slovo

                if (is_keyword == TABLE_ERR_INVALID_ARG) {
                    type = INTERNAL_ERROR;
                } else if (is_keyword == TABLE_ERR_NOT_FOUND) {
                    type = TOKEN_IDENTIFIER;
                } else {
                    type = which_keyword(lexer->lexem); // pokud se jedná o klíčové slovo, vyhodnotíme konkrétní typ
                }

                lexer->state = START;
                return create_token(type, lexer->lexem, lexer->line);
            }
            break;

        case INV_NUM:

            if ('0' <= input && input <= '9') {
                lexer->state = VALID_INT;
            } else if (input != '_') {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_INT:

            if (input == '_') {
                lexer->state = INV_NUM;
            } else if (input == '.') {
                lexer->state = INV_DOUBLE_0;
            } else if (input == 'e' || input == 'E') {
                lexer->state = INV_DOUBLE_1;
            } else if (!('0' <= input && input <= '9')) {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_INT_LITERAL, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_INT_ZERO:
            if (input == '.') {
                lexer->state = INV_DOUBLE_0;

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

            } else if (input == 'e' || input == 'E') {
                lexer->state = INV_DOUBLE_1;

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

            } else if (('0' <= input && input <= '9') || input == '_') {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);

            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_INT_LITERAL, lexer->lexem, lexer->line);
            }
            break;

        case DOT:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE;
            } else {
                ungetc(input, stdin);
                lexer->state = START;
                return create_token(TOKEN_DOT, NULL, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_DOUBLE:
            if (input == '_') {
                lexer->state = INV_DOUBLE_3;
            } else if (input == 'e' || input == 'E') {
                lexer->state = INV_DOUBLE_1;
            } else if (input == 'd' || input == 'D') {
                lexer->state = VALID_DOUBLE_SUFFIX;
            } else if (!('0' <= input && input <= '9')) {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_DOUBLE_LITERAL, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_DOUBLE_3:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE;
            } else if (input != '_') {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_DOUBLE_0:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE;
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_DOUBLE_1:
            if (input == '-' || input == '+') {
                lexer->state = INV_DOUBLE_2;
            } else if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE_EXP;
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case INV_DOUBLE_2:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE_EXP;
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_DOUBLE_EXP:

            if (input == '_') {
                lexer->state = INV_DOUBLE_3;
            } else if (input == 'd' || input == 'D') {
                lexer->state = VALID_DOUBLE_SUFFIX;
            } else if (!('0' <= input && input <= '9')) {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_DOUBLE_LITERAL, lexer->lexem, lexer->line);
            }

            check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
            if (check != ERR_OK) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case VALID_DOUBLE_SUFFIX:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_DOUBLE_LITERAL, lexer->lexem, lexer->line);

        case INV_STR_0:
            if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }

            if (input == '"') {
                lexer->state = VALID_EMPTY_STRING;
            } else if (input == '\\') {
                lexer->state = INV_STR_2;
            } else if (input == '\n' || input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else {
                lexer->state = INV_STR_1;
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;

        case VALID_EMPTY_STRING:
            if (input == '"') {
                lexer->state = INV_ML_STR_0;
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_STRING_LITERAL, lexer->lexem, lexer->line);
            }
            break;

        case INV_ML_STR_0:
            if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }

            if (input == '"') {
                lexer->state = INV_ML_STR_1;
            } else {
                if (input == '\n') {
                    lexer->line++;
                }

                if (input == EOF) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;

        case INV_ML_STR_1:
        if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }
            if (input == '"') {
                lexer->state = INV_ML_STR_2;
            } else {
                lexer->state = INV_ML_STR_0;

                if (input == '\n') {
                    lexer->line++;
                }

                if (input == EOF) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), '"', &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;
        case INV_ML_STR_2:
            if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }

            if (input == '"') {
                lexer->state = VALID_ML_STR;
            } else {
                lexer->state = INV_ML_STR_0;

                if (input == '\n') {
                    lexer->line++;
                }

                if (input == EOF) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), '"', &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), '"', &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;

        case VALID_ML_STR:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_STRING_LITERAL, lexer->lexem, lexer->line);

        case INV_STR_2: {
            char resolved;
            bool valid = is_valid_escape_sequence(input, &resolved);

            if (valid) {
                lexer->state = INV_STR_3;
                check = append_char(&(lexer->lexem), resolved, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }

            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;
        }

        case INV_STR_3:
            if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }

            if (input == '"') {
                lexer->state = VALID_STR;
            } else if (input == '\\') {
                lexer->state = INV_STR_2;
            } else if (input == '\n' || input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else {
                lexer->state = INV_STR_1;

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;

        case INV_STR_1:
            if (!(0 <= input && input <= 127) &&
                input != EOF) { // pokud přečtený znak má hodnotu mimo 0-127, jedná se o znak mimo standardní ascii
                // znak i tak přidáme, pro snazší nalezení chyby při ladění
                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
                ;
            }

            if (input == '"') {
                lexer->state = VALID_STR;
            } else if (input == '\\') {
                lexer->state = INV_STR_2;
            } else if (input == '\n' || input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else {

                check = append_char(&(lexer->lexem), input, &(lexer->lexem_size));
                if (check != ERR_OK) {
                    fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                    return create_token(INTERNAL_ERROR, lexer->lexem, lexer->line);
                }
            }
            break;

        case VALID_STR:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_STRING_LITERAL, lexer->lexem, lexer->line);
            break;

        case MID_COMM:
            if (input == '\n') {
                lexer->state = L_EOL;
            } else if (input == EOF) {
                ungetc(input, stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor
                lexer->state = L_EOF;
            }
            break;

        case MID_ML_COMM_0:
            if (input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else if (input == '\n') {
                lexer->line++;
                lexer->contains_eol = true;
            } else if (input == '/') {
                lexer->state = MID_ML_COMM_1;
            } else if (input == '*') {
                lexer->state = MID_ML_COMM_2;
            }
            break;

        case MID_ML_COMM_1:
            if (input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else if (input == '\n') {
                lexer->line++;
                lexer->contains_eol = true;
            } else if (input == '*') {
                lexer->comment_depth++;
            }
            if (input != '/') {
                lexer->state = MID_ML_COMM_0;
            }
            break;

        case MID_ML_COMM_2:
            if (input == EOF) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else if (input == '\n') {
                lexer->line++;
                lexer->contains_eol = true;
                lexer->state = MID_ML_COMM_0;
            } else if (input == '/') {

                if (lexer->comment_depth > 0) {
                    lexer->comment_depth--;
                }
                lexer->state = MID_ML_COMM_3;
            } else if (input != '*') {
                lexer->state = MID_ML_COMM_0;
            }
            break;

        case MID_ML_COMM_3:
            if (lexer->comment_depth > 0) {
                lexer->state = MID_ML_COMM_0;
            } else if (lexer->comment_depth == 0) {
                lexer->state = NO_TOKEN_1;
            }
            ungetc(input, stdin); // zde se znakem nijak nepracujeme, proto ho musíme vrátit do vstupního proudu
            break;

        case NO_TOKEN_1:
            if (lexer->contains_eol) {
                lexer->state = ONLY_WS;
            } else {
                lexer->state = START;
            }
            ungetc(input, stdin); // zde se znakem nijak nepracujeme, proto ho musíme vrátit do vstupního proudu
            break;

        case ONLY_WS:
            if (input == '\n') {
                lexer->state = L_EOL;
            } else if (input == EOF) {
                ungetc(input,
                       stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor

                lexer->state = L_EOL_EOF;
            } else if (input == '/') {
                lexer->state = ONLY_WS_1;
            } else if (!(input == '\t' || input == ' ')) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }

            lexer->contains_eol = false;
            break;

        case ONLY_WS_1:
            if (input == '/') {
                lexer->state = ONLY_WS_2;
            } else {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            }
            break;

        case ONLY_WS_2:
            if (input == '\n') {
                lexer->state = L_EOL;
            } else if (input == EOF) {
                ungetc(input, stdin); // vrátíme EOF do vstupního proudu abychom nečetli mimo soubor
                lexer->state = L_EOL_EOF;
            }
            break;

        case NON_EMPTY_LINE_INV:
            if (lexer->tab_on_start) {
                fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                return create_token(TOKEN_ERROR, lexer->lexem, lexer->line);
            } else {

                ungetc(input, stdin);
                if (lexer->bracket_depth > 0) {

                    if ((lexer->indent_count < lexer->indent_stack.top->value) ||
                        (lexer->indent_count == lexer->indent_stack.top->value && input != ')')) {
                        fprintf(stderr, "Chyba u lexému: %s\n", lexer->lexem);
                        return create_token(INDENT_ERROR, lexer->lexem, lexer->line);
                    }
                    lexer->indent_count = 0;
                    lexer->state = START;

                } else if (lexer->indent_count > lexer->indent_stack.top->value) {
                    lexer->state = INDENT;

                } else if (lexer->indent_count == lexer->indent_stack.top->value) {
                    lexer->indent_count = 0;
                    lexer->state = START;

                } else {
                    lexer->state = DEDENT;
                }
            }
            break;

        case MULTIPLE_TOKEN:
            ungetc(input, stdin);
            if (lexer->token_queue.first == lexer->token_queue.last) { // pokud se jedná o poslední token
                lexer->state = START;
            }

            Token token = lexer->token_queue.last->token;
            token_dequeue(&(lexer->token_queue));

            return token;
        }
    }
}