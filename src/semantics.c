#include "semantics.h"

#include <stdio.h>
#include <stdlib.h>

DataType token_to_data_type(TokenType token) {
    switch(token) {
        case TOKEN_INT:
        case TOKEN_INT_LITERAL:
            return TYPE_INT;
        case TOKEN_DOUBLE:
        case TOKEN_DOUBLE_LITERAL:
            return TYPE_DOUBLE;
        case TOKEN_STRING:
        case TOKEN_STRING_LITERAL:
            return TYPE_STRING;
        case TOKEN_UNIT:
            return TYPE_UNIT;
        default:
            fprintf(stderr, "ERROR: Jako vstup byl očekáván datový typ, ale přišel token: %d\n", token);
            exit(99);
    }
}

MathOp token_to_math_op(TokenType token) {
    switch(token) {
        case TOKEN_ADD:
            return MATH_ADD;
        case TOKEN_SUB:
            return MATH_SUB;
        case TOKEN_MUL:
            return MATH_MUL;
        case TOKEN_DIV:
            return MATH_DIV;
        default:
            fprintf(stderr, "ERROR: Jako vstup byla očekávána matematická operace, ale přišel token: %d\n", token);
            exit(99);
    }
}

RelOp token_to_rel_op(TokenType token) {
    switch(token) {
        case TOKEN_EQ:
            return REL_EQ;
        case TOKEN_NEQ:
            return REL_NEQ;
        case TOKEN_LT:
            return REL_LT;
        case TOKEN_GT:
            return REL_GT;
        case TOKEN_LTE:
            return REL_LTE;
        case TOKEN_GTE:
            return REL_GTE;
        default:
            fprintf(stderr, "ERROR: Jako vstup byla očekávána relační operace, ale přišel token: %d\n", token);
            exit(99);
    }
}


void check_type_assignment(DataType target, DataType source) {
    if (target == source) {
        return;
    }

    if (target == TYPE_DOUBLE && source == TYPE_INT) {
        return;
    }

    fprintf(stderr, "ERROR: Neplatné přiřazení\n");
    exit(3);
}

DataType math_operation_output(DataType first, DataType second, MathOp operation) {

    // Operace +
    if (operation == MATH_ADD) {
        if (first == TYPE_INT && second == TYPE_INT) {
            return TYPE_INT;
        }

        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) || (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return TYPE_DOUBLE;
        }

        if (first == TYPE_STRING && second == TYPE_STRING) {
            return TYPE_STRING;
        }

        fprintf(stderr, "ERROR: Neplatné použití matematické operace\n");
        exit(3);
    }

    // Operace -, *, /
    if (operation == MATH_SUB || operation == MATH_MUL || operation == MATH_DIV) {
        if (first == TYPE_INT && second == TYPE_INT) {
            return TYPE_INT;
        }

        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) || (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return TYPE_DOUBLE;
        }

        fprintf(stderr, "ERROR: Neplatné použití matematické operace\n");
        exit(3);
    }

    fprintf(stderr, "ERROR: Neplatné použití matematické operace\n");
    exit(3);
}

void check_relation_operation(DataType first, DataType second, RelOp operation) {

    // Operace <, <=, >, >=
    if (operation == REL_LT || operation == REL_LTE || operation == REL_GT || operation == REL_GTE) {
        if (first == TYPE_STRING && second == TYPE_STRING) {
            return;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT) ||
            (first == TYPE_INT && second == TYPE_INT) ||
            (first == TYPE_DOUBLE && second == TYPE_DOUBLE)) {
            return;
        }

        fprintf(stderr, "ERROR: Neplatné použití relační operace\n");
        exit(3);
    }

    // Operace ==, !=
    if (operation == REL_EQ || operation == REL_NEQ) {
        if (first == second) {
            return;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return;
        }

        fprintf(stderr, "ERROR: Neplatné použití relační operace\n");
        exit(3);
    }

    fprintf(stderr, "ERROR: Neplatné použití relační operace\n");
    exit(3);
}