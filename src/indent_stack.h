/**
 * @file indent_stack.h
 *
 * @brief Hlavičkový soubor obsahující veřejné funkce pro zásobník odsazení
 * @author Lukáš Zwetz (xzwetzl00)
 */

#ifndef INDENT_STACK_H
#define INDENT_STACK_H

/**
 * @brief uzel ve spojovém seznamu
 */
typedef struct Indent {
    unsigned int value;  /**< Počet mezer odsazení */
    struct Indent *next; /**< Následný uzel */
} Indent;

/**
 * @brief spojový seznam s ukazatelem na vrchol
 */
typedef struct {
    Indent *top; /**< Ukazatel na vrchol zásobníku */
} Indent_stack;

/**
 * @brief Funkce, která vloží na vrchol zásobníku novou položku
 * @param indent počet mezer odsazení
 * @param *indent_stack Zásobník ukládající úrovně odsazení
 * @return ERR_OK pokud se vložení povedlo, jinak ERR_INTERNAL
 */
int indent_push(unsigned int indent, Indent_stack *indent_stack);

/**
 * @brief Funkce, která z vrcholu zásobníku vyhodí položku (pokud není prázdný)
 * @param *indent_stack Zásobník ukládající úrovně odsazení
 */
void indent_pop(Indent_stack *indent_stack);

/**
 * @brief Funkce, která uvolní paměť využitou zásobníkem odsazení
 * @param *indent_stack Zásobník ukládající úrovně odsazení
 */
void indent_stack_cleanup(Indent_stack *indent_stack);

#endif