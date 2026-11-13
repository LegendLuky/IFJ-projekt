/**
 * @file symtable.h
 *
 * @brief Hlavičkový soubor popisující veřejné funkce, struktury a enumy tabulky symbolů
 * @author David Jonák (xjonakd00), Lukáš Zwetz (xzwetzl00)
 */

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
    TABLE_ERR_ALLOC = -1, /**< Nepodařilo se alokovat paměť pro tabulku (případně pro jednotlivou položku v tabulce) */
    TABLE_ERR_INVALID_ARG = -2, /**< Neplatná tabulka (předán NULL ukazatel na tabulku)  */
    TABLE_ERR_FULL = -3,        /**< Tabulka je plná (nepovedlo se zvětšení) */
    TABLE_ERR_DUPLICATE = -4,   /**< Pokus o vložení duplicitního symbolu*/
    TABLE_ERR_NOT_FOUND = -5    /**< Symbol se v tabulce nenachází */
} TB_result;

/**
 * @brief Enum popisující stav sémantického zpracování funkce
 */
typedef enum {
    FUNC_PENDING,     /**< Funkce ještě čeká na své zpracování */
    FUNC_IN_PROGRESS, /**< Funkce je právě zpracovávána */
    FUNC_DONE         /**< Funkce už byla zpracována */
} FunctionState;

/**
 * @brief Struktura uchovávající informace o daném symbolu
 */
typedef struct {
    // Společné atributy pro proměnné i funkce
    bool is_function;     /**< Pro jistotu přidán příznak - ale proměnné a funkce by nikdy neměly být v jedné instanci
                             tabulky! */
    char *key;            /**< Klíč (název) symbolu */
    DataType type;        /**< Datový typ proměnné, příp. návratový typ u funkce */
    TB_index_state state; /**< Stav: FREE = volný, TAKEN = obsazen, DELETED = volný, ale už byl předtím obsazen */

    // Atributy pro proměnné
    bool is_mutable; /**< Značí, zda hodnotu proměnné lze v průběhu měnit (true)
                        nebo zda je to konstanta (false) */

    // Atributy pro funkce
    int param_count;       /**< Počet parametrů funkce */
    DataType *param_types; /**< Pole datových typů parametrů funkce (uvolní se v table_dtor/delete_symbol, NULL pokud
                              bez parametrů) */
    FunctionState function_state; /**< Stav sémantické analýzy funkce */
} TData;

/**
 * @brief Struktura pro tabulku symbolů
 */
typedef struct {
    TData *data;    /**< Pole symbolů včetně jejich informací */
    int capacity;   /**< Kapacita tabulky */
    int data_count; /**< Počet aktuálně uložených symbolů */
} TTable;

/**
 * @brief Vytvoří prázdnou tabulku
 *
 * @param capacity Kapacita tabulky
 * @return Vrátí ukazatel na práznou tabulku, NULL pokud se alokace nepovedla
 */
TTable *table_ctor(int capacity);

/**
 * @brief Zruší tabulku a uvolní paměť
 *
 * @param table_addr Adresa tabulky, která se má zrušit
 */
void table_dtor(TTable **table_addr);

/**
 * @brief Zjistí, zda se daný symbol nachází v tabulce
 *
 * @param table Tabulka, ve které se vyhledá výskyt symbolu
 * @param key Klíč pro hledaný symbol
 * @return Vrátí index symbolu v tabulce podle jeho klíče, případně error kód podle definice v TB_result pro konkrétní
 * chybu
 */
int search_symbol(TTable *table, char *key);

/**
 * @brief Vloží symbol (proměnnou) do tabulky společně s jejími informacemi
 *
 * @param table_addr Adresa tabulky, do které se vloží proměnná
 * @param key Klíč pro daný symbol
 * @param type Datový typ symbolu
 * @param is_mutable Identifikátor zda se jedná o proměnnou nebo konstantu
 * @return kód podle definice v TB_result pro danou situaci
 */
TB_result insert_variable(TTable **table_addr, char *key, DataType type, bool is_mutable);

/**
 * @brief Vloží symbol (funkci) do tabulky společně s jejími informacemi
 *
 * @param table_addr Adresa tabulky, do které se vloží funkce
 * @param key Klíč pro daný symbol
 * @param return_type Návratový typ funkce
 * @param param_count Počet parametrů funkce
 * @param param_types Pole s uloženými typy parametrů funkce, předané pole si uvolňuje volající, tabulka si vytváří
 * vlastní kopii
 * @return kód podle definice v TB_result pro danou situaci
 */
TB_result insert_function(TTable **table_addr, char *key, DataType return_type, int param_count, DataType *param_types);

/**
 * @brief Odstraní symbol z tabulky
 *
 * @param table Tabulka, ze které se ostraní symbol
 * @param key Klíč symbolu, který se má odstranit
 * @return kód podle definice v TB_result pro danou situaci
 */
TB_result delete_symbol(TTable *table, char *key);

/**
 * @brief Najde data příslušného symbolu podle klíče
 *
 * @param table Tabulka, ve které se budou hledat data symbolu
 * @param key Klíč daného symbolu
 * @param was_successful hodnota pro kontrolu úspěšného vrácení dat (true = úspěšné, false = neúspěšné)
 * @return Vrátí data uloženého symbolu jako lokální kopii, pokud se symbol nenachází v tabulce nebo předaná tabulka je
 * neplatná, vrátí strukturu s prázdnými hodnotami ve stavu FREE
 */
TData get_data(TTable *table, char *key, bool *was_successful);

/**
 * @brief Vrátí ukazatel na záznam v tabulce
 *
 * @param table Tabulka, ve které se budou hledat data symbolu
 * @param key Klíč daného symbolu
 * @return Ukazatel na záznam TData, NULL pokud záznam neexistuje, ukazatel je platný do příští změny tabulky
 */
TData *get_data_ptr(TTable *table, char *key);

#endif