/**
 * @file indent_stack.c
 *
 * @brief Hlavní soubor implementující zásobník odsazení pro lexer
 * @author Lukáš Zwetz (xzwetzl00)
 */

#include "indent_stack.h"
#include "error.h"
#include <stdlib.h>

int indent_push(unsigned int indent_value, Indent_stack *indent_stack) {
    if (indent_stack == NULL) {
        return ERR_INTERNAL;
    }

    Indent *new = calloc(1, sizeof(Indent));

    if (new == NULL) {
        return ERR_INTERNAL;
    }
    // přidáme na vrchol zásobníku nový prvek
    new->value = indent_value;
    new->next = indent_stack->top;
    indent_stack->top = new;

    return ERR_OK;
}

void indent_pop(Indent_stack *indent_stack) {
    if (indent_stack == NULL) {
        return;
    }

    if (indent_stack->top == NULL) {
        return;
    }

    // pokud zásobník není prázdný odstraníme prvek z vrcholu
    Indent *temp = indent_stack->top;
    indent_stack->top = indent_stack->top->next;
    free(temp);
    temp = NULL;
}

void indent_stack_cleanup(Indent_stack *indent_stack) {
    if (indent_stack != NULL) {
        while (indent_stack->top != NULL) {
            indent_pop(indent_stack);
        }
    }
}