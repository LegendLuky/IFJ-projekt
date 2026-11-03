#include "semantics.h"
#include "ast.h"
#include "error.h"

ErrorCode check_type_assignment(DataType target, DataType source) {
    // Neplatné typy
    if (target == TYPE_NONE || target == TYPE_UNDEFINED ||
        source == TYPE_NONE || source == TYPE_UNDEFINED) {
        return ERR_SEM_TYPE;
    }

    if (target == source) {
        return ERR_OK;
    }

    if (target == TYPE_DOUBLE && source == TYPE_INT) {
        return ERR_OK;
    }

    return ERR_SEM_TYPE;
}

DataType math_operation_output(DataType first, DataType second,
                               AstOp operation) {

    // Operace + pro string
    if (operation == OP_ADD &&
        (first == TYPE_STRING && second == TYPE_STRING)) {
        return TYPE_STRING;
    }

    // Všechny binární arit. operace pro int a double
    if (operation == OP_ADD || operation == OP_SUB || operation == OP_MUL ||
        operation == OP_DIV) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return TYPE_INT;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return TYPE_DOUBLE;
        }

        return TYPE_UNDEFINED;
    }

    return TYPE_UNDEFINED;
}

ErrorCode check_relation_operation(DataType first, DataType second,
                                   AstOp operation) {
    if (first == TYPE_NONE || first == TYPE_UNDEFINED || second == TYPE_NONE ||
        second == TYPE_UNDEFINED) {
        return ERR_SEM_TYPE;
    }

    // Operace <, <=, >, >=
    if (operation == OP_LT || operation == OP_LTE || operation == OP_GT ||
        operation == OP_GTE) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return ERR_OK;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return ERR_OK;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return ERR_OK;
        }

        // string a string
        if (first == TYPE_STRING && second == TYPE_STRING) {
            return ERR_OK;
        }

        return ERR_SEM_TYPE;
    }

    // Operace ==, !=
    if (operation == OP_EQ || operation == OP_NEQ) {
        if (first == second) {
            return ERR_OK;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return ERR_OK;
        }

        return ERR_SEM_TYPE;
    }

    return ERR_SEM_TYPE;
}

DataType unary_operation_output(DataType operand, AstOp operation) {
    if (operation == OP_UMINUS) {
        if (operand == TYPE_INT || operand == TYPE_DOUBLE) {
            return operand;
        }
        return TYPE_UNDEFINED;
    }
    return TYPE_UNDEFINED;
}