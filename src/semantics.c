#include "semantics.h"

bool check_type_assignment(data_type target, data_type source) {

    if (target == source) {

        return true;
    }

    if (target == TYPE_DOUBLE && source == TYPE_INT) {

        return true;
    }

    return false;
}

data_type binary_operation_output(data_type first, data_type second,
                                  char operation) {

    if (operation == '+') {

        if (first == TYPE_INT && second == TYPE_INT) {

            return TYPE_INT;
        }

        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {

            return TYPE_DOUBLE;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||

            (first == TYPE_DOUBLE && second == TYPE_INT)) {

            return TYPE_DOUBLE;
        }

        if (first == TYPE_STRING && second == TYPE_STRING) {

            return TYPE_STRING;
        }

        return TYPE_UNKNOWN;
    }

    if (operation == '-' || operation == '*' || operation == '/') {

        if (first == TYPE_INT && second == TYPE_INT) {

            return TYPE_INT;
        }

        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {

            return TYPE_DOUBLE;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||

            (first == TYPE_DOUBLE && second == TYPE_INT)) {

            return TYPE_DOUBLE;
        }

        return TYPE_UNKNOWN;
    }

    return TYPE_UNKNOWN;
}

bool check_relation_operation(data_type first, data_type second,
                              char *operation) {
    // operátory <, <=, >, >=
    if (strcmp(operation, "<") == 0 || strcmp(operation, "<=") == 0 ||
        strcmp(operation, ">") == 0 || strcmp(operation, ">=") == 0) {

        if (first == TYPE_STRING && second == TYPE_STRING) {
            return true;
        }
        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT) ||
            (first == TYPE_INT && second == TYPE_INT) ||
            (first == TYPE_DOUBLE && second == TYPE_DOUBLE)) {
            return true;
        }

        return false;
    }

    // operátory ==, !=
    if (strcmp(operation, "==") == 0 || strcmp(operation, "!=") == 0) {
        if (first == second) {
            return true;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return true;
        }

        return false;
    }

    return false;
}