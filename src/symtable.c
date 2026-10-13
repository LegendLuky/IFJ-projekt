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
        return NULL;
    }

    // alokace pro strukturu tabulky
    TTable *table;
    table = malloc(sizeof(TTable));

    // kontrola zda se podařila alokace
    if (table == NULL) {
        fprintf(stderr, "Nepodařilo se alokovat paměť pro tabulku\n");
        return NULL;
    }

    // alokace pro jednotlivé symboly
    table->data = malloc(sizeof(TData) * capacity);

    // kontrola zda se podařila alokace
    if (table->data == NULL) {
        fprintf(stderr, "Nepodařilo se alokovat paměť pro symboly\n");
        free(table);
        table = NULL;
        return NULL;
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

void table_dtor(TTable **table) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return;
    }

    // uvolnění paměti klíčů a typů
    for (int index = 0; index < (*table)->capacity; index++) {
        if ((*table)->data[index].state == TAKEN) {
            free((*table)->data[index].key);
            (*table)->data[index].key = NULL;
            free((*table)->data[index].type);
            (*table)->data[index].type = NULL;
        }
    }
    // uvolnění paměti symbolů
    free((*table)->data);
    (*table)->data = NULL;

    // uvolnění paměti struktury tabulky
    free((*table));
    (*table) = NULL;
}

int search_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return -2;
    }

    unsigned int index;
    // TODO - dodělat hash funkci
    // index = hash(key);
    index = murmur3_32((const uint8_t *)key, strlen(key), 0);

    // prohledáváme jen pokud daný index aktuálně je nebo alespoň jednou už byl
    // obsazen
    if (table->data[index % table->capacity].state != FREE) {
        // hledáme dokud jsme nenarazili na první volnou položku nebo na na
        // konec
        for (; (table->data[index % table->capacity].state != FREE); index++) {
            // pokud jsme na platném symbolu, porovnáme klíče
            if (!(strcmp(table->data[index % table->capacity].key, key)) &&
                (table->data[index % table->capacity].state == TAKEN)) {
                // pokud se klíče shodují, vrátíme index symbolu
                return index % table->capacity;
            }
        }
    }
    // pokud jsme došli sem, symbol se v tabulce nenachází
    return -1;
}

int insert_symbol(TTable *table, char *key, char *type) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return -2;
    }

    if (table->data_count >= table->capacity - 1) {
        fprintf(stderr,
                "Dosažena maximální kapacita tabulky. Kapacita tabulky je: %i. "
                "Počet prvků v tabulce je %i.\n",
                table->capacity, table->data_count);
        return -5;
    }

    // kontrola, zda se symbol nenachází již v tabulce
    if (search_symbol(table, key) != -1) {
        // pokud ano, jedná se o duplicitu
        return -3;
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
        return -4;
    }
    table->data[index % table->capacity].type = strdup(type);
    if (table->data[index % table->capacity].type == NULL) {
        fprintf(stderr,
                "Nepodařilo se alokovat paměť pro typ - typ nebyl uložen\n.");
        return -4;
    }
    inc_data_count(table); // zvyš počet uložených symbolů o 1
    // pokud jsme došli sem, vložení bylo úspěšné
    return 0;
}

int delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return -2;
    }

    int index = search_symbol(table, key); // najdi symbol v tabulce
    if (index != -1 && index != -2) {      // pokud symbol byl nalezen
        // uvolni paměť pro klíč
        free(table->data[index].key);
        table->data[index].key = NULL;
        // uvolní paměť pro typ
        free(table->data[index].type);
        table->data[index].type = NULL;

        table->data[index].state = DELETED; // nastav tuto položku jako smazanou
        dec_data_count(table);              // sniž počet uložených symbolů o 1
        return 0;                           // smazání bylo úspěšné
    }

    // pokud jsme došli sem, symbol se nencházal v tabulce a vrátíme chybovou
    // hodnotu
    return index;
}

TData get_data(TTable *table, char *key) {
    int index = search_symbol(table, key);
    // kontrola zda se symbol v tabulce nachází
    if (index == -1) {
        fprintf(stderr, "Tento symbol se v tabulce nenachází.\n");
        // pokud se symbol v tabulce nenchází, vrátíme prázdnou položku bez
        // informací
        TData fail;
        fail.state = FREE;
        return fail;
    }
    return table->data[index];
}

// TODO: dodělat zvětšění/zmenšení tabulky včetně překopírování symbolů do nové
// tabulky s novými hash hodnotami
TTable *modify_table_size(TTable *table, int new_capacity) {
    // kontrola zda je nová kapacita tabulky platná
    if (new_capacity <= table->capacity) {
        fprintf(stderr,
                "Neplatná velikost tabulky. Tabulka zůstává při své původní "
                "velikosti.\n");
        return table;
    }

    // alokace nové, větší tabulky
    TTable *new_table;
    new_table = table_ctor(new_capacity);
    if (new_table == NULL) {
        fprintf(stderr, "Nezdařila se re-alokace tabulky. Tabulka zůstává "
                        "pri své původní velikost.");
        return table;
    }
    // pokud se zdařila alokace nové tabulky, jdeme re-hashovat jednotlivé
    // symboly a vložit je do nmové tabulky
    for (int index = 0; index < table->capacity; index++) {
        if (table->data[index].state == TAKEN) {
            insert_symbol(new_table, table->data[index].key,
                          table->data[index].type);
        }
    }
    // jakmile jsme přehashovali a přesunuli symboly do nové tabulky, můžeme
    // původní tabulku smazat
    table_dtor(&table);
    return new_table;
}

void inc_data_count(TTable *table) { table->data_count++; }

void dec_data_count(TTable *table) { table->data_count--; }
