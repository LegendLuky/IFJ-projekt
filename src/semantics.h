#ifndef SEMANTICS_H
#define SEMANTICS_H

#include "ast.h"
#include "error.h"

/**
 * @brief Struktura popisující vestavěnou (built-in) funkci
 */
typedef struct {
    char *name;            /**< Název funkce */
    DataType return_type;  /**< Návratový typ funkce */
    int param_count;       /**< Počet parametrů funkce */
    DataType *param_types; /**< Pole s datovými typy parametrů, NULL pokud
                              param_count = 0*/
} BuiltInInfo;

/**
 * @brief Funkce, která slouží k najití vestavěné funkce (ty budou
 * inicializované v poli)
 *
 * @param name Název funkce
 * @return Ukazatel na funkci v případě úspěchu, v případě neúspěchu NULL
 */
BuiltInInfo *find_builtin(char *name);

/**
 * @brief Rozhoduje, zda je přirazení dvou datových typů v pořádku
 *
 * @param target Cílová proměnná
 * @param source Zdrojová proměnná
 * @return kód podle úspěchu/neúspěchu
 */
ErrorCode check_type_assignment(DataType target, DataType source);

/**
 * @brief Rozhodne o výsledném datovém typu při provedení binární operace
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Aritmetická binární operace (nesmí být relační)
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě
 * neplatné operace
 */
DataType math_operation_output(DataType first, DataType second,
                               AstOp operation);

/**
 * @brief Rozhoduje zda je porovnání dvou proměnných relačním operátorem v
 * pořádku
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Relační binární operace
 * @return kód podle úspěchu/neúspěchu
 */
ErrorCode check_relation_operation(DataType first, DataType second,
                                   AstOp operation);

/**
 * @brief Rozhodne o výsledném datovém typu při provedení unární operace
 *
 * @param operand Zadaný operand
 * @param operation Zadaná unární operace
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě
 * neplatné operace
 */
DataType unary_operation_output(DataType operand, AstOp operation);

#endif