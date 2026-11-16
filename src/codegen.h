#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include <stdio.h>
#include <stdbool.h>

/**
 * @brief Hlavní funkce generátoru která projde abstraktní syntaktický strom a vygeneruje cílový kód IFJcode26
 * @param node Ukazatel na kořenový uzel stromu
 */
void cg_generate_from_ast(AstNode *node);

/**
 * @brief Vygeneruje povinnou hlavičku cílového kódu IFJcode26
 */
void cg_generate_header();

/**
 * @brief Vygeneruje návěstí a těla všech vestavěných funkcí 
 */
void cg_generate_builtins();

/**
 * @brief Vygeneruje začátek hlavní funkce programu a globální rámec
 */
void cg_generate_main_start();

/**
 * @brief Vygeneruje korektní ukončení programu
 */
void cg_generate_main_end();

/**
 * @brief Vygeneruje konktext pro novou funkci
 */
void cg_generate_func_start();

/**
 * @brief Samostantý návrat z funkce 
 */
void cg_return();

/**
 * @brief Vygeneruje instrukci pro zavolání funkce podle návěstí 
 */
void cg_call(const char *func_name);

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

/**
 * @brief Vloží celočíselnou hodnotu na vrchol zásobníku 
 */
void cg_push_int(long long value);

/**
 * @brief Vloží desetinnou hodnotu na vrchol zásobníku
 */
void cg_push_double(double value);

/**
 * @brief Vloží řetězec na vrchol zásobníku
 */
void cg_push_string(const char *str);

/**
 * @brief Vloží proměnnou na vrchol zásobníku
 */
void cg_push_var(const char *var_name);

/**
 * @brief Vloží datový typ Unit na vrchol zásobníku
 */
void cg_push_nil();

/**
 * @brief Vyjme výsledek z vrcholu zásobníku a vloží ho do proměnné
 */
void cg_pops_var(const char *var_name);

/**
 * @brief Vyjme nepotřebnou hodnotu z vrcholu zásobníku do globální proměnné
 */
void cg_pops_trash();

/**
 * @brief Sečte dvě hodnoty na zásobníku
 */
void cg_adds();

/**
 * @brief Odečte dvě hodnoty na zásobníku
 */
void cg_subs();

/**
 * @brief Vynásobí dvě hodnoty na zásobníku
 */
void cg_muls();

/**
 * @brief Provede desetinné dělení dvou hodnot na zásobníku
 */
void cg_divs();

/**
 * @brief Vydělí dvě hodnoty ze zásobínku a zaokrouhlí k nule
 */
void cg_idivs();

/**
 * @brief Spojí dva řetězce z vrcholu zásobníku
 */
void cg_concats();

/**
 * @brief Zjistí jestli se dvě hodnoty na zásobníku rovnají
 */
void cg_eqs();

/**
 * @brief Zjistí jestli se dvě hodnoty na zásobníku nerovnají
 */
void cg_neqs();

/**
 * @brief Zjistí jestli je hodnota na zásobníku menší něž druhá hodnota  
 */
void cg_lts();

/**
 * @brief Zjistí jestli je hodnota na zásobníku větší něž druhá hodnota  
 */
void cg_gts();

/**
 * @brief Zjistí jestli je hodnota na zásobníku menší nebo rovna druhé hodnotě  
 */
void cg_lteqs();

/**
 * @brief Zjistí jestli je hodnota na zásobníku větší nebo rovna druhé hodnotě  
 */
void cg_gteqs();

/**
 * @brief Převede celočíselnou hodnotu na vrcholu zásobníku na desetinnou
 */
void cg_int2floats();

/**
 * @brief Vytvoří textové návěští pro skoky
 */
void cg_label(const char *label_name);

/**
 * @brief Vygeneruje nepodmíněný skok na zadané návěští
 */
void cg_jump(const char *label_name);

/**
 * @brief Vygeneruje podmíněný skok na návěští pokud je splněna podmínka
 */
void cg_jump_if_true(const char *label_name);

/**
 * @brief Vygeneruje podmíněný skok na návěští pokud není splněna podmínka
 */
void cg_jump_if_false(const char *label_name);

#endif