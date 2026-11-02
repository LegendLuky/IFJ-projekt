#ifndef TEMP_HASH_H
#define TEMP_HASH_H
/****************************************************************************
 *POZNÁMKA: Tato hash funkce je pouze dočasná a tedy i soubor, aby tabulka
 * fungovala, časem bude nahrazena jinou vhodnější hash funkcí a bude navíc
 * přímo implementovaná v symtable.c
 ****************************************************************************/
#include <stdint.h>
#include <string.h>

static inline uint32_t murmur_32_scramble(uint32_t k) {
    k *= 0xcc9e2d51;
    k = (k << 15) | (k >> 17);
    k *= 0x1b873593;
    return k;
}

uint32_t murmur3_32(const uint8_t *key, size_t len, uint32_t seed);
#endif