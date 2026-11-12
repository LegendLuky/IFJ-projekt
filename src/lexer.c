#include "lexer.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int append_char(char **str, char to_be_appended, unsigned int *str_size) {
    unsigned int current_len = strlen(*str);
    if (current_len >= *str_size - 1) {
        char *temp = realloc(*str, *str_size + 10);
        if (temp == NULL) {
            return ERR_INTERNAL;
        }
        *str = temp;
        *str_size += 10;
    }

    (*str)[current_len] = to_be_appended;
    (*str)[current_len + 1] = '\0';
    return ERR_OK;
}

Lexer *lexer_init() {
    Lexer *lexer = calloc(1, sizeof(Lexer));

    if (lexer == NULL) {
        return NULL;
    }

    if (indent_push(0, &(lexer->indent_stack)) != ERR_OK) {
        free(lexer);
        return NULL;
    }

    lexer->line_empty = true;

    return lexer;
}

Token create_token(TokenType type, char *value, unsigned int line) {
    Token token;
    token.type = type;
    if (value == NULL) {
        token.value = NULL;
    } else {
        token.value = strdup(value);
        if (token.value == NULL) {
            token.type = TOKEN_ERROR;
        }
    }
    token.line = line;
    return token;
}

TokenType which_keyword(char *str) {
    int pos = 0;
    switch (str[pos]) {
        pos++;
    case 'd':
        switch (str[pos]) {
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
        switch (str[pos]) {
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
        pos++;
        switch (str[pos]) {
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
    return INTERNAL_ERROR;
}

Token get_next_token(Lexer *lexer) {
    if (lexer == NULL) {
        return create_token(TOKEN_ERROR, NULL, 0);
    }

    unsigned int str_size = 51;
    char *str = calloc(str_size, sizeof(char));
    if (str == NULL) {
        return create_token(INTERNAL_ERROR, NULL, 0);
    }

    TTable *keyword_table = table_ctor(30);
    if (keyword_table == NULL) {
        return create_token(INTERNAL_ERROR, NULL, 0);
    }

    char *keywords[14] = {"def",    "do",     "Double", "else", "if",  "import", "Int",
                          "return", "String", "then",   "Unit", "val", "var",    "while"};
    unsigned const int keyword_count = sizeof(keywords) / sizeof(keywords[0]);
    for (int i = 0; i < keyword_count; i++) {
        insert_variable(&keyword_table, keywords[i], TYPE_STRING, false);
    }

    while (true) {
        int input = getchar();
        switch (lexer->state) {
        case START:
            str[0] = '\0';

            if (input == '_') {
                lexer->state = INV_ID;
            }

            if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z')) {
                lexer->state = VALID_ID;
            }

            if ('1' <= input && input <= '9') {
                lexer->state = VALID_INT;
            }

            if (input == '0') {
                lexer->state = VALID_INT_ZERO;
            }

            if (input == '.') {
                lexer->state = INV_DOUBLE_0;
            }

            if (input == '@') {
                lexer->state = INV_MAIN_ANNOT_0;
            }

            append_char(&str, input, &str_size);

            break;
        case L_EOF:
            return create_token(TOKEN_EOF, NULL, lexer->line);
            break;
        case L_EOL:
            return create_token(TOKEN_EOL, NULL, lexer->line);
            break;
        case L_EOL_EOF:

            break;
        case DOT:
            return create_token(TOKEN_DOT, NULL, lexer->line);
            break;
        case LBRACKET:
            return create_token(TOKEN_LBRACKET, NULL, lexer->line);
            break;
        case RBRACKET:
            return create_token(TOKEN_RBRACKET, NULL, lexer->line);
            break;
        case COLON:
            return create_token(TOKEN_COLON, NULL, lexer->line);
            break;
        case SEMICOLON:
            return create_token(TOKEN_SEMICOLON, NULL, lexer->line);
            break;
        case ASSIGN:
            return create_token(TOKEN_ASSIGN, NULL, lexer->line);
            break;
        case COMMA:
            return create_token(TOKEN_COMMA, NULL, lexer->line);
            break;
        case INDENT:
            return create_token(TOKEN_INDENT, NULL, lexer->line);
            break;
        case DEDENT:
            return create_token(TOKEN_DEDENT, NULL, lexer->line);
            break;
        case L_ADD:
            return create_token(TOKEN_ADD, NULL, lexer->line);
            break;
        case L_SUB:
            return create_token(TOKEN_SUB, NULL, lexer->line);
            break;
        case L_MUL:
            return create_token(TOKEN_MUL, NULL, lexer->line);
            break;
        case L_DIV:

            break;
        case L_EQ:
            return create_token(TOKEN_EQ, NULL, lexer->line);
            break;
        case L_NEQ:
            return create_token(TOKEN_NEQ, NULL, lexer->line);
            break;
        case L_LT:
            return create_token(TOKEN_LT, NULL, lexer->line);
            break;
        case L_GT:
            return create_token(TOKEN_GT, NULL, lexer->line);
            break;
        case L_LTE:
            return create_token(TOKEN_LTE, NULL, lexer->line);
            break;
        case L_GTE:
            return create_token(TOKEN_GTE, NULL, lexer->line);
            break;
        case INV_MAIN_ANNOT_0:
            if (input == 'm') {
                lexer->state = INV_MAIN_ANNOT_1;
            }
            append_char(&str, input, &str_size);
            break;
        case INV_MAIN_ANNOT_1:
            if (input == 'a') {
                lexer->state = INV_MAIN_ANNOT_2;
            }
            append_char(&str, input, &str_size);
            break;
        case INV_MAIN_ANNOT_2:
            if (input == 'i') {
                lexer->state = INV_MAIN_ANNOT_3;
            }
            append_char(&str, input, &str_size);
            break;
        case INV_MAIN_ANNOT_3:
            if (input == 'n') {
                lexer->state = VALID_ANNOT_MAIN;
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_ANNOT_MAIN:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_MAIN, str, lexer->line);
            break;
        case INV_ID:
            if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z') || ('0' <= input && input <= '9')) {
                lexer->state = VALID_ID;
            } else if (input != '_') {
                return create_token(TOKEN_ERROR, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_ID:
            if (('a' <= input && input <= 'z') || ('A' <= input && input <= 'Z') || ('0' <= input && input <= '9') ||
                (input == '_')) {
                append_char(&str, input, &str_size);
            } else {
                // pokud pro daný vstupní znuk neexistuje přechod
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu

                TokenType type;
                int is_keyword = search_symbol(keyword_table, str); // zjistíme zda se jedná o klíčové slovo

                if (is_keyword == TABLE_ERR_INVALID_ARG) {
                    type = INTERNAL_ERROR;
                } else if (is_keyword == TABLE_ERR_NOT_FOUND) {
                    type = TOKEN_IDENTIFIER;
                } else {
                    type = which_keyword(str); // pokud se jedná o klíčové slovo, vyhodnotíme konkrétní typ
                }

                lexer->state = START;
                return create_token(type, str, lexer->line);
            }
            break;
        case INV_NUM:

            if ('0' <= input && input <= '9') {
                lexer->state = VALID_INT;
            } else if (input != '_') {
                return create_token(TOKEN_ERROR, str, lexer->line);
            }

            append_char(&str, input, &str_size);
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
                return create_token(TOKEN_INT_LITERAL, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_INT_ZERO:
            if (input == '.') {
                lexer->state = INV_DOUBLE_0;
            } else if (input == 'e' || input == 'E') {
                lexer->state = INV_DOUBLE_1;
            } else {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_INT_LITERAL, str, lexer->line);
            }
            break;
        case INV_DOUBLE_0:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE;
            } else {
                return create_token(TOKEN_ERROR, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_DOUBLE:
            if (input == 'e' || input == 'E') {
                lexer->state = INV_DOUBLE_1;
            } else if (input == 'd' || input == 'D') {
                lexer->state = VALID_DOUBLE_SUFFIX;
            } else if (!('0' <= input && input <= '9')) {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_DOUBLE_LITERAL, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case INV_DOUBLE_1:
            if (input == '-' || input == '+') {
                lexer->state = INV_DOUBLE_2;
            } else if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE_EXP;
            } else {
                return create_token(TOKEN_ERROR, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case INV_DOUBLE_2:
            if ('0' <= input && input <= '9') {
                lexer->state = VALID_DOUBLE_EXP;
            } else {
                return create_token(TOKEN_ERROR, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_DOUBLE_EXP:
            if (input == 'd' || input == 'D') {
                lexer->state = VALID_DOUBLE_SUFFIX;
            } else if (!(('0' <= input && input <= '9') || (input == '_'))) {
                ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
                lexer->state = START;
                return create_token(TOKEN_DOUBLE_LITERAL, str, lexer->line);
            }
            append_char(&str, input, &str_size);
            break;
        case VALID_DOUBLE_SUFFIX:
            ungetc(input, stdin); // vrátíme poslední načtený znak do vstupního proudu
            lexer->state = START;
            return create_token(TOKEN_DOUBLE_LITERAL, str, lexer->line);
        }
    }

    table_dtor(&keyword_table);
}