/**
 * @file token_queue.h
 *
 * @brief Hlavičkový soubor obsahující veřejné funkce pro frontu tokenů
 * @author Lukáš Zwetz (xzwetzl00)
 */

#ifndef TOKEN_QUEUE_H
#define TOKEN_QUEUE_H
#include "token.h"

/**
 * @brief uzel ve spojovém seznamu
 */
typedef struct LL_Token {
    Token token;           /**< Konkrétní token */
    struct LL_Token *next; /**< Následný uzel */
} LL_Token;

/**
 * @brief spojový seznam s ukazatelem na první a poslední prvek
 */
typedef struct {
    LL_Token *first; /**< Ukazatel na začátek fronty*/
    LL_Token *last;  /**< Ukazatel na konec fronty*/
} LL_Token_queue;

/**
 * @brief Funkce, která vloží na vrchol fronty novou položku
 * @param token token, který se přidá do fronty
 * @param *ll_token_queue Fronta ukládající tokeny
 * @return ERR_OK pokud se vložení povedlo, jinak ERR_INTERNAL
 */
int token_enqueue(Token token, LL_Token_queue *ll_token_queue);

/**
 * @brief Funkce, která ze začátku fronty vyhodí položku (pokud není prázdná)
 * @param *ll_token_queue Fronta ukládající tokeny
 */
void token_dequeue(LL_Token_queue *ll_token_queue);

/**
 * @brief Funkce, která uvolní paměť využitou frontou odsazení
 * @param *ll_token_queue Fronta ukládající tokeny
 */
void token_queue_cleanup(LL_Token_queue *ll_token_queue);

#endif