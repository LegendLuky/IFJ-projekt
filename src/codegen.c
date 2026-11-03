#include "codegen.h"

void cg_generate_header() {
    printf(".IFJcode26\n");
    printf("JUMP $$main\n");
}

void cg_generate_main_start() {
    printf("LABEL $$main\n");
    printf("CREATEFRAME\n");
    printf("PUSHFRAME\n");
}

void cg_generate_main_end() {
    printf("POPFRAME\n");
    printf("CLEARS\n");
    printf("EXIT int@0\n");
}

void cg_print_int(int value) {
    printf("WRITE int@%d\n", value);
}

void cg_print_double(double value) {
    printf("WRITE float@%a\n", value);
}

void cg_print_string(const char *str) {
    printf("WRITE string@%s\n", str);
}

void cg_print_var(const char *var_name) {
    printf("WRITE LF@%s\n", var_name);
}

void cg_var_declare(const char *var_name) {
    printf("DEFVAR LF@%s\n", var_name);
}

void cg_assign_int(const char *var_name, int value) {
    printf("MOVE LF@%s int@%d\n", var_name, value);
}

void cg_assign_double(const char *var_name, double value) {
    printf("MOVE LF@%s float@%a\n", var_name, value);
}

void cg_assign_string(const char *var_name, const char *str) {
    printf("MOVE LF@%s string@%s\n", var_name, str);
}

void cg_assign_var(const char *target_var, const char *source_var) {
    printf("MOVE LF@%s LF@%s\n", target_var, source_var);
}