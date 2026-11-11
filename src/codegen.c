#include "codegen.h"
#include <string.h>
#include <stdlib.h>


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

// Vkládání hodnot na vrchol zásobníku 
void cg_push_int(int value) {
    printf("PUSHS int@%d\n", value);
}

void cg_push_double(double value) {
    printf("PUSHS float@%a\n", value);
}

void cg_push_string(const char *str) {
    printf("PUSHS string@%s\n", str);
}

void cg_push_var(const char *var_name) {
    printf("PUSHS LF@%s\n", var_name);
}

void cg_push_nil() {
    printf("PUSHS nil@nil\n");
}

// Vyjmutí výsledku výrazu ze zásobníku do cílové proměnné 
void cg_pops_var(const char *var_name) {
    printf("POPS LF@%s\n", var_name);
}

// Základní aritmetika 
void cg_adds() {
    printf("ADDS\n");
}

void cg_subs() {
    printf("SUBS\n");
}

void cg_muls() {
    printf("MULS\n");
}

void cg_divs() {
    printf("DIVS\n");
}

void cg_idivs() {
    printf("IDIVS\n");
}

// Relační operátory
void cg_eqs() {
    printf("EQS\n");
}

void cg_neqs() {
    printf("EQS\n");
    printf("NOTS\n");
}

void cg_lts() {
    printf("LTS\n");
}

void cg_gts() {
    printf("GTS\n");
}

void cg_lteqs() {
    printf("GTS\n");
    printf("NOTS\n");
}

void cg_gteqs() {
    printf("LTS\n");
    printf("NOTS\n");
}

// Převod z celočíselné hodnoty na desetinnou 
void cg_int2floats() {
    printf("INT2FLOATS\n");
}

void cg_label(const char *label_name) {
    printf("LABEL %s\n", label_name);
}

void cg_jump(const char *label_name) {
    printf("JUMP %s\n", label_name);
}

void cg_jump_if_true(const char *label_name) {
    printf("PUSHS bool@true\n");
    printf("JUMPIFEQS %s\n", label_name);
}

void cg_jump_if_false(const char *label_name) {
    printf("PUSHS bool@false\n");
    printf("JUMPIFEQS %s\n", label_name);
}

// Globální proměnná pro počítání návěstí
static int label_counter = 0;

// Funkce na průchod abstraktního syntaktického stromu
void cg_generate_from_ast(AstNode *node) {
    if(node == NULL) {
        return;
    }

    // Průchod stromu podle typu uzlu
    switch(node->type) {
        case AST_PROGRAM:
            cg_generate_header();

            AstNode *current_func = node->left;
            while(current_func != NULL) {
                cg_generate_from_ast(current_func);
                current_func = current_func->next;
            }

            break;
        case AST_MAIN_FUNC:
            // Generování těla hlavní funkce main
            cg_generate_main_start();
            
            if(node->right != NULL) {
                cg_generate_from_ast(node->right);
            }

            cg_generate_main_end();
            break;
        case AST_FUNC:
            // TODO: Dodělat generování klasické funkce

            if(node->right != NULL) {
                cg_generate_from_ast(node->right);
            }

            break;
        case AST_PARAM:     // TODO: Ověřit uložení parametru vůči novému lokálnímu / dočasnému rámci
            // Zanoření na konec seznamu
            if(node->next != NULL) {
                cg_generate_from_ast(node->next);
            }

            // Postupné ukládání hodnot od konce zásobníku
            cg_var_declare(node->value);
            cg_pops_var(node->value);

            break;
        case AST_BLOCK:
            AstNode *current_stmt = node->left;

            while(current_stmt != NULL) {
                cg_generate_from_ast(current_stmt);
                current_stmt = current_stmt->next;
            }

            break;
        case AST_VAL_DEF:
        case AST_VAR_DEF:
            cg_var_declare(node->value);

            if(node->left != NULL) {
                cg_generate_from_ast(node->left);
                cg_pops_var(node->value);
            }

            break;
        case AST_ASSIGN:
            cg_generate_from_ast(node->left);
            cg_pops_var(node->value);

            break;
        case AST_IF:
            // Návěstí pro skoky
            char label_else[32];
            char label_end[32];

            sprintf(label_else, "$$if_else_%d", label_counter);
            sprintf(label_end, "$$if_end_%d", label_counter);
            label_counter++;

            // Vyhodnocení podmínky
            cg_generate_from_ast(node->left);

            // Skok do větve else pokud je podmínka nepravda 
            cg_jump_if_false(label_else);

            // Větev then
            cg_generate_from_ast(node->right);
            cg_jump(label_end);

            // Větev else 
            cg_label(label_else);
            if(node->third != NULL) {
                cg_generate_from_ast(node->third);
            }

            // Konec if
            cg_label(label_end);
            break;
        case AST_WHILE:
            // Návěstí pro skoky
            char label_start[32];
            char label_end[32];

            sprintf(label_start, "$$while_start_%d", label_counter);
            sprintf(label_end, "$$while_end_%d", label_counter);
            label_counter++;

            // Začátek cyklu while
            cg_label(label_start);

            // Vyhodnocení podmínky
            cg_generate_from_ast(node->left);

            // Skok z cyklu pokud podmínka není pravdivá
            cg_jump_if_false(label_end);

            // Tělo cyklu
            cg_generate_from_ast(node->right);

            // Skok na začátek
            cg_jump(label_start);

            // Konec
            cg_label(label_end);
            break;

        case AST_EXPR_STMT:
            cg_generate_from_ast(node->left);
            break;
        
        case AST_RETURN:
            // TODO: Zpracování return
            break;

        case AST_BINARY:
            cg_generate_from_ast(node->left);
            cg_generate_from_ast(node->right);

            switch(node->op) {
                case OP_ADD:
                    cg_adds();
                    break;
                case OP_SUB:
                    cg_subs();
                    break;
                case OP_MUL:
                    cg_muls();
                    break;
                case OP_DIV:
                    //TODO: Rozdhodnutí mezi divs a idivs
                    break;
                case OP_EQ:
                    cg_eqs();
                    break;
                case OP_NEQ:
                    cg_neqs();
                    break;
                case OP_LT:
                    cg_lts();
                    break;
                case OP_GT:
                    cg_gts();
                    break;
                case OP_LTE:
                    cg_lteqs();
                    break;
                case OP_GTE:
                    cg_gteqs();
                    break;

                default:
                    break;
            }
            break;
        
        case AST_UNARY:
            if(node->op == OP_UMINUS) {
                cg_generate_from_ast(node->left);
                //TODO: Vyřešit unární operaci na mínus
            }
            break;

        case AST_INT_LIT:
            cg_push_int(atoi(node->value));
            break;
        
        case AST_DOUBLE_LIT:
            cg_push_double(atof(node->value));
            break;

        case AST_STRING_LIT:
            cg_push_string(node->value);
            break;

        case AST_UNIT_LIT:
            cg_push_nil();
            break;
        
        case AST_ID:
            cg_push_var(node->value);
            break;

        case AST_INT2DOUBLE:
            cg_generate_from_ast(node->left);
            cg_int2floats();
            break;

        case AST_CALL:
            //TODO: Volání funkcí
            break;

        default:
            break;
    }
}