#include "symtable.h"
#include "temp_hash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*****************************************************************************
 * TODO: časem udělat jinou hash funkci
 *       Dále taky dodělat dynamické chování tabulky (zvětšování/zmenšování)
 *****************************************************************************/

TTable *table_ctor(int capacity) {
    // kontrola zda je požadovaná kapacita tabulky platná
    if (capacity < 2) {
        fprintf(stderr,
                "Neplatná velikost tabulky. Tabulka nebyla inicializována.\n");
        exit(99);
    }

    // alokace pro strukturu tabulky
    TTable *table;
    table = malloc(sizeof(TTable));

    // kontrola zda se podařila alokace
    if (table == NULL) {
        fprintf(stderr, "Nepodařilo se alokovat paměť pro tabulku\n");
        exit(99);
    }

    // alokace pro jednotlivé symboly
    table->data = malloc(sizeof(TData) * capacity);

    // kontrola zda se podařila alokace
    if (table->data == NULL) {
        fprintf(stderr, "Nepodařilo se alokovat paměť pro tabulku\n");
        exit(99);
    }

    // pokud byly alokace úspěšné, přiřaď parametry
    table->capacity = capacity;
    table->data_count = 0; // při inicializaci je tabulka prázdná

    // nastav všechny indexy v tabulce jako volné
    for (int i = 0; i < table->capacity; i++) {
        table->data[i].state = FREE;
    }

    return table;
}

void table_dtor(TTable *table) {
    // uvolnění paměti klíčů a typů
    for (int index = 0;
         index < table->capacity && table->data[index].state != FREE; index++) {
        if (table->data[index].state == TAKEN) {
            free(table->data[index].key);
            free(table->data[index].type);
        }
    }

    // uvolnění paměti symbolů
    free(table->data);
    table->data = NULL;

    // uvolnění paměti struktury tabulky
    free(table);
    table = NULL;
}

int search_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    unsigned int index;
    // TODO - dodělat hash funkci
    // index = hash(key);
    index = murmur3_32((const uint8_t *)key, strlen(key), 0);
    // uložíme index, na kterém začínáme hledat
    unsigned int start_index = index;

    // prohledáváme jen pokud daný index aktuálně je nebo alespoň jednou už byl
    // obsazen
    if (table->data[index % table->capacity].state != FREE) {
        for (; (index < start_index + table->capacity) &&
               (table->data[index % table->capacity].state != FREE);
             index++) {
            if (!(strcmp(table->data[index % table->capacity].key, key)) &&
                (table->data[index % table->capacity].state == TAKEN)) {
                return index % table->capacity;
            }
        }
    }
    return -1;

    // pokud jsme symbol našli, vrátíme jeho index
    return index % table->capacity;
}

bool insert_symbol(TTable *table, char *key, char *type) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    // kontrola, zda se symbol nenachází již v tabulce
    if (search_symbol(table, key) != -1) {
        // pokud ano, jedná se o duplicitu
        return false;
    }

    unsigned int index;
    // TODO - dodělat hash funkci
    // index = hash(key);
    index = murmur3_32((const uint8_t *)key, strlen(key), 0);

    // TODO - vyřešit zacyklení při plné tabulce - resp. přidat dynamické
    // chování tabulky
    while (table->data[index % table->capacity].state == TAKEN) {
        // zvol jiný index podle pravidla
        index++;
    }

    // jakmile si našel volný index, ulož data o symbolu
    table->data[index % table->capacity].state = TAKEN;
    table->data[index % table->capacity].key = strdup(key);
    if (table->data[index % table->capacity].key == NULL) {
        fprintf(
            stderr,
            "Nepodařilo se alokovat paměť pro klíč - symbol nebyl uložen\n.");
        exit(99);
    }
    table->data[index % table->capacity].type = strdup(type);
    if (table->data[index % table->capacity].type == NULL) {
        fprintf(stderr,
                "Nepodařilo se alokovat paměť pro typ - typ nebyl uložen\n.");
        exit(99);
    }
    inc_data_count(table); // zvyš počet uložených symbolů o 1
    // pokud jsme došli sem, vložení bylo úspěšné
    return true;
}

void delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    int index = search_symbol(table, key);  // najdi symbol v tabulce
    if (index != -1) {                      // pokud symbol byl nalezen
        free(table->data[index].key);       // uvolni paměť pro klíč
        free(table->data[index].type);      // uvolní paměť pro typ
        table->data[index].state = DELETED; // nastav tuto položku jako smazanou
        dec_data_count(table);              // sniž počet uložených symbolů o 1
    }
}

TData get_data(TTable *table, char *key) {
    int index = search_symbol(table, key);
    // kontrola zda se symbol v tabulce nachází
    if (index == -1) {
        fprintf(stderr, "Tento symbol se v tabulce nenachází.\n");
        exit(99);
    }
    return table->data[index];
}

// TODO: dodělat zvětšění/zmenšení tabulky včetně překopírování symbolů do nové
// tabulky s novými hash hodnotami
void modify_table_size(TTable *table, int newCapacity) {
    // kontrola zda je nová kapacita tabulky platná
    if (newCapacity < 2) {
        fprintf(stderr,
                "Neplatná velikost tabulky. Tabulka zůstává při své původní "
                "velikosti.\n");
    } else {
        table->capacity = newCapacity;
    }
}

void inc_data_count(TTable *table) { table->data_count++; }

void dec_data_count(TTable *table) { table->data_count--; }
