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

#endif