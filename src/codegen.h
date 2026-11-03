#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdio.h>
#include <stdbool.h>

/**
 * @brief Vygeneruje povinnou hlavičku cílového kódu IFJcode26
 */
void cg_generate_header();

/**
 * @brief Vygeneruje začátek hlavní funkce programu a inicializaci globálního/dočasného rámce
 */
void cg_generate_main_start();

/**
 * @brief Vygeneruje korektní ukončení programu
 */
void cg_generate_main_end();

/**
* @brief Vypíše přímou celočíselnou konstantu
*/
void cg_print_int(int value);

/**
* @brief Vypíše přímou desetinnou konstantu
*/
void cg_print_double(double value);

/**
* @brief Vypíše přímý řetězec
*/
void cg_print_string(const char *str);

/**
* @brief Vypíše hodnotu promměné
*/
void cg_print_var(const char *var_name);

/**
* @brief Založí proměnnou v lokálním rámci
*/
void cg_var_declare(const char *var_name);

/**
* @brief Přiřadí do proměnné celočíselnou konstantu
*/
void cg_assign_int(const char *var_name, int value);

/**
* @brief Přiřadí do proměnné desetinou konstantu
*/
void cg_assign_double(const char *var_name, double value);

/**
* @brief Přiřadí do proměnné řetězec
*/
void cg_assign_string(const char *var_name, const char *str);

/**
* @brief Přiřadí do proměnné hodnotu z jiné proměnné
*/
void cg_assign_var(const char *target_var, const char *source_var);

#endif