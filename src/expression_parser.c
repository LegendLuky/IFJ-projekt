#define _POSIX_C_SOURCE 200809L // kvůli používání strdup
#include "expression_parser.h"
#include "parser.h"
#include "error.h"
#include "ast.h"

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define MAX_STACK 200

//Typ prvku uloženého na precedenčním zásobníku
typedef enum {
    TOKEN,  //Tokeny ze scaneru
    EXPR    //Zredukované výrazy
} ItemKind;

//Položka precedenčního zásobníku
typedef struct {
    ItemKind kind;      //Token / EXPR
    TokenType type;     //Přesný typ tokenu
    AstNode *ast_node;  //Ukazatel na uzel stromu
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

//Najde nejvrchnější TERMINÁL (TOKEN) na zásobníku (přesakuje zredukované EXPR)
static PrecItem *prec_stack_top_terminal(PrecStack *stack) {
    for (int i = stack->top; i >= 0; i--) {
        if (stack->items[i].kind == TOKEN) {
            return &stack->items[i];
        }
    }
    return NULL;
}

//Indexy pro přístup do precedenční tabulky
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

//Převede konkrétní TokenType ze scanneru na index precedenční tabulky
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

// Převede token operátoru ze scanneru na příslušný typ AstOp pro AST uzel
static AstOp token_to_ast_op(TokenType type) {
    switch (type) {
        case TOKEN_ADD: return OP_ADD;
        case TOKEN_SUB: return OP_SUB;
        case TOKEN_MUL: return OP_MUL;
        case TOKEN_DIV: return OP_DIV;
        case TOKEN_EQ:  return OP_EQ;
        case TOKEN_NEQ: return OP_NEQ;
        case TOKEN_LT:  return OP_LT;
        case TOKEN_GT:  return OP_GT;
        case TOKEN_LTE: return OP_LTE;
        case TOKEN_GTE: return OP_GTE;
        default:        return OP_NONE;
    }
}



/**
 * Hlavní funkce precedenčního parseru pro vyhodnocení výrazu
 * @param current_token Ukazatel na aktuálně zpracovávaný token
 * @param out_node Výstupní ukazatel, do kterého se uloží vytvořený kořenový uzel AST
 * @return ERR_OK při úspěchu, ERR_SYNTAX při chybě v kaskádě výrazu, ERR_INTERNAL při selhání alokace/zásobníku
 */
int parse_expression(Token *current_token, AstNode **out_node) {
    PrecStack stack;
    prec_stack_init(&stack);

    //Vložení koncového symbolu "$" (TOKEN_EOF) na konec zásobníku
    PrecItem start_item = {.kind = TOKEN, .type = TOKEN_EOF, .ast_node = NULL};
    if (!prec_stack_push(&stack, start_item)) {
        return ERR_INTERNAL;
    }

    while(true) {
        PrecItem *top_item = prec_stack_top_terminal(&stack);
        if(top_item == NULL) {
            return ERR_SYNTAX;
        }

        //Převod tokenů na indexy do precedenční tabulky
        PrecIndex stack_idx = token_to_pt_index(top_item->type);
        PrecIndex input_idx = token_to_pt_index(current_token->type);

        char action = prec_table[stack_idx][input_idx];

        //1. Posun na zásobník (SHIFT)
        if(action == '<' || action == '=') {

            AstNode *node = NULL;
            
            //Vytvoření uzlů pro terminály (literály a identifikátory)
            if (current_token->type == TOKEN_INT_LITERAL) {
                node = ast_new(AST_INT_LIT, current_token->line);
                //Vytvoříme vlastní kopii textu pro AST uzel, aby byl strom nezávislý na paměti a životním cyklu tokenů ze scanneru
                if (node) node->value = strdup(current_token->value);
            } else if (current_token->type == TOKEN_DOUBLE_LITERAL) {
                node = ast_new(AST_DOUBLE_LIT, current_token->line);
                if (node) node->value = strdup(current_token->value);
            } else if (current_token->type == TOKEN_STRING_LITERAL) {
                node = ast_new(AST_STRING_LIT, current_token->line);
                if (node) node->value = strdup(current_token->value);
            } else if (current_token->type == TOKEN_IDENTIFIER) {
                node = ast_new(AST_ID, current_token->line);
                if (node) node->value = strdup(current_token->value);
            }

            //Posun nového tokenu na zásobník a načtení dalšího
            PrecItem new_item = {.kind = TOKEN, .type = current_token->type, .ast_node = node};
            if (!prec_stack_push(&stack, new_item)) {
                return ERR_SYNTAX;
            }

            *current_token = get_next_token();

        //2. Redukce - nahradíme podvýraz jedním uzlem EXPR
        } else if (action == '>') {
            AstNode *new_ast_node = NULL;

            //Redukce jednoduchého literálu / identifikátoru (pravidlo E -> i)
            //Pokud je na vrcholu samostatný token (číslo, string, ID) a NENÍ to pravá závorka ')'
            if (stack.items[stack.top].kind == TOKEN && stack.items[stack.top].type != TOKEN_RBRACKET) {
                PrecItem item = prec_stack_pop(&stack); // Popneme 1 prvek (i)
                new_ast_node = item.ast_node;           // Uzel vytvořený při Shiftu předáme dál
            } 

            //Redukce složitějších výrazů (operace o 3 prvcích nebo Unit literál)
            else {
            //Podíváme se na 2 horní prvky zásobníku
            PrecItem top_item = stack.items[stack.top];         //Na vrcholu očekáváme ')'
            PrecItem second_item = stack.items[stack.top - 1];  //Pod ní očekáváme '(' nebo EXPR

            //SPECIÁLNÍ PŘÍPAD: Literál Unit -> ()
            //Pokud jsou na zásobníku dvě závorky hned u sebe '(' a ')'
            if (top_item.type == TOKEN_RBRACKET && second_item.type == TOKEN_LBRACKET) {
                prec_stack_pop(&stack); // Popneme ')'
                prec_stack_pop(&stack); // Popneme '('
                
                // Vytvoříme samostatný uzel pro Unit literál
                new_ast_node = ast_new(AST_UNIT_LIT, current_token->line);
                if (!new_ast_node) {
                    return ERR_INTERNAL;
                }
            }

            //STANDARDNÍ OPERACE O 3 PRVCÍCH: ( E ) nebo E1 op E2
            else {
                //Popneme 3 prvky
                PrecItem right_item = prec_stack_pop(&stack);   // Popneme pravý E nebo ')'
                PrecItem op_item = prec_stack_pop(&stack);      // Popneme operátor (nebo E)
                PrecItem left_item = prec_stack_pop(&stack);    // Popneme levý E nebo '('

                //Redukce závorek: ( E )
                if (op_item.kind == EXPR && left_item.type == TOKEN_LBRACKET && right_item.type == TOKEN_RBRACKET) {
                    new_ast_node = op_item.ast_node; //Závorky jen rozbalí vnitřní výraz, uzel zůstává zachován
                } else {
                    //Binární operace: E1 op E2 (např. a + b)
                    new_ast_node = ast_new(AST_BINARY, current_token->line);
                    if (!new_ast_node) {
                        return ERR_INTERNAL;
                    }

                    new_ast_node->op = token_to_ast_op(op_item.type);   // Nastavíme typ operátoru (+, -, *, ...)
                    new_ast_node->left = left_item.ast_node;            // Levý podstrom (E1)
                    new_ast_node->right = right_item.ast_node;          // Pravý podstrom (E2)
                }
            }
        }

        //3. Vložení výsledného zredukovaného výrazu s jeho novým AST stromem zpět na zásobník
        PrecItem expr_item = {.kind = EXPR, .type = TOKEN_EOF, .ast_node = new_ast_node};
        if (!prec_stack_push(&stack, expr_item)) {
            return ERR_SYNTAX;
        }

        } else if (stack_idx == PT_END && input_idx == PT_END) {
            //Konec výrazu
            //Ze zásobníku vytáhneme výsledný kořenový uzel a předáme ho do výstupního ukazatele
            if (out_node != NULL && stack.top >= 0) {
                *out_node = stack.items[stack.top].ast_node;
            }
            break;

        } else {
            //Chybná kombinace
            printf("DEBUG CHYBA: stack_idx = %d, input_idx = %d, current_token.type = %d\n", stack_idx, input_idx, current_token->type);
            return ERR_SYNTAX;
        }
    }

    return ERR_OK;
}