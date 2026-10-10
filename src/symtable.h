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
 * @param free Zda je tento index v tabulce volný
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
 * @return Vrátí ukazatel na práznou tabulku
 */
TTable *table_ctor(int capacity);

/**
 * @brief Zruší tabulku a uvolní paměť
 * @param *table Tabulka, která se má zrušit
 */
void table_dtor(TTable *table);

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
 * @return true/false - chybu obvykle při duplicitním vložení
 */
bool insert_symbol(TTable *table, char *key, char *type);

/**
 * @brief Odstraní symbol z tabulky
 * @param *table Tabulka, ze které se ostraní symbol
 * @param *key Klíč symbolu, který se má odstranit
 */
void delete_symbol(TTable *table, char *key);

/**
 * @brief Najde data příslušného symbolu podle klíče
 * @param *table Tabulka, ve které se budou hledat data symbolu
 * @param *key Klíč daného symbolu
 * @return Vrátí data uloženého symbolu
 */
TData get_data(TTable *table, char *key);

/**
 * @brief Změní velikost tabulky
 * @param *table Tabulka jejíž velikost se bude měnit
 * @param newCapacity nová kapacita tabulky
 */
void modify_table_size(TTable *table, int newCapacity);

/**
 * @brief Zvýší počet symbolů v tabulce o 1
 */
void inc_data_count(TTable *table);

/**
 * @brief Sníží počet symbolů v tabulce o 1
 */
void dec_data_count(TTable *table);