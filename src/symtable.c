/**
 * @file symtable.c
 *
 * @brief Soubor implementující tabulku symbolů
 * @author David Jonák (xjonakd00), Lukáš Zwetz (xzwetzl00)
 */

#define _POSIX_C_SOURCE 200809L // kvůli používání strdup
#include "symtable.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// ############################################################
// #                                                          #
// #                 PROTOTYPY STATIC FUNKCÍ                  #
// #                                                          #
// ############################################################

/**
 * @brief Zvýší počet symbolů v tabulce o 1
 *
 * @param table Tabulka symbolů
 */
static void inc_data_count(TTable *table);

/**
 * @brief Sníží počet symbolů v tabulce o 1
 *
 * @param table Tabulka symbolů
 */
static void dec_data_count(TTable *table);

/**
 * @brief Převede klíč ve formě řetězce na číslo
 * @param *key Klíč, pro který se bude počítat hash
 * @param len Délka klíče
 * @return Vrátí hash zadaného klíče
 */
static uint32_t bkdr_hash(const uint8_t *key, size_t len);

/**
 * @brief Vytvoří novou tabulku s větší kapacitou a provede přehashování symbolů
 *
 * @param table Tabulka jejíž velikost se bude zvětšovat
 * @param new_capacity Nová kapacita tabulky (musí být větší než současná)
 * @return Ukazatel na novou tabulku s přehashovanými symboly, NULL v případě neúspěchu
 */
static TTable *modify_table_size(TTable *table, int new_capacity);

/**
 * @brief Pomocná funkce pro insert_variable a insert_function, která otestuje platnost vložení
 *
 * @param table_addr Adresa ukazatele na tabulku
 * @param key Název proměnné/funkce
 * @return Chybový kód v případě neúspěchu, index v tabulce v případě úspěchu
 */
static int insert_check(TTable **table_addr, char *key);

// ############################################################
// #                                                          #
// #                IMPLEMENTACE STATIC FUNKCÍ                #
// #                                                          #
// ############################################################

static void inc_data_count(TTable *table) { table->data_count++; }

static void dec_data_count(TTable *table) { table->data_count--; }

static uint32_t bkdr_hash(const uint8_t *key, size_t len) {

    if (key == NULL) {
        return 0;
    }

    uint32_t seed = 131;
    uint32_t hash = 0;

    for (size_t i = 0; i < len; i++) {
        hash = (hash * seed) + (*key);
    }

    return hash;
}

static TTable *modify_table_size(TTable *table, int new_capacity) {
    // kontrola zda pracujeme s platnou tabulkou
    if (table == NULL) {
        return NULL;
    }

    // kontrola zda je nová kapacita tabulky platná
    if (new_capacity <= table->capacity) {
        return NULL;
    }

    // alokace nové, větší tabulky
    TTable *new_table;
    new_table = table_ctor(new_capacity);
    // kontrola zda se podařila alokovat nová, větší tabulka
    if (new_table == NULL) {
        // jinak vracíme původní tabulku
        return NULL;
    }
    // pokud se zdařila alokace nové tabulky, jdeme re-hashovat jednotlivé
    // symboly a vložit je do nové tabulky
    for (int index = 0; index < table->capacity; index++) {
        if (table->data[index].state == TAKEN) {
            // uložíme se aktuální klíč
            char *key = table->data[index].key;
            // spočítáme jeho nový hash
            unsigned int new_index = bkdr_hash((const uint8_t *)key, strlen(key)) % new_capacity;

            // pokud je daný index již obsazený, hledáme jiný podle pravidla
            // implicitního zřetězení
            while (new_table->data[new_index].state != FREE) {
                new_index = (new_index + 1) % new_capacity;
            }
            // napojíme ukazatele na uložené hodnoty
            new_table->data[new_index].key = key;
            new_table->data[new_index].type = table->data[index].type;
            new_table->data[new_index].is_mutable = table->data[index].is_mutable;
            new_table->data[new_index].state = TAKEN;
            new_table->data[new_index].is_function = table->data[index].is_function;
            new_table->data[new_index].param_count = table->data[index].param_count;
            new_table->data[new_index].param_types = table->data[index].param_types;
            new_table->data[new_index].function_state = table->data[index].function_state;
            inc_data_count(new_table);

            // odpojíme původní položky aby je destruktor neuvolňoval
            table->data[index].key = NULL;
            table->data[index].type = TYPE_NONE;
            table->data[index].is_mutable = false;
            table->data[index].state = FREE;
            table->data[index].is_function = false;
            table->data[index].param_count = 0;
            table->data[index].param_types = NULL;
        }
    }
    // jakmile jsme přehashovali a přesunuli symboly do nové tabulky, můžeme původní tabulku smazat
    table_dtor(&table);
    // vrátíme ukazatel na novou tabulku
    return new_table;
}

static int insert_check(TTable **table_addr, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL || key == NULL) {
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
    if (search_symbol(table, key) >= 0) {
        // pokud ano, jedná se o duplicitu
        return TABLE_ERR_DUPLICATE;
    }

    unsigned int index = bkdr_hash((const uint8_t *)key, strlen(key)) % table->capacity;

    // pokud je daný index již obsazený
    while (table->data[index].state == TAKEN) {
        // hledáme nový index dle principu implicitního zřetězení
        index = (index + 1) % table->capacity;
    }

    return index;
}

// ############################################################
// #                                                          #
// #             IMPLEMENTACE VEŘEJNÝCH FUNKCÍ                #
// #                                                          #
// ############################################################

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

            if (table->data[index].param_types != NULL) {
                // uvolníme paměť pro datové typy parametrů
                free(table->data[index].param_types);
                table->data[index].param_types = NULL;
            }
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
    if (table == NULL || key == NULL) {
        return TABLE_ERR_INVALID_ARG;
    }

    unsigned int index = bkdr_hash((const uint8_t *)key, strlen(key)) % table->capacity;

    unsigned int start_index = index; // uložíme si počáteční pozici

    // hledáme dokud jsme neprošli celou tabulku
    for (int i = 0; i < table->capacity; i++) {
        // posouváme se kruhově
        unsigned int current_index = (start_index + i) % table->capacity;

        // pokud narazíme na volnou položku, za touto pozicí už zaručeně nemůže být hledaný symbol
        if (table->data[current_index].state == FREE) {
            break;
        }

        // pokud jsme na zabrané položce a klíč se shoduje s hledaným
        if (table->data[current_index].state == TAKEN && strcmp(table->data[current_index].key, key) == 0) {
            // vracíme aktuální index
            return current_index;
        }
    }

    // pokud jsme došli sem, symbol se v tabulce nenachází
    return TABLE_ERR_NOT_FOUND;
}

TB_result insert_variable(TTable **table_addr, char *key, DataType type, bool is_mutable) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL) {
        return TABLE_ERR_INVALID_ARG;
    }

    int check_result = insert_check(table_addr, key);
    unsigned int index;

    if (check_result < 0) {
        return check_result;
    }

    index = check_result;

    // lokální alias, aby nebylo nutné dělat neustále dvojité dereference
    TTable *table = *table_addr;

    // jakmile byl nalezen volný index, uložíme data o symbolu
    table->data[index].key = strdup(key);
    if (table->data[index].key == NULL) {
        return TABLE_ERR_ALLOC;
    }

    table->data[index].is_function = false;
    table->data[index].type = type;
    table->data[index].is_mutable = is_mutable;
    // pokud vložení bylo úspěšné, označíme položku jako zabranou
    table->data[index].state = TAKEN;
    inc_data_count(table); // zvýšíme počet uložených symbolů o 1
    return TABLE_OK;
}

TB_result insert_function(TTable **table_addr, char *key, DataType return_type, int param_count,
                          DataType *param_types) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table_addr == NULL || *table_addr == NULL || param_count < 0 || (param_count > 0 && param_types == NULL)) {
        return TABLE_ERR_INVALID_ARG;
    }

    int check_result = insert_check(table_addr, key);
    unsigned int index;

    if (check_result < 0) {
        return check_result;
    }

    index = check_result;

    // lokální alias, aby nebylo nutné dělat neustále dvojité dereference
    TTable *table = *table_addr;

    // jakmile byl nalezen volný index, uložíme data o symbolu všechny alokace uděláme do pomocných proměnných, ať v
    // případě chyby později nemáme částečně vyplněná data
    char *key_copy = strdup(key);
    if (key_copy == NULL) {
        return TABLE_ERR_ALLOC;
    }

    // vytvoření vlastní kopie data_types
    DataType *data_types_copy = NULL;

    if (param_count > 0) {
        data_types_copy = malloc(param_count * sizeof(DataType));
        if (data_types_copy == NULL) {
            free(key_copy);
            return TABLE_ERR_ALLOC;
        }
        memcpy(data_types_copy, param_types, param_count * sizeof(DataType));
    }

    table->data[index].key = key_copy;
    table->data[index].is_function = true;
    table->data[index].type = return_type;
    table->data[index].param_count = param_count;
    table->data[index].param_types = data_types_copy;
    table->data[index].function_state = FUNC_PENDING;

    // pokud vložení bylo úspěšné, označíme položku jako zabranou
    table->data[index].state = TAKEN;
    inc_data_count(table); // zvýšíme počet uložených symbolů o 1
    return TABLE_OK;
}

TB_result delete_symbol(TTable *table, char *key) {
    // kontrola, zda pracujeme s platnou tabulkou
    if (table == NULL || key == NULL) {
        return TABLE_ERR_INVALID_ARG;
    }

    int index = search_symbol(table, key); // najdeme symbol v tabulce
    if (index == TABLE_ERR_INVALID_ARG) {
        return TABLE_ERR_INVALID_ARG;
    }
    if (index >= 0) { // pokud symbol byl nalezen
        // uvolníme paměť pro klíč
        free(table->data[index].key);
        table->data[index].key = NULL;

        if (table->data[index].param_types != NULL) {
            // uvolníme paměť pro datové typy parametrů
            free(table->data[index].param_types);
            table->data[index].param_types = NULL;
        }

        // nastavíme tuto položku jako smazanou
        table->data[index].state = DELETED;
        table->data[index].is_function = false;
        table->data[index].is_mutable = false;
        table->data[index].param_count = 0;
        table->data[index].type = TYPE_NONE;
        table->data[index].function_state = FUNC_PENDING;

        // snížíme počet uložených symbolů o 1
        dec_data_count(table);
        return TABLE_OK;
    }

    // pokud jsme došli sem, symbol se nenacházel v tabulce a vrátíme chybovou hodnotu
    return TABLE_ERR_NOT_FOUND;
}

TData get_data(TTable *table, char *key, bool *was_successful) {
    // budeme předpokládat neúspěšné nalezení dat
    TData fail;
    fail.key = NULL;
    fail.type = TYPE_NONE;
    fail.is_mutable = false;
    fail.state = FREE;
    fail.is_function = false;
    fail.param_count = 0;
    fail.param_types = NULL;
    fail.function_state = FUNC_PENDING;

    if (was_successful == NULL) {
        return fail;
    }

    *was_successful = false;

    // kontrola zda pracujeme s platnou tabulkou
    if (table == NULL || key == NULL) {
        return fail;
    }

    int index = search_symbol(table, key);
    // kontrola zda se symbol v tabulce nachází
    if (index < 0) {
        // pokud se symbol v tabulce nenchází, vrátíme prázdnou položku
        return fail;
    }
    // pokud se symbol v tabulce nachází, bylo nalezení dat úspěšné a tedy vrátíme kopii struktury
    *was_successful = true;
    return table->data[index];
}

TData *get_data_ptr(TTable *table, char *key) {
    if (table == NULL || key == NULL) {
        return NULL;
    }

    int index = search_symbol(table, key);
    if (index < 0) {
        return NULL;
    }
    return &table->data[index];
}
