#ifndef SYMTABLE_H
#define SYMTABLE_H
#include "ast.h"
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
 * @brief Struktura popisující stav ukončení operace s tabulkou
 */
typedef enum {
    TABLE_OK = 0,         /**< Bez chyby */
    TABLE_ERR_ALLOC = -1, /**< Nepodařilo se alokovat paměť pro tabulku
                             (případně pro jednotlivou položku v tabulce) */
    TABLE_ERR_INVALID_ARG =
        -2, /**< Neplatná tabulka (předán NULL ukazatel na tabulku)  */
    TABLE_ERR_FULL = -3,      /**< Tabulka je plná (nepovedlo se zvětšení) */
    TABLE_ERR_DUPLICATE = -4, /**< Pokus o vložení duplicitního symbolu*/
    TABLE_ERR_NOT_FOUND = -5  /**< Symbol se v tabulce nenachází */
} TB_result;

/**
 * @brief Struktura uchovávající informace o daném symbolu
 * @param *key Klíč symbolu
 * @param is_mutable značí, zda hodnotu proměnné lze v průběhu měnit (true) nebo
 * zda se jedná o konstantu (false)
 * @param type Datový typ symbolu
 * @param state FREE = index je volný, TAKEN = index je obsazen, DELETED = index
 * je volný, ale už byl předtím obsazen
 */
typedef struct {
    char *key;
    bool is_mutable;
    DataType type;
    TB_index_state state;
} TData;

/**
 * @brief Struktura pro tabulku symbolů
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
 * @param **table_addr adresa tabulky, která se má zrušit
 */
void table_dtor(TTable **table_addr);

/**
 * @brief Zjistí, zda se daný symbol nachází v tabulce
 * @param *table Tabulka, ve které se vyhledá výskyt symbolu
 * @param *key Klíč pro hledaný symbol
 * @return Vrátí index symbolu v tabulce podle jeho klíče, případně error kód
 * podle definice v TB_result pro konkrétní chybu
 */
int search_symbol(TTable *table, char *key);

/**
 * @brief Vloží symbol do tabulky společně s jejími informacemi
 * @param **table_addr Adresa tabulky, do které se vloží symbol
 * @param *key Klíč pro daný symbol
 * @param *type Datový typ symbolu
 * @param is_mutable Identifikátor zda se jedná o proměnnou nebo konstantu
 * @return kód podle definice v TB_result pro danou situaci
 */
int insert_symbol(TTable **table_addr, char *key, DataType type,
                  bool is_mutable);

/**
 * @brief Odstraní symbol z tabulky
 * @param *table Tabulka, ze které se ostraní symbol
 * @param *key Klíč symbolu, který se má odstranit
 * @return kód podle definice v TB_result pro danou situaci
 */
int delete_symbol(TTable *table, char *key);

/**
 * @brief Najde data příslušného symbolu podle klíče
 * @param *table Tabulka, ve které se budou hledat data symbolu
 * @param *key Klíč daného symbolu
 * @param *was_successful hodnota pro kontrolu úspěšného vrácení dat (true =
 * úspěšné, false = neúspěšné)
 * @return Vrátí data uloženého symbolu jako lokální kopii, pokud se
 * symbol nenachází v tabulce nebo předaná tabulka je neplatná, vrátí strukturu
 * s prázdnými hodnotami (key="", type="") ve stavu FREE
 */
TData get_data(TTable *table, char *key, bool *was_successful);

/**
 * @brief Vytvoří novou tabulku s větší kapacitou a provede přehashování symbolů
 * @param *table Tabulka jejíž velikost se bude zvětšovat
 * @param newCapacity nová kapacita tabulky
 * @return Ukazatel na novou tabulku s přehashovanými symboly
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

#endif