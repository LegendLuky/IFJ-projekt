/**
 * @file expression_parser.c
 *
 * @brief Implementace precedenční syntaktické analýzy výrazů pomocí precedenční tabulky a zásobníku
 * @author Ondřej Švorčík (xsvorco00)
 */

#define _POSIX_C_SOURCE 200809L // kvůli používání strdup

#include "expression_parser.h"
#include "parser.h"
#include "error.h"
#include "ast.h"

#include <stdbool.h>
#include <string.h>

#define MAX_STACK 2048

/**
 * @brief Typ prvku uloženého na precedenčním zásobníku
 */
typedef enum {
    TOKEN,  /**< Terminální symbol (token ze scanneru) */
    EXPR    /**< Neterminální symbol (zredukovaný podvýraz) */
} ItemKind;

/**
 * @brief Položka precedenčního zásobníku
 */
typedef struct {
    ItemKind kind;      /**< TOKEN / EXPR */
    TokenType type;     /**< Typ tokenu (u terminálu) */
    AstNode *ast_node;  /**< Ukazatel na uzel AST */
} PrecItem;

/**
 * @brief Zásobník pro vyhodnocení výrazu
 */
typedef struct {
    PrecItem items[MAX_STACK];  /**< Pole prvků zásobníku */
    int top;                    /**< Index vrcholu zásobníku */
} PrecStack;

/**
 * @brief Inicializuje prázdný precedenční zásobník
 * @param stack Ukazatel na zásobník
 */
static void prec_stack_init(PrecStack *stack) {
    stack->top = -1;
}

/**
 * @brief Vloží prvek na vrchol precedenčního zásobníku
 * @param stack Ukazatel na zásobník
 * @param item Vkládaný prvek
 * @return true při úspěchu, false při zaplnění zásobníku
 */
static bool prec_stack_push(PrecStack *stack, PrecItem item) {
    if (stack->top >= MAX_STACK - 1) {
        return false;
    }
    stack->items[++(stack->top)] = item;
    return true;
}

/**
 * @brief Odebere a vrátí prvek z vrcholu precedenčního zásobníku
 * @param stack Ukazatel na zásobník
 * @return Odebraný prvek z vrcholu zásobníku
 */
static PrecItem prec_stack_pop(PrecStack *stack) {
    return stack->items[(stack->top)--];
}

/**
 * @brief Najde nejvrchnější terminál (TOKEN) na zásobníku
 * @param stack Ukazatel na zásobník
 * @return Ukazatel na nejvrchnější terminál, nebo NULL pokud na zásobníku žádný není
 */
static PrecItem *prec_stack_top_terminal(PrecStack *stack) {
    for (int i = stack->top; i >= 0; i--) {
        if (stack->items[i].kind == TOKEN) {
            return &stack->items[i];
        }
    }
    return NULL;
}



/**
 * @brief Indexy řádků a sloupců precedenční tabulky
 */
typedef enum {
    PT_ID,          /**< Identifikátor nebo literál */
    PT_SUB_UNARY,   /**< Unární mínus */
    PT_MUL_DIV,     /**< Násobení a dělení (*, /) */
    PT_ADD_SUB,     /**< Sčítání a odčítání (+, -) */
    PT_REL,         /**< Relační operátory (<, <=, >, >=, ==, !=) */
    PT_LBRACKET,    /**< Levá závorka "(" */
    PT_RBRACKET,    /**< Pravá závorka ")" */
    PT_END          /**< Konec výrazu ($) */
} PrecIndex;


// Precedenční tabulka

// Pro kombinaci $ a ')' nebo $ a '$' je nastavena akce K.
// Pokud při vyhodnocování argumentu funkce (např. foo(a, b)) narazíme na pravou závorku ')' 
// nebo čárku ',', precedenční parser to vyhodnotí jako konec výrazu. Akce 'K' zkontroluje, 
// že na zásobníku zůstal jediný zredukovaný výraz EXPR, a vrátí řízení rekurzivnímu parseru.

//     |   i      u-     * /      + -       rel         (       )       $
// _________________________________________________________________________
// i   |   E      E       >        >         >          E       >       >
// u-  |   <      <       >        >         >          <       >       >
// * / |   <      <       >        >         >          <       >       >
// + - |   <      <       <        >         >          <       >       >
// rel |   <      <       <        <         E          <       >       >
// (   |   <      <       <        <         <          <       =       E
// )   |   <      E       >        >         >          E       >       >
// $   |   <      <       <        <         <          <       OK      OK

static const char prec_table[8][8] = {
    { 'E', 'E', '>', '>', '>', 'E', '>', '>' },
    { '<', '<', '>', '>', '>', '<', '>', '>' },
    { '<', '<', '>', '>', '>', '<', '>', '>' },
    { '<', '<', '<', '>', '>', '<', '>', '>' },
    { '<', '<', '<', '<', 'E', '<', '>', '>' },
    { '<', '<', '<', '<', '<', '<', '=', 'E' },
    { '<', 'E', '>', '>', '>', 'E', '>', '>' },
    { '<', '<', '<', '<', '<', '<', 'K', 'K' }
};

/**
 * @brief Převede typ tokenu ze scanneru na index do precedenční tabulky
 * @param type Typ tokenu
 * @return Odpovídající index PrecIndex (pro nepodporované tokeny vrací PT_END)
 */
static PrecIndex token_to_pt_index(TokenType type) {
    switch (type) {
        case TOKEN_MUL:
        case TOKEN_DIV:
            return PT_MUL_DIV;
        case TOKEN_ADD:
        case TOKEN_SUB:
            return PT_ADD_SUB;
        case TOKEN_SUB_UNARY:
            return PT_SUB_UNARY;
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
            // Všechny ostatní tokeny (TOKEN_COMMA, TOKEN_EOL, TOKEN_SEMICOLON atd.)
            return PT_END;
    }
}

/**
 * @brief Převede token binárního operátoru na typ operace AST
 * @param type Typ tokenu operátoru
 * @return Odpovídající hodnota AstOp, nebo OP_NONE pokud nejde o binární operátor
 */
static AstOp token_to_ast_op(TokenType type) {
    switch (type) {
        case TOKEN_ADD: 
            return OP_ADD;
        case TOKEN_SUB: 
            return OP_SUB;
        case TOKEN_MUL: 
            return OP_MUL;
        case TOKEN_DIV: 
            return OP_DIV;
        case TOKEN_EQ:  
            return OP_EQ;
        case TOKEN_NEQ: 
            return OP_NEQ;
        case TOKEN_LT:  
            return OP_LT;
        case TOKEN_GT:  
            return OP_GT;
        case TOKEN_LTE: 
            return OP_LTE;
        case TOKEN_GTE: 
            return OP_GTE;
        default:        
            return OP_NONE;
    }
}


ErrorCode parse_expression(Token *current_token, AstNode **out_node) {

    // Výsledek při chybě, výchozí je syntaktická chyba
    ErrorCode result = ERR_SYNTAX;

    // Inicializace zásobníku
    PrecStack stack;
    prec_stack_init(&stack);

    // Vložení koncového symbolu "$" (TOKEN_EOF) na konec zásobníku
    PrecItem end_symbol = {.kind = TOKEN, .type = TOKEN_EOF, .ast_node = NULL};
    if (prec_stack_push(&stack, end_symbol) == false) {
        return ERR_INTERNAL;
    }

    while (true) {
        PrecItem *top_item = prec_stack_top_terminal(&stack);
        if (top_item == NULL) {
            goto cleanup;
        }

        TokenType input_type = current_token->type;

        // Rozlišení unárního a binárního minus
        // Rozhodujeme podle toho, co leží před minusem na vrcholu zásobníku
        if (input_type == TOKEN_SUB) {

            PrecItem stack_top = stack.items[stack.top];


            // Operace je unární, pokud na vrcholu zásobníku neleží:
            //  zredukovaný výraz (EXPR)
            //  ještě nezredukovaný literál/identifikátor (PT_ID)
            //  pravá závorka ')'
            if (stack_top.kind != EXPR && token_to_pt_index(stack_top.type) != PT_ID && stack_top.type != TOKEN_RBRACKET) {
                input_type = TOKEN_SUB_UNARY;
            }
        }

        // Převod tokenů na indexy do precedenční tabulky
        PrecIndex stack_idx = token_to_pt_index(top_item->type);
        PrecIndex input_idx = token_to_pt_index(input_type);

        // Vytáhnutí příslušné akce z precedenční tabulky
        char action = prec_table[stack_idx][input_idx];

        // 1. Posun na zásobník (SHIFT)
        if (action == '<' || action == '=') {

            // Volání funkce ve výrazu: ID()
            if(action == '<' && current_token->type == TOKEN_IDENTIFIER && peek_next_token().type == TOKEN_LBRACKET) {

                AstNode *call_node = NULL;
                ErrorCode res = parse_function_call(&call_node);
                if(res != ERR_OK) {
                    result = res;
                    goto cleanup;
                }

                PrecItem call_item = {.kind = EXPR, .type = TOKEN_EOF, .ast_node = call_node};
                if(prec_stack_push(&stack, call_item) == false) {
                    ast_free(call_node);
                    goto cleanup;
                }

                continue;
            }

            
            //Klasický výraz
            AstNode *node = NULL;
            
            // Vytvoření uzlů pro terminály (literály a identifikátory)
            if (current_token->type == TOKEN_INT_LITERAL) {
                node = ast_new(AST_INT_LIT, current_token->line);
                // Vytvoříme vlastní kopii textu pro AST uzel
                if (node != NULL) {
                    node->value = strdup(current_token->value);
                }
            } else if (current_token->type == TOKEN_DOUBLE_LITERAL) {
                node = ast_new(AST_DOUBLE_LIT, current_token->line);
                if (node != NULL) {
                    node->value = strdup(current_token->value);
                }
            } else if (current_token->type == TOKEN_STRING_LITERAL) {
                node = ast_new(AST_STRING_LIT, current_token->line);
                if (node != NULL) {
                    node->value = strdup(current_token->value);
                }
            } else if (current_token->type == TOKEN_IDENTIFIER) {
                node = ast_new(AST_ID, current_token->line);
                if (node != NULL) {
                    node->value = strdup(current_token->value);
                }
            }

            // Posun nového tokenu na zásobník a načtení dalšího
            PrecItem new_item = {.kind = TOKEN, .type = input_type, .ast_node = node};
            if (prec_stack_push(&stack, new_item) == false) {
                ast_free(node);
                goto cleanup;
            }

            *current_token = parse_get_next_token();

        // 2. Redukce - nahradíme výraz jedním obecným uzlem EXPR
        } else if (action == '>') {
            AstNode *new_ast_node = NULL;

            // Redukce jednoduchého literálu / identifikátoru (pravidlo E -> i)
            // Pokud je na vrcholu jen literál nebo identifikátor (nedovolujeme samostatnou redukci operátoru)
            if (stack.items[stack.top].kind == TOKEN && token_to_pt_index(stack.items[stack.top].type) == PT_ID) {

                PrecItem item = prec_stack_pop(&stack); // Popneme 1 prvek (i)
                new_ast_node = item.ast_node;           // Uzel vytvořený při Shiftu předáme dál

            
            
            } else if (stack.top >= 2 &&
                       stack.items[stack.top].kind == EXPR &&
                       stack.items[stack.top - 1].type == TOKEN_SUB_UNARY) {
                
                // Redukce unárního minus (-E)
                PrecItem operand_item = prec_stack_pop(&stack); // popneme EXPR
                prec_stack_pop(&stack);                         // popneme TOKEN_SUB_UNARY

                new_ast_node = ast_new(AST_UNARY, current_token->line);
                if (new_ast_node == NULL) {
                    ast_free(operand_item.ast_node);
                    result = ERR_INTERNAL;
                    goto cleanup;
                }

                new_ast_node->op = OP_UMINUS;
                new_ast_node->left = operand_item.ast_node;
            
            } else {
                // Redukce složitějších výrazů (operace o 3 prvcích nebo Unit literál)

                // Pokud na zásobníku nejsou ani 2 prvky nad '$', nemůže jít o platnou redukci
                if (stack.top < 2) {
                    goto cleanup;
                }

                // Podíváme se na 2 horní prvky zásobníku
                PrecItem first_item = stack.items[stack.top];         // Na vrcholu očekáváme ')'
                PrecItem second_item = stack.items[stack.top - 1];  // Pod ní očekáváme '(' nebo EXPR

                // Speciální případ: Literál Unit -> ()
                // Pokud jsou na zásobníku dvě závorky hned u sebe '(' a ')'
                if (first_item.type == TOKEN_RBRACKET && second_item.type == TOKEN_LBRACKET) {
                    prec_stack_pop(&stack); // Popneme ')'
                    prec_stack_pop(&stack); // Popneme '('
                    
                    // Vytvoříme samostatný uzel pro Unit literál
                    new_ast_node = ast_new(AST_UNIT_LIT, current_token->line);
                    if (new_ast_node == NULL) {
                        result = ERR_INTERNAL;
                        goto cleanup;
                    }
                } else {
                    // Binární operace: "E1 operand E2" nebo závorky: "( E )"

                    // Popneme 3 prvky
                    PrecItem right_item = prec_stack_pop(&stack);   // Popneme pravý E nebo ')'
                    PrecItem operand_item = prec_stack_pop(&stack);      // Popneme operátor (nebo E)
                    PrecItem left_item = prec_stack_pop(&stack);    // Popneme levý E nebo '('

                    // Redukce závorek: ( E ) -> E
                    if (operand_item.kind == EXPR && left_item.type == TOKEN_LBRACKET && right_item.type == TOKEN_RBRACKET) {
                        new_ast_node = operand_item.ast_node; //uzel zůstává zachován
                    } else {
                        // Binární operace: E1 operand E2 (např. a + b)

                        // Ověření že se opravdu jedná o bin operaci
                        AstOp op = token_to_ast_op(operand_item.type);
                        if (left_item.kind != EXPR || right_item.kind != EXPR ||
                            operand_item.kind != TOKEN || op == OP_NONE) {
                            ast_free(left_item.ast_node);
                            ast_free(operand_item.ast_node);
                            ast_free(right_item.ast_node);
                            goto cleanup;
                        }

                        new_ast_node = ast_new(AST_BINARY, current_token->line);
                        if (new_ast_node == NULL) {
                            ast_free(left_item.ast_node);
                            ast_free(right_item.ast_node);
                            result = ERR_INTERNAL;
                            goto cleanup;
                        }

                        new_ast_node->op = token_to_ast_op(operand_item.type);  // Nastavíme typ operátoru (+, -, *, ...)
                        new_ast_node->left = left_item.ast_node;                // Levý podstrom (E1)
                        new_ast_node->right = right_item.ast_node;              // Pravý podstrom (E2)
                    }
                }
            }

            // 3. Vložení výsledného zredukovaného výrazu s jeho novým AST stromem zpět na zásobník
            PrecItem expr_item = {.kind = EXPR, .type = TOKEN_EOF, .ast_node = new_ast_node};
            if (prec_stack_push(&stack, expr_item) == false) {
                ast_free(new_ast_node);
                goto cleanup;
            }
    
        } else if (action == 'K') {
            // Úspěšné dokončení precedenční analýzy jednoho výrazu/argumentu.
            // Na zásobník se vložil koncový symbol $ (index 0) a nad ním musí ležet právě jeden zredukovaný uzel výrazu
            if (stack.top != 1 || stack.items[stack.top].kind != EXPR) {
                goto cleanup;
            }

            if (out_node != NULL) {
                *out_node = stack.items[stack.top].ast_node;
            }
            break;

        } else {
            // Chybná kombinace
            goto cleanup;
        }
    }

    return ERR_OK;

    cleanup:
    // Při chybě uvolníme AST uzly, které zůstaly na zásobníku
    for (int i = stack.top; i >= 0; i--) {
        ast_free(stack.items[i].ast_node);
    }
    return result;
}