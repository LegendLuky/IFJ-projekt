#include "expression_parser.h"
#include "parser.h"
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>

#define SYNTAX_ERROR 2
#define MAX_STACK 200

typedef enum {
    TOKEN,  //Tokeny ze scaneru
    EXPR    //Zredukované výrazy
} ItemKind;

typedef struct {
    ItemKind kind;
    TokenType type;
} PrecItem;

//Zásobník pro vyhodnocování výrazů
typedef struct {
    PrecItem items[MAX_STACK];
    int top;
} PrecStack;

static void prec_stack_init(PrecStack *stack) {
    stack->top = -1;
}

static bool prec_stack_push(PrecStack *stack, PrecItem item) {
    if (stack->top >= MAX_STACK - 1) {
        return false;
    }
    stack->items[++(stack->top)] = item;
    return true;
}

static PrecItem prec_stack_pop(PrecStack *stack) {
    return stack->items[(stack->top)--];
}

static PrecItem *prec_stack_top_terminal(PrecStack *stack) {
    for (int i = stack->top; i >= 0; i--) {
        if (stack->items[i].kind == TOKEN) {
            return &stack->items[i];
        }
    }
    return NULL;
}

// Indexy pro přístup do precedenční tabulky
typedef enum {
    PT_ID,          // literál / identifikátor
    PT_MUL_DIV,     // * /
    PT_ADD_SUB,     // + -
    PT_REL,         // < <= > >= == !=
    PT_LBRACKET,    // (
    PT_RBRACKET,    // )
    PT_END          // konec výrazu
} PrecIndex;

// Precedenční tabulka
//     |   i        * /      + -       rel         (       )       $
// ________________________________________________________________________
// i   |   E         >        >         >          E       >       >
// * / |   <         >        >         >          <       >       >
// + - |   <         <        >         >          <       >       >
// rel |   <         <        <         E          <       >       >
// (   |   <         <        <         <          <       =       E
// )   |   <         >        >         >          E       >       >
// $   |   <         <        <         <          <       E       OK

static const char prec_table[7][7] = {
    { 'E', '>', '>', '>', 'E', '>', '>' },
    { '<', '>', '>', '>', '<', '>', '>' },
    { '<', '<', '>', '>', '<', '>', '>' },
    { '<', '<', '<', 'E', '<', '>', '>' },
    { '<', '<', '<', '<', '<', '=', 'E' },
    { '<', '>', '>', '>', 'E', '>', '>' },
    { '<', '<', '<', '<', '<', 'E', 'K' }
};

static PrecIndex token_to_pt_index(TokenType type) {
    switch (type) {
        case TOKEN_MUL:
        case TOKEN_DIV:
            return PT_MUL_DIV;
        case TOKEN_ADD:
        case TOKEN_SUB:
            return PT_ADD_SUB;
        case TOKEN_LT:
        case TOKEN_LTE:
        case TOKEN_GT:
        case TOKEN_GTE:
        case TOKEN_EQ:
        case TOKEN_NEQ:
            return PT_REL;
        case TOKEN_IDENTIFIER:
        case TOKEN_INT_LITERAL:
        case TOKEN_DOUBLE_LITERAL:
        case TOKEN_STRING_LITERAL:
            return PT_ID;
        case TOKEN_LBRACKET:
            return PT_LBRACKET;
        case TOKEN_RBRACKET:
            return PT_RBRACKET;
        default:
            return PT_END;
    }
}

/**
 * Vyhodnocení výrazu precedenčním parserem
 */
int parse_expression(Token *current_token) {
    PrecStack stack;
    prec_stack_init(&stack);

    // Vložení počátečního symbolu "$"" na zásobník
    PrecItem start_item = {.kind = TOKEN, .type = TOKEN_EOF};
    prec_stack_push(&stack, start_item);

    while(true) {
        PrecItem *top_item = prec_stack_top_terminal(&stack);
        if(top_item == NULL) {
            return SYNTAX_ERROR;
        }

        //Převod tokenů na indexy do precedenční tabulky
        PrecIndex stack_idx = token_to_pt_index(top_item->type);
        PrecIndex input_idx = token_to_pt_index(current_token->type);

        char action = prec_table[stack_idx][input_idx];

        if(action == '<' || action == '=') {
            //Posun nového tokenu na zásobník a načtení dalšího
            PrecItem new_item = {.kind = TOKEN, .type = current_token->type};
            if (!prec_stack_push(&stack, new_item)) {
                return SYNTAX_ERROR;
            }

            *current_token = get_next_token();
        } else if (action == '>') {
            //Zjištění pravidla na zásobníku a popnutí příslušného počtu prvků

            //Pokud je na vrcholu samostatný token -> zredukuju ho na EXPR
            if (stack.items[stack.top].kind == TOKEN && stack.items[stack.top].type != TOKEN_RBRACKET) {
                prec_stack_pop(&stack); // Popneme 1 prvek (i)
            } 

            //Pokud je na vrcholu složitější výraz (EXPR + EXPR) -> Zredukuju celý výraz do EXPR
            else {
                prec_stack_pop(&stack); // Popneme pravý E (nebo ')')
                prec_stack_pop(&stack); // Popneme operátor (nebo E)
                prec_stack_pop(&stack); // Popneme levý E (nebo '(')
            }

            // Místo zredukovaných prvků dáme na zásobník jeden EXPR
            PrecItem expr_item = {.kind = EXPR, .type = TOKEN_EOF};
            if (!prec_stack_push(&stack, expr_item)) {
                return SYNTAX_ERROR;
            }

        } else if (stack_idx == PT_END && input_idx == PT_END) {
            //Konec výrazu
            break;

        } else {
            //Chybná kombinace
            printf("DEBUG CHYBA: stack_idx = %d, input_idx = %d, current_token.type = %d\n", stack_idx, input_idx, current_token->type);
            return SYNTAX_ERROR;
        }
    }

    return 0;
}