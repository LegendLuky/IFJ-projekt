/**
 * @file token_queue.c
 *
 * @brief Hlavní soubor implementující frontu tokenů pro lexer
 * @author Lukáš Zwetz (xzwetzl00)
 */
#include "token_queue.h"
#include "error.h"
#include <stdlib.h>

int token_enqueue(Token token, LL_Token_queue *ll_token_queue) {
    if (ll_token_queue == NULL) {
        return ERR_INTERNAL;
    }

    LL_Token *new = calloc(1, sizeof(LL_Token));

    if (new == NULL) {
        return ERR_INTERNAL;
    }
    // přidáme na konec fronty nový prvek
    new->token = token;
    if (ll_token_queue->first == NULL && ll_token_queue->last == NULL) {
        // pokud vkládáme první prvek
        ll_token_queue->first = new;
        ll_token_queue->last = new;
    } else {
        ll_token_queue->last->next = new;
        ll_token_queue->last = new;
    }

    return ERR_OK;
}

void token_dequeue(LL_Token_queue *ll_token_queue) {
    if (ll_token_queue == NULL) {
        return;
    }

    if (ll_token_queue->first == NULL) {
        return;
    }
    // pokud fronta není prázdná odstraníme prvek z jejího konce

    LL_Token *temp = ll_token_queue->first;
    if (ll_token_queue->first == ll_token_queue->last) {
        ll_token_queue->first = NULL;
        ll_token_queue->last = NULL;
    } else {
        ll_token_queue->first = ll_token_queue->first->next;
    }
    free(temp);
    temp = NULL;
}

void token_queue_cleanup(LL_Token_queue *ll_token_queue) {
    if (ll_token_queue != NULL) {
        while (ll_token_queue->first != NULL) {
            token_dequeue(ll_token_queue);
        }
    }
}