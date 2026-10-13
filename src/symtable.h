#pragma once
#include <stdbool.h>

/**
 * @brief Struktura popisující v stav indexu v tabulce
 */
typedef enum {
    FREE,   /**< Položka je aktuálně volná a nebyla nikdy předtím obsazená */
    TAKEN,  /**< Položka je aktuálně obsazená */
    DELETED /**< Položka je aktuálně volná, ale dříve už byla obsazená */
} TB_index_state;

/**
 * @brief Struktura uchovávající informace o daném symbolu
 * @param *key Klíč symbolu
 * @param *type Datový typ symbolu
 * @param state FREE = index je volný, TAKEN = index je obsazen, DELETED = index
 * je volný, ale už byl předtím obsazen
 * @todo implementovat parametr int nextHop pro efektivnější prohledávní mezi
 * synonymy
 */
typedef struct {
    char *key;
    char *type;
    TB_index_state state;
} TData;

/**
 * @brief Struktura pro tabulku symoblů
 * @param *data Pole symbolů včetně jejich informací
 * @param capacity Kapacita tabulky
 * @param data_count Počet aktuálně uložených symbolů
 */
typedef struct {
    TData *data;
    int capacity;
    int data_count;
} TTable;

/**
 * @brief Vytvoří prázdnou tabulku
 * @return Vrátí ukazatel na práznou tabulku, NULL pokud se alokace nepovedla
 */
TTable *table_ctor(int capacity);

/**
 * @brief Zruší tabulku a uvolní paměť
 * @param *table Tabulka, která se má zrušit
 */
void table_dtor(TTable **table);

/**
 * @brief Zjistí, zda se daný symbol nachází v tabulce
 * @param *table Tabulka, ve které se vyhledá výskyt symbolu
 * @param *key Klíč pro hledaný symbol
 * @return Vrátí index symbolu v tabulce podle jeho klíče, -1 pokud se v tabulce
 * nenachází
 */
int search_symbol(TTable *table, char *key);

/**
 * @brief Vloží symbol do tabulky spoelčně s jejími informacemi
 * @param *table Tabulka, do které se vloží symbol
 * @param *key Klíč pro daný symbol
 * @param *type Datový typ symbolu
 * @return 0 = vložení vylo úspěšné, -2 = pokus o vložení do neplatné tabulky,
 * -3 = vkládaný symbol se již v tabulce nachází, -4 = chyba při alokaci paměti,
 * -5 = tabulka má vyčerpanou maximální kapacitu
 */
int insert_symbol(TTable *table, char *key, char *type);

/**
 * @brief Odstraní symbol z tabulky
 * @param *table Tabulka, ze které se ostraní symbol
 * @param *key Klíč symbolu, který se má odstranit
 * @return 0 = smazání bylo úspěšné, -1 = symbol se nenacházel v tabulce, -2 =
 * pokus o mazání z neplatné tabulky
 */
int delete_symbol(TTable *table, char *key);

/**
 * @brief Najde data příslušného symbolu podle klíče
 * @param *table Tabulka, ve které se budou hledat data symbolu
 * @param *key Klíč daného symbolu
 * @return Vrátí data uloženého symbolu, pokud se symbol nenachází v tabulce,
 * vrátí data jako volnou (prázdnou) položku (tzn. state = FREE)
 */
TData get_data(TTable *table, char *key);

/**
 * @brief Změní velikost tabulky
 * @param *table Tabulka jejíž velikost se bude měnit
 * @param newCapacity nová kapacita tabulky
 */
TTable *modify_table_size(TTable *table, int newCapacity);

/**
 * @brief Zvýší počet symbolů v tabulce o 1
 */
void inc_data_count(TTable *table);

/**
 * @brief Sníží počet symbolů v tabulce o 1
 */
void dec_data_count(TTable *table);