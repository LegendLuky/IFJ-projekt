#include "symtable.h"
#include "error.h"
#include "temp_hash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*****************************************************************************
 * TODO: časem udělat jinou hash funkci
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

void table_dtor(TTable **table_addr) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return;
    }

    TTable *table = *table_addr;

    // uvolnění paměti klíčů a typů
    for (int index = 0; index < table->capacity; index++) {

        if (table->data[index].state == TAKEN) {

            free(table->data[index].key);
            table->data[index].key = NULL;

            free(table->data[index].type);
            table->data[index].type = NULL;
        }
    }

    // uvolnění paměti symbolů
    free(table->data);
    table->data = NULL;

    // uvolnění paměti struktury tabulky
    free(table);
    (*table_addr) = NULL;
}

int search_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return -2;
    }

    unsigned int index =
        murmur3_32((const uint8_t *)key, strlen(key), 0) % table->capacity;

    unsigned int start_index = index; // uložíme si počáteční pozici

    // hledáme dokud jsme nenarazili na konec pole nebo na první volnou položku
    for (; (index < start_index + table->capacity) &&
           (table->data[index % table->capacity].state != FREE);
         index++) {
        // pokud jsme na platném symbolu, porovnáme klíče
        if ((table->data[index % table->capacity].state == TAKEN) &&
            !(strcmp(table->data[index % table->capacity].key, key))) {
            // pokud se klíče shodují, vrátíme index symbolu
            return index % table->capacity;
        }
    }

    // pokud jsme došli sem, symbol se v tabulce nenachází
    return -1;
}

int insert_symbol(TTable **table_addr, char *key, char *type) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return ERR_INTERNAL;
    }

    // lokální alias, aby nebylo nutné dělat neustále dvojité dereference
    TTable *table = *table_addr;

    // kontrola, zda je tabulka zaplněná alespoň ze 70% své kapacity
    if (table->data_count * 10 >= table->capacity * 7) {
        // pokud je tabulka naplněná ze 70% kapacity (nebo více) je čas navýšit
        // kapacitu
        printf("Tabulka je naplněna ze 70%% nebo více své kapacity. Kapacita "
               "se navýší na %i.\n",
               table->capacity * 2);
        // novou tabulku si uložíme bokem, pokud by náhodou selhala alokace
        TTable *temp_table = modify_table_size(table, table->capacity * 2);
        if (temp_table != NULL) {
            // pokud se alokace nové tabulky povedla, můžeme uložit novou adresu
            // a přepojit lokální alias
            *table_addr = temp_table;
            table = temp_table;
        } else {
            // při neúspěchu budeme používat nadále původní tabulku, dokud se
            // nezaplní na 100%
            printf("Nepovedlo se navýšit kapacitu tabulky.\n");
        }
    }

    // pokud je tabulka kompletně zaplněná, nemůžeme vkládat další symbol
    if (table->data_count >= table->capacity) {
        fprintf(stderr,
                "Dosažena maximální kapacita tabulky. Kapacita tabulky je: %i. "
                "Počet prvků v tabulce je %i.\n",
                table->capacity, table->data_count);
        return ERR_INTERNAL;
    }

    // kontrola, zda se symbol nenachází již v tabulce
    if (search_symbol(table, key) != -1) {
        // pokud ano, jedná se o duplicitu
        fprintf(stderr, "Symbol se již v tabulce nachází.\n");
        return ERR_INTERNAL;
    }

    unsigned int index =
        murmur3_32((const uint8_t *)key, strlen(key), 0) % table->capacity;

    // pokud je daný index již obsazený
    while (table->data[index % table->capacity].state == TAKEN) {
        // hledáme nový index dle principu implicitního zřetězení
        index++;
    }
    index %= table->capacity;

    // jakmile byl nalezen volný index, uložíme data o symbolu
    table->data[index].key = strdup(key);
    if (table->data[index].key == NULL) {
        fprintf(
            stderr,
            "Nepodařilo se alokovat paměť pro klíč - symbol nebyl uložen\n.");
        return ERR_INTERNAL;
    }
    table->data[index].type = strdup(type);
    if (table->data[index].type == NULL) {
        fprintf(
            stderr,
            "Nepodařilo se alokovat paměť pro typ - symbol nebyl uložen\n.");
        // v tuto chvíli musíme uvolnit uložený klíč
        free(table->data[index].key);
        table->data[index].key = NULL;
        return ERR_INTERNAL;
    }
    // pokud vložení bylo úspěšné, označíme položku jako zabranou
    table->data[index].state = TAKEN;
    inc_data_count(table); // zvýšíme počet uložených symbolů o 1
    return 0;
}

int delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return ERR_INTERNAL;
    }

    int index = search_symbol(table, key); // najdeme symbol v tabulce
    if (index == -2) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return ERR_INTERNAL;
    }
    if (index != -1) { // pokud symbol byl nalezen
        // uvolníme paměť pro klíč
        free(table->data[index].key);
        table->data[index].key = NULL;
        // uvolníme paměť pro typ
        free(table->data[index].type);
        table->data[index].type = NULL;
        // nastavíme tuto položku jako smazanou
        table->data[index].state = DELETED;
        // snížíme počet uložených symbolů o 1
        dec_data_count(table);
        return 0;
    }

    // pokud jsme došli sem, symbol se nencházel v tabulce a vrátíme chybovou
    // hodnotu
    return -1;
}

TData get_data(TTable *table, char *key, bool *was_successful) {
    // budewme předpokládat neúspěšné nalezení dat
    *was_successful = false;
    TData fail;
    fail.key = "";
    fail.type = "";
    fail.state = FREE;
    // kontrola zda pracujeme s platnou tabulkou
    if (table == NULL) {
        fprintf(stderr, "Tabulka neexistuje\n");
        return fail;
    }

    int index = search_symbol(table, key);
    // kontrola zda se symbol v tabulce nachází
    if (index == -1) {
        fprintf(stderr, "Tento symbol se v tabulce nenachází.\n");
        // pokud se symbol v tabulce nenchází, vrátíme NULL

        return fail;
    }
    // pokud se symbol v tabulce nachází, bylo nalezení dat úspěšné a tedy
    // vrátíme ukazatel na tuto položku
    *was_successful = true;
    return table->data[index];
}

TTable *modify_table_size(TTable *table, int new_capacity) {
    // kontrola zda pracujeme s platnou tabulkou
    if (table == NULL) {
        return NULL;
    }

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
                        "při své původní velikosti.\n");
        return table;
    }
    // pokud se zdařila alokace nové tabulky, jdeme re-hashovat jednotlivé
    // symboly a vložit je do nmové tabulky
    for (int index = 0; index < table->capacity; index++) {
        if (table->data[index].state == TAKEN) {
            int check = insert_symbol(&new_table, table->data[index].key,
                                      table->data[index].type);
            // zkontrolujeme zda vložení bylo úspěšné
            if (check != 0) {
                // pokud nebylo, nová tabulka nebude kompletní a musíme jí proto
                // zrušit
                table_dtor(&new_table);
                fprintf(
                    stderr,
                    "Chyba při vkládání prvků do nové tabulky. Nová tabulka "
                    "se ruší a původní tabulka zůstává při své původní "
                    "velikosti.\n");
                return table;
            }
        }
    }
    // jakmile jsme přehashovali a přesunuli symboly do nové tabulky, můžeme
    // původní tabulku smazat
    table_dtor(&table);
    // vrátíme ukazatel na novou tabulku
    return new_table;
}

void inc_data_count(TTable *table) { table->data_count++; }

void dec_data_count(TTable *table) { table->data_count--; }
