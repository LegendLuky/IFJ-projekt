#include "symtable.h"
#include "temp_hash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

TTable *table_ctor(int capacity) {
    // kontrola zda je požadovaná kapacita tabulky platná
    if (capacity < 2) {
        fprintf(stderr,
                "Neplatná velikost tabulky. Tabulka nebyla inicializována.\n");
        exit(99);
    }

    TTable *table;
    table = malloc(sizeof(TTable));

    // kontrola zda se podařila alokace
    if (table == NULL) {
        fprintf(stderr, "Nepodařilo se alokovat paměť pro tabulku\n");
        exit(99);
    }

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
        table->data[i].free = true;
    }

    return table;
}

void table_dtor(TTable *table) {
    free(table->data);
    table->data = NULL;
    free(table);
    table = NULL;
}

int search_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    int index;
    // TODO - dodělat hash funkci
    // index = hash(key);
    index = murmur3_32((const uint8_t *)key, strlen(key), 0);
    // uložíme index, na kterém začínáme hledat
    int start_index = index;
    // hledáme dokud nenarazíme na symbol se stejným klíčem nebo dokud jsme
    // nedošli znovu na start index

    while (!(strcmp(table->data[index % table->capacity].key, key)) &&
           (index != start_index + table->capacity)) {
        index++;
    }

    // pokud jsme se dostali zpět na start index => symbol se v tabulce
    // nenachází
    if (index == start_index + table->capacity) {
        return -1;
    }

    // pokud jsme symbol našli, vrátíme jeho index
    return index;
}

void insert_symbol(TTable *table, char *key, char *type) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    int index;
    // TODO - dodělat hash funkci
    // index = hash(key);
    index = murmur3_32((const uint8_t *)key, strlen(key), 0);

    while (!table->data[index % table->capacity].free) {
        // zvol jiný index podle pravidla
        index++;
    }

    // jakmile si našel volný index, ulož data o symbolu
    table->data[index % table->capacity].free = false;
    table->data[index % table->capacity].key = key;
    table->data[index % table->capacity].type = type;
    inc_data_count(table); // zvyš počet uložených symbolů o 1
}

void delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        exit(99);
    }

    int index = search_symbol(table, key); // najdi symbol v tabulce
    if (index != -1) {                     // pokud symbol byl nalezen
        table->data[index].free = true;    // nastav tuto položku jako volnou
        dec_data_count(table);             // sniž počet uložených symbolů o 1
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
