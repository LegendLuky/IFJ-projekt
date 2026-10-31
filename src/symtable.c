#include "symtable.h"
#include "temp_hash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*****************************************************************************
 * TODO: časem udělat jinou hash funkci
 *****************************************************************************/

TTable *table_ctor(int capacity) {
    // kontrola zda je požadovaná kapacita tabulky platná
    if (capacity < 2) {
        return NULL;
    }

    // alokace pro strukturu tabulky
    TTable *table;
    table = calloc(1, sizeof(TTable));

    // kontrola zda se podařila alokace
    if (table == NULL) {
        return NULL;
    }

    // alokace pro jednotlivé symboly
    table->data = calloc(capacity, sizeof(TData));

    // kontrola zda se podařila alokace
    if (table->data == NULL) {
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
        return;
    }

    TTable *table = *table_addr;

    // uvolnění paměti klíčů a typů
    for (int index = 0; index < table->capacity; index++) {

        if (table->data[index].state == TAKEN) {
            free(table->data[index].key);
            table->data[index].key = NULL;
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
        return TABLE_ERR_INVALID_ARG;
    }

    unsigned int index =
        murmur3_32((const uint8_t *)key, strlen(key), 0) % table->capacity;

    unsigned int start_index = index; // uložíme si počáteční pozici

    // hlešdáme dokud jsme neprošli celou tabulku
    for (int i = 0; i < table->capacity; i++) {
        // posouváme se kruhově
        unsigned int current_index = (start_index + i) % table->capacity;

        // pokud narazíme na volnou položku, za touto pozicí už zaručeně nemůže
        // být hledaný symbol
        if (table->data[current_index].state == FREE) {
            break;
        }

        // pokud jsme na zabrané položce a klíč se shoduje s hledaným
        if (table->data[current_index].state == TAKEN &&
            strcmp(table->data[current_index].key, key) == 0) {
            // vracíme aktuální index
            return current_index;
        }
    }

    // pokud jsme došli sem, symbol se v tabulce nenachází
    return TABLE_ERR_NOT_FOUND;
}

int insert_symbol(TTable **table_addr, char *key, DataType type,
                  bool is_mutable) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL) {
        return TABLE_ERR_INVALID_ARG;
    }

    // lokální alias, aby nebylo nutné dělat neustále dvojité dereference
    TTable *table = *table_addr;

    // kontrola, zda je tabulka zaplněná alespoň ze 70% své kapacity
    if (table->data_count * 10 >= table->capacity * 7) {
        // pokud je tabulka naplněná ze 70% kapacity (nebo více) je čas navýšit
        // kapacitu
        // novou tabulku si uložíme bokem, pokud by náhodou selhala alokace
        TTable *temp_table = modify_table_size(table, table->capacity * 2);
        if (temp_table != NULL) {
            // pokud se alokace nové tabulky povedla, můžeme uložit novou adresu
            // a přepojit lokální alias
            *table_addr = temp_table;
            table = temp_table;
        }
        // při neúspěchu budeme používat nadále původní tabulku, dokud se
        // nezaplní na 100%
    }

    // pokud je tabulka kompletně zaplněná, nemůžeme vkládat další symbol
    if (table->data_count >= table->capacity) {
        return TABLE_ERR_FULL;
    }

    // kontrola, zda se symbol nenachází již v tabulce
    if (search_symbol(table, key) != TABLE_ERR_NOT_FOUND) {
        // pokud ano, jedná se o duplicitu
        return TABLE_ERR_DUPLICATE;
    }

    unsigned int index =
        murmur3_32((const uint8_t *)key, strlen(key), 0) % table->capacity;

    // pokud je daný index již obsazený
    while (table->data[index].state == TAKEN) {
        // hledáme nový index dle principu implicitního zřetězení
        index = (index + 1) % table->capacity;
    }

    // jakmile byl nalezen volný index, uložíme data o symbolu
    table->data[index].key = strdup(key);
    if (table->data[index].key == NULL) {
        return TABLE_ERR_ALLOC;
    }
    table->data[index].type = type;
    table->data[index].is_mutable = is_mutable;
    // pokud vložení bylo úspěšné, označíme položku jako zabranou
    table->data[index].state = TAKEN;
    inc_data_count(table); // zvýšíme počet uložených symbolů o 1
    return TABLE_OK;
}

int delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL) {
        return TABLE_ERR_INVALID_ARG;
    }

    int index = search_symbol(table, key); // najdeme symbol v tabulce
    if (index == TABLE_ERR_INVALID_ARG) {
        return TABLE_ERR_INVALID_ARG;
    }
    if (index != TABLE_ERR_NOT_FOUND) { // pokud symbol byl nalezen
        // uvolníme paměť pro klíč
        free(table->data[index].key);
        table->data[index].key = NULL;
        // nastavíme tuto položku jako smazanou
        table->data[index].state = DELETED;
        // snížíme počet uložených symbolů o 1
        dec_data_count(table);
        return TABLE_OK;
    }

    // pokud jsme došli sem, symbol se nencházel v tabulce a vrátíme chybovou
    // hodnotu
    return TABLE_ERR_NOT_FOUND;
}

TData get_data(TTable *table, char *key, bool *was_successful) {
    // budewme předpokládat neúspěšné nalezení dat
    *was_successful = false;
    TData fail;
    fail.key = "";
    fail.type = TYPE_NONE;
    fail.is_mutable = false;
    fail.state = FREE;
    // kontrola zda pracujeme s platnou tabulkou
    if (table == NULL) {
        return fail;
    }

    int index = search_symbol(table, key);
    // kontrola zda se symbol v tabulce nachází
    if (index == TABLE_ERR_NOT_FOUND) {
        // pokud se symbol v tabulce nenchází, vrátíme prázdnou položku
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
        // jinak vracíme původní tabulku
        return table;
    }

    // alokace nové, větší tabulky
    TTable *new_table;
    new_table = table_ctor(new_capacity);
    // kontrola zda se podařila alokovat nová, větší tabulka
    if (new_table == NULL) {
        // jinak vracíme původní tabulku
        return table;
    }
    // pokud se zdařila alokace nové tabulky, jdeme re-hashovat jednotlivé
    // symboly a vložit je do nmové tabulky
    for (int index = 0; index < table->capacity; index++) {
        if (table->data[index].state == TAKEN) {
            // uložíme se aktuální klíč
            char *key = table->data[index].key;
            // spočítáme jeho nový hash
            unsigned int new_index =
                murmur3_32((const uint8_t *)key, strlen(key), 0) % new_capacity;

            // pokud je daný index již obsazený, hledáme jiný podle pravidla
            // implicitního zřetězení
            while (new_table->data[new_index].state != FREE) {
                new_index = (new_index + 1) % new_capacity;
            }
            // napojíme ukazatele na uložené hodnoty
            new_table->data[new_index].key = key;
            new_table->data[new_index].type = table->data[index].type;
            new_table->data[new_index].is_mutable =
                table->data[index].is_mutable;
            new_table->data[new_index].state = TAKEN;
            inc_data_count(new_table);

            // odpojíme původní položky aby je destruktor neuvolňoval
            table->data[index].key = NULL;
            table->data[index].type = TYPE_NONE;
            table->data[index].is_mutable = false;
            table->data[index].state = FREE;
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
