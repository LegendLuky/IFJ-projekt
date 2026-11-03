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