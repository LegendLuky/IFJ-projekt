/**
 * @file codegen.c
 *
 * @brief Soubor implementující generátor cílového jazyka IFJcode26
 * @author Filip Kvasnička (xkvasnf00)
 */

#include "codegen.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

    // # STRUKTURY # //

/**
 * @brief Struktura pro evidenci již deklarovaných proměnných v rámci jedné funkce 
 */
typedef struct {
    const char **names;     /**< Dynamické pole ukazatelů pro názvy deklarovaných proměnných */
    size_t count;           /**< Aktuální počet uložených proměnných v seznamu */
    size_t capacity;        /**< Aktuální alokovaná kapacita pro pole names */
} DeclaredVarList;

/**
 * @brief Záznam mapující původní název proměnné na její unikátní identifikátor v rámci rozsahu platnosti
 */
typedef struct {
    char *orig_name;        /**< Původní název proměnné ze zdrojového kódu */
    char *unique_name;      /**< Unikátní název proměnné pro IFJcode26 (nebo NULL pro parametry funkce) */
} ScopeEntry;

/**
 * @brief Zásobník rozsahů platnosti pro řešení zastiňování lokálních proměnných v rámci jedné funkce
 */
typedef struct {
    ScopeEntry *entries;    /**< Dynamické pole záznamů aktivních proměnných v aktuálních blocích */
    size_t count;           /**< Aktuální počet záznamů na zásobníku */
    size_t capacity;        /**< Aktuální alokovaná kapacita pole entries */

    int counter;            /**< Čítač pro generování unikátních přípon */
} Scope;

/** Globální proměnná pro počítání návěstí */
static int label_counter = 0;

    // # PROTOTYPY STATIC FUNKCÍ # //

/**
 * @brief Vygeneruje povinnou hlavičku cílového kódu IFJcode26
 */
static void cg_generate_header(void);

/**
 * @brief Vygeneruje návěstí a těla všech vestavěných funkcí 
 */
static void cg_generate_builtins(void);

/**
 * @brief Vygeneruje začátek hlavní funkce programu a globální rámec
 */
static void cg_generate_main_start(void);

/**
 * @brief Vygeneruje korektní ukončení programu
 */
static void cg_generate_main_end(void);

/**
 * @brief Vygeneruje konktext pro novou funkci
 */
static void cg_generate_func_start(void);

/**
 * @brief Samostantý návrat z funkce 
 */
static void cg_return(void);

/**
 * @brief Vygeneruje instrukci pro zavolání funkce podle návěstí 
 */
static void cg_call(const char *func_name);

/**
 * @brief Pomocná funkce pro výpis řetězce s escape pravidly
 *
 * @param str Ukazatel na zpracovávaný řetězec
 */ 
static void cg_print_escaped_string(const char *str);

/**
 * @brief Založí proměnnou v lokálním rámci
 */
static void cg_var_declare(const char *var_name);

/**
 * @brief Pomocná funkce pro převod z řetězce a filtraci '_' z celočíselných literálů
 *
 * @param str Ukazatel na převádění řetězec 
 * @return Celé číslo bez podržítek 
 */ 
static long long cg_filter_int_literal(const char *str);

/**
 * @brief Pomocná funkce pro převod z řetězce na desetinný číselný literál bez oddělovačů '_'
 *
 * @param str Ukazatel na převádění řetězec 
 * @return Desetinné číslo bez podržítek 
 */ 
static double cg_filter_double_literal(const char *str);

/**
 * @brief Vloží celočíselnou hodnotu na vrchol zásobníku 
 */
static void cg_push_int(long long value);

/**
 * @brief Vloží desetinnou hodnotu na vrchol zásobníku
 */
static void cg_push_double(double value);

/**
 * @brief Vloží řetězec na vrchol zásobníku
 */
static void cg_push_string(const char *str);

/**
 * @brief Vloží proměnnou na vrchol zásobníku
 */
static void cg_push_var(const char *var_name);

/**
 * @brief Vloží datový typ Unit na vrchol zásobníku
 */
static void cg_push_nil(void);

/**
 * @brief Vyjme výsledek z vrcholu zásobníku a vloží ho do proměnné
 */
static void cg_pops_var(const char *var_name);

/**
 * @brief Vyjme nepotřebnou hodnotu z vrcholu zásobníku do globální proměnné
 */
static void cg_pops_trash(void);

/**
 * @brief Sečte dvě hodnoty na zásobníku
 */
static void cg_adds(void);

/**
 * @brief Odečte dvě hodnoty na zásobníku
 */
static void cg_subs(void);

/**
 * @brief Vynásobí dvě hodnoty na zásobníku
 */
static void cg_muls(void);

/**
 * @brief Provede desetinné dělení dvou hodnot na zásobníku
 */
static void cg_divs(void);

/**
 * @brief Vydělí dvě hodnoty ze zásobínku a zaokrouhlí k nule
 */
static void cg_idivs(void);

/**
 * @brief Spojí dva řetězce z vrcholu zásobníku
 */
static void cg_concats(void);

/**
 * @brief Zjistí jestli se dvě hodnoty na zásobníku rovnají
 */
static void cg_eqs(void);

/**
 * @brief Zjistí jestli se dvě hodnoty na zásobníku nerovnají
 */
static void cg_neqs(void);

/**
 * @brief Zjistí jestli je hodnota na zásobníku menší něž druhá hodnota  
 */
static void cg_lts(void);

/**
 * @brief Zjistí jestli je hodnota na zásobníku větší něž druhá hodnota  
 */
static void cg_gts(void);

/**
 * @brief Zjistí jestli je hodnota na zásobníku menší nebo rovna druhé hodnotě  
 */
static void cg_lteqs(void);

/**
 * @brief Zjistí jestli je hodnota na zásobníku větší nebo rovna druhé hodnotě  
 */
static void cg_gteqs(void);

/**
 * @brief Převede celočíselnou hodnotu na vrcholu zásobníku na desetinnou
 */
static void cg_int2floats(void);

/**
 * @brief Vytvoří textové návěští pro skoky
 */
static void cg_label(const char *label_name);

/**
 * @brief Vygeneruje nepodmíněný skok na zadané návěští
 */
static void cg_jump(const char *label_name);

/**
 * @brief Vygeneruje podmíněný skok na návěští pokud není splněna podmínka
 */
static void cg_jump_if_false(const char *label_name);

/**
 * @brief Při selhání alokace paměti ukončí překladač s kódem 99
 */
static void cg_alloc_err(void);

/**
 * @brief Zjistí jestli se název proměnné už v seznamu vyskytuje
 *
 * @param list Ukazatel na seznam deklarovaných proměnných
 * @param name Jméno hledané proměnné
 * @return True pokud se proměnná v seznamu vyskytuje, False pokud ne
 */
static bool cg_var_list_contains(const DeclaredVarList *list, const char *name);

/**
 * @brief Vloží nový název proměnné do seznamu
 *
 * @param list Ukazatel na seznam deklarovaných proměnných
 * @param name Jméno nové proměnné 
 */
static void cg_var_list_add(DeclaredVarList *list, const char *name);

/**
 * @brief Rekurzivně projde tělo funkce a uloží do seznamu všechny unikátní lokální proměnné a deklaruje je
 *
 * @param node Aktuálně zpracovávaný uzel AST
 * @param list Ukazatel na seznam deklarovaných proměnných
 */
static void cg_collect_vars(AstNode *node, DeclaredVarList *list);

/**
 * @brief Vytkne všechny lokální deklarace proměnných z těla funkce na její začátek
 *
 * @param params Ukazatel na první parametr funkce 
 * @param body Ukazatel na kořenový uzel těla funkce 
 */
static void cg_vars_declarations(AstNode *params, AstNode *body);

/**
 * @brief Vytvoří dynamicky alokovanou kopii zadaného řetězce
 *
 * @param str Ukazatel na zdrojový řetězec
 * @return Ukazatel na nově alokovanou kopii řetězce
 */
static char *cg_strdup(const char *str);

/**
 * @brief Vloží nový záznam o mapování názvu proměnné na vrchol zásobníku rozsahů platnosti
 *
 * @param s Ukazatel na zásobník rozsahů platnosti
 * @param orig Původní název proměnné ze zdrojového kódu
 * @param unique Dynamicky alokovaný unikátní název proměnné pro IFJcode26
 */
static void cg_scope_push(Scope *s, const char *orig, char *unique);

/**
 * @brief Odstraní a uvolní záznamy ze zásobníku rozsahů platnosti až po zadanou značku
 *
 * @param s Ukazatel na zásobník rozsahů platnosti
 * @param mark Cílový počet prvků, na který se má zásobník zkrátit
 */
static void cg_scope_pop_to(Scope *s, size_t mark);

/**
 * @brief Uvolní veškerou paměť alokovanou uvnitř struktury Scope
 *
 * @param s Ukazatel na zásobník rozsahů platnosti
 */
static void cg_scope_free(Scope *s);

/**
 * @brief Zaregistruje novou lokální proměnnou v aktuálním rozsahu platnosti a přepíše její název na unikátní tvar
 *
 * @param s Ukazatel na zásobník rozsahů platnosti
 * @param node Uzel AST definice proměnné
 */
static void cg_scope_define(Scope *s, AstNode *node);

/**
 * @brief Vyhledá nejvnitřnější platnou proměnnou daného jména a aktualizuje její název v uzlu AST
 *
 * @param s Ukazatel na zásobník rozsahů platnosti
 * @param node Uzel AST s odkazem na proměnnou
 */
static void cg_scope_lookup(const Scope *s, AstNode *node);

/**
 * @brief Rekurzivně projde tělo funkce a přejmenuje lokální proměnné tak aby nedocházelo ke kolizím při zastiňování
 *
 * @param node Aktuálně zpracovávaný uzel AST
 * @param s Ukazatel na zásobník rozsahů platnosti
 */
static void cg_rename(AstNode *node, Scope *s);

/**
 * @brief Připraví funkci před generováním kódu – vyřeší zastiňování proměnných a vytkne deklarace na začátek
 *
 * @param params Ukazatel na první parametr funkce
 * @param body Ukazatel na kořenový uzel těla funkce
 */
static void cg_prepare_func(AstNode *params, AstNode *body);

    // # IMPLEMETACE FUNKCÍ # //

static void cg_generate_header(void) {
    printf(".IFJcode26\n");
    printf("DEFVAR GF@$$trash\n");  //Pomocná proměnná pro nepotřebné hodnoty ze zásobníku 
    printf("DEFVAR GF@$$tmp1\n");
    printf("DEFVAR GF@$$tmp2\n");
    printf("DEFVAR GF@$$tmp3\n");
    printf("DEFVAR GF@$$tmp4\n");
    printf("CALL $$main\n");
    printf("CLEARS\n");
    printf("EXIT int@0\n");

    cg_generate_builtins();
}

static void cg_generate_builtins(void) {
    // ** print(value: Any): Unit **
    printf("LABEL print\n");
    printf("POPS GF@$$tmp1\n");
    printf("TYPE GF@$$tmp2 GF@$$tmp1\n");
    printf("JUMPIFEQ $$print_unit GF@$$tmp2 string@nil\n");
    printf("WRITE GF@$$tmp1\n");
    printf("JUMP $$print_end\n");
    printf("LABEL $$print_unit\n");
    printf("WRITE string@()\n");
    printf("LABEL $$print_end\n");
    printf("PUSHS nil@nil\n");
    printf("RETURN\n");

    // ** readLine(): String **
    printf("LABEL readLine\n");
    printf("READ GF@$$tmp1 string\n");
    printf("TYPE GF@$$tmp2 GF@$$tmp1\n");
    printf("JUMPIFEQ $$readline_eof GF@$$tmp2 string@nil\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");
    printf("LABEL $$readline_eof\n");
    printf("PUSHS string@\n");
    printf("RETURN\n");

    // ** readInt(): Int **
    printf("LABEL readInt\n");
    printf("READ GF@$$tmp1 int\n");
    printf("TYPE GF@$$tmp2 GF@$$tmp1\n");
    printf("JUMPIFEQ $$readint_err GF@$$tmp2 string@nil\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");
    printf("LABEL $$readint_err\n");
    printf("PUSHS int@0\n");
    printf("RETURN\n");

    // ** readDouble(): Double **
    printf("LABEL readDouble\n");
    printf("READ GF@$$tmp1 float\n");
    printf("TYPE GF@$$tmp2 GF@$$tmp1\n");
    printf("JUMPIFEQ $$readdouble_err GF@$$tmp2 string@nil\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");
    printf("LABEL $$readdouble_err\n");
    printf("PUSHS float@0x0p+0\n");
    printf("RETURN\n");

    // ** toStr(value: Any): String **
    printf("LABEL toStr\n");
    printf("POPS GF@$$tmp1\n");
    printf("TYPE GF@$$tmp2 GF@$$tmp1\n");

    printf("JUMPIFEQ $$tostr_string GF@$$tmp2 string@string\n");
    printf("JUMPIFEQ $$tostr_int GF@$$tmp2 string@int\n");
    printf("JUMPIFEQ $$tostr_float GF@$$tmp2 string@float\n");
    printf("PUSHS string@()\n");
    printf("RETURN\n");

    printf("LABEL $$tostr_string\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");

    printf("LABEL $$tostr_int\n");
    printf("INT2STR GF@$$tmp1 GF@$$tmp1\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");

    printf("LABEL $$tostr_float\n");
    printf("FLOAT2STR GF@$$tmp1 GF@$$tmp1\n");
    printf("PUSHS GF@$$tmp1\n");
    printf("RETURN\n");

    // ** toInt(value: Double): Int **
    printf("LABEL toInt\n");
    printf("FLOAT2INTS\n");
    printf("RETURN\n");

    // ** strLength(value: String): Int **
    printf("LABEL strLength\n");
    printf("POPS GF@$$tmp1\n");
    printf("STRLEN GF@$$tmp2 GF@$$tmp1\n");
    printf("PUSHS GF@$$tmp2\n");
    printf("RETURN\n");

    // ** subStr(value: String, start: Int, end: Int): String **
    printf("LABEL subStr\n");
    printf("POPS GF@$$tmp3\n");     // end
    printf("POPS GF@$$tmp2\n");     // start
    printf("POPS GF@$$tmp1\n");     // value
    printf("STRLEN GF@$$tmp4 GF@$$tmp1\n");

    // Kontroly: 
    // start < 0
    printf("LT GF@$$trash GF@$$tmp2 int@0\n");
    printf("JUMPIFEQ $$substr_err GF@$$trash bool@true\n");

    // end < 0
    printf("LT GF@$$trash GF@$$tmp3 int@0\n");
    printf("JUMPIFEQ $$substr_err GF@$$trash bool@true\n");

    // start > end
    printf("GT GF@$$trash GF@$$tmp2 GF@$$tmp3\n");
    printf("JUMPIFEQ $$substr_err GF@$$trash bool@true\n");

    // start >= strLength(value)
    printf("LT GF@$$trash GF@$$tmp2 GF@$$tmp4\n");
    printf("NOT GF@$$trash GF@$$trash\n");
    printf("JUMPIFEQ $$substr_err GF@$$trash bool@true\n");

    //end > strLength(value)
    printf("GT GF@$$trash GF@$$tmp3 GF@$$tmp4\n");
    printf("JUMPIFEQ $$substr_err GF@$$trash bool@true\n");

    printf("MOVE GF@$$tmp4 string@\n");

    // Smyčka dokud je start menší jak end
    printf("LABEL $$substr_loop\n");
    printf("LT GF@$$trash GF@$$tmp2 GF@$$tmp3\n");  
    printf("JUMPIFEQ $$substr_end GF@$$trash bool@false\n");

    printf("GETCHAR GF@$$trash GF@$$tmp1 GF@$$tmp2\n");     // Získání symbolu v tmp1 na pozici tmp2
    printf("CONCAT GF@$$tmp4 GF@$$tmp4 GF@$$trash\n");      // Přičtení symbolu do výsledného tmp4
    printf("ADD GF@$$tmp2 GF@$$tmp2 int@1\n");              // Pozice tmp2 = tmp2 + 1
    printf("JUMP $$substr_loop\n");                         // Skok na začátek smyčky

    printf("LABEL $$substr_end\n");
    printf("PUSHS GF@$$tmp4\n");
    printf("RETURN\n");

    printf("LABEL $$substr_err\n");
    printf("EXIT int@40\n");

    // ** ord(value: String, index: Int): Int **
    printf("LABEL ord\n");
    printf("POPS GF@$$tmp2\n");     // index
    printf("POPS GF@$$tmp1\n");     // value
    printf("STRLEN GF@$$tmp3 GF@$$tmp1\n");     // length

    // Kontrola jestli je index v rozsahu 
    printf("LT GF@$$trash GF@$$tmp2 int@0\n");
    printf("JUMPIFEQ $$ord_err GF@$$trash bool@true\n");

    printf("LT GF@$$trash GF@$$tmp2 GF@$$tmp3\n");
    printf("JUMPIFEQ $$ord_err GF@$$trash bool@false\n");

    printf("STRI2INT GF@$$tmp3 GF@$$tmp1 GF@$$tmp2\n");
    printf("PUSHS GF@$$tmp3\n");
    printf("RETURN\n");

    printf("LABEL $$ord_err\n");
    printf("PUSHS int@-1\n");
    printf("RETURN\n");

    // ** chr(code: Int): String **
    printf("LABEL chr\n");
    printf("INT2CHARS\n");
    printf("RETURN\n");
}

static void cg_generate_main_start(void) {
    printf("LABEL $$main\n");
    printf("CREATEFRAME\n");
    printf("PUSHFRAME\n");
}

static void cg_generate_main_end(void) {
    printf("POPFRAME\n");
    printf("RETURN\n");
}

static void cg_generate_func_start(void) {
    printf("CREATEFRAME\n");
    printf("PUSHFRAME\n");
}

static void cg_return(void) {
    printf("POPFRAME\n");
    printf("RETURN\n");
}

static void cg_call(const char *func_name) {
    printf("CALL %s\n", func_name);
}

static void cg_print_escaped_string(const char *str) {
    if(str == NULL) {
        return;
    }

    for(size_t i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];

        if((c <= 32) || (c == 35) || (c == 92)) {
            printf("\\%03d", c);
        } else {
            putchar(c);
        }
    }
}

static void cg_var_declare(const char *var_name) {
    printf("DEFVAR LF@%s\n", var_name);
}

static long long cg_filter_int_literal(const char *str) {
    char buf[64];
    size_t j = 0;

    for(size_t i = 0; str[i] != '\0' && j < sizeof(buf) - 1; i++) {
        if(str[i] != '_') {     // Vynechá všechny symboly podržítka
            buf[j] = str[i];
            j++;
        }
    }

    buf[j] = '\0';
    return strtoll(buf, NULL, 10);
}

static double cg_filter_double_literal(const char *str) {
    char buf[128];
    size_t j = 0;

    for(size_t i = 0; str[i] != '\0' && j < sizeof(buf) - 1; i++) {
        if(str[i] != '_') {
            buf[j] = str[i];
            j++;
        }
    }

    buf[j] = '\0';
    return strtod(buf, NULL);
}

// Vkládání hodnot na vrchol zásobníku 
static void cg_push_int(long long value) {
    printf("PUSHS int@%lld\n", value);
}

static void cg_push_double(double value) {
    printf("PUSHS float@%a\n", value);
}

static void cg_push_string(const char *str) {
    printf("PUSHS string@");
    cg_print_escaped_string(str);
    printf("\n");
}

static void cg_push_var(const char *var_name) {
    printf("PUSHS LF@%s\n", var_name);
}

static void cg_push_nil(void) {
    printf("PUSHS nil@nil\n");
}

// Vyjmutí výsledku výrazu ze zásobníku do cílové proměnné 
static void cg_pops_var(const char *var_name) {
    printf("POPS LF@%s\n", var_name);
}

static void cg_pops_trash(void) {
    printf("POPS GF@$$trash\n");
}

// Základní aritmetika 
static void cg_adds(void) {
    printf("ADDS\n");
}

static void cg_subs(void) {
    printf("SUBS\n");
}

static void cg_muls(void) {
    printf("MULS\n");
}

static void cg_divs(void) {
    printf("DIVS\n");
}

static void cg_idivs(void) {
    printf("IDIVS\n");
}

static void cg_concats(void) {
    printf("POPS GF@$$tmp2\n");     // Druhý řetězec
    printf("POPS GF@$$tmp1\n");     // První řetězec
    printf("CONCAT GF@$$tmp1 GF@$$tmp1 GF@$$tmp2\n");
    printf("PUSHS GF@$$tmp1\n");
}

// Relační operátory
static void cg_eqs(void) {
    printf("EQS\n");
}

static void cg_neqs(void) {
    printf("EQS\n");
    printf("NOTS\n");
}

static void cg_lts(void) {
    printf("LTS\n");
}

static void cg_gts(void) {
    printf("GTS\n");
}

static void cg_lteqs(void) {
    printf("GTS\n");
    printf("NOTS\n");
}

static void cg_gteqs(void) {
    printf("LTS\n");
    printf("NOTS\n");
}

// Převod z celočíselné hodnoty na desetinnou 
static void cg_int2floats(void) {
    printf("INT2FLOATS\n");
}

static void cg_label(const char *label_name) {
    printf("LABEL %s\n", label_name);
}

static void cg_jump(const char *label_name) {
    printf("JUMP %s\n", label_name);
}

static void cg_jump_if_false(const char *label_name) {
    printf("PUSHS bool@false\n");
    printf("JUMPIFEQS %s\n", label_name);
}

static void cg_alloc_err(void) {
    exit(99);
}

static bool cg_var_list_contains(const DeclaredVarList *list, const char *name) {
    for(size_t i = 0; i < list->count; i++) {
        if(strcmp(list->names[i], name) == 0) {
            return true;
        }
    }
    return false;
}

static void cg_var_list_add(DeclaredVarList *list, const char *name) {
    if(list->count >= list->capacity) {
        size_t new_cap = 0;
        if(list->capacity == 0) {
            new_cap = 16;
        } else {
            new_cap = list->capacity * 2;
        }

        const char **new_names = realloc(list->names, new_cap * sizeof(const char *));
        if(new_names == NULL) {
            cg_alloc_err();
        }

        list->names = new_names;
        list->capacity = new_cap;
    }

    list->names[list->count] = name;
    list->count++;
}

static void cg_collect_vars(AstNode *node, DeclaredVarList *list) {
    if(node == NULL) {
        return;
    }

    if((node->type == AST_VAL_DEF) || (node->type == AST_VAR_DEF)) {
        if((node->value != NULL) && (!cg_var_list_contains(list, node->value))) {
            cg_var_list_add(list, node->value);
            cg_var_declare(node->value);
        }
    }

    cg_collect_vars(node->left, list);
    cg_collect_vars(node->right, list);
    cg_collect_vars(node->third, list);
    cg_collect_vars(node->next, list);
}

static void cg_vars_declarations(AstNode *params, AstNode *body) {
    DeclaredVarList list = {NULL, 0, 0};

    AstNode *param = params;
    while(param != NULL) {
        if((param->value != NULL) && (!cg_var_list_contains(&list, param->value))) {
            cg_var_list_add(&list, param->value);
        }

        param = param->next;
    }

    cg_collect_vars(body, &list);
    free(list.names);
}

static char *cg_strdup(const char *str) {
    size_t len = strlen(str) + 1;
    char *copy = malloc(len);

    if(copy != NULL) {
        memcpy(copy, str, len);
    } else {
        cg_alloc_err();
    }

    return copy;
}

static void cg_scope_push(Scope *s, const char *orig, char *unique) {
    if(s->count >= s->capacity) {
        size_t new_cap = 0;
        if(s->capacity == 0) {
            new_cap = 16;
        } else {
            new_cap = s->capacity * 2;
        }

        ScopeEntry *tmp = realloc(s->entries, new_cap * sizeof(ScopeEntry));
        if(tmp == NULL) {
            cg_alloc_err();
        }

        s->entries = tmp;
        s->capacity = new_cap;
    }

    s->entries[s->count].orig_name = cg_strdup(orig);
    s->entries[s->count].unique_name = unique;
    s->count++;
}

static void cg_scope_pop_to(Scope *s, size_t mark) {
    while(s->count > mark) {
        s->count--;
        free(s->entries[s->count].orig_name);
        free(s->entries[s->count].unique_name);
    }
}

static void cg_scope_free(Scope *s) {
    cg_scope_pop_to(s, 0);
    free(s->entries);
}

static void cg_scope_define(Scope *s, AstNode *node) {
    if((node == NULL) || (node->value == NULL)) {
        return;
    }

    size_t len = strlen(node->value) + 16;
    char *unique = malloc(len);

    if(unique == NULL) {
        cg_alloc_err();
    }

    s->counter++;
    snprintf(unique, len, "%s$%d", node->value, s->counter);

    cg_scope_push(s, node->value, unique);
    free(node->value);
    node->value = cg_strdup(unique);
    
}

static void cg_scope_lookup(const Scope *s, AstNode *node) {
    if((node == NULL) || (node->value == NULL)) {
        return;
    }

    for(size_t i = s->count; i > 0; i--) {
        const ScopeEntry *e = &s->entries[i - 1];
        if(strcmp(e->orig_name, node->value) == 0) {
            if(e->unique_name != NULL) {
                free(node->value);
                node->value = cg_strdup(e->unique_name);
            }

            return;
        }
    }
}

static void cg_rename(AstNode *node, Scope *s) {
    if(node == NULL) {
        return;
    }

    switch(node->type) {
        case AST_BLOCK: {

            size_t mark = s->count;
            for(AstNode *an = node->left; an != NULL; an = an->next) {
                cg_rename(an, s);   
            }
            cg_scope_pop_to(s, mark);
            break;
        }

        case AST_VAL_DEF:
        case AST_VAR_DEF:
            cg_rename(node->left, s);
            cg_scope_define(s, node);
            break;

        case AST_ASSIGN:
            cg_rename(node->left, s);
            cg_scope_lookup(s, node);
            break;

        case AST_ID:
            cg_scope_lookup(s, node);
            break;

        case AST_CALL:
            for(AstNode * a = node->left; a != NULL; a = a->next) {
                cg_rename(a, s);
            }
            break;

        default:
            cg_rename(node->left, s);
            cg_rename(node->right, s);
            cg_rename(node->third, s);
            break;
    }
}

static void cg_prepare_func(AstNode *params, AstNode *body) {
    Scope s = {NULL, 0, 0, 0};
    for(AstNode *p = params; p != NULL; p = p->next) {
        if(p->value != NULL) {
            cg_scope_push(&s, p->value, NULL);
        }
    }

    cg_rename(body, &s);
    cg_scope_free(&s);

    cg_vars_declarations(params, body);
}

// Průchod AST 
void cg_generate_from_ast(AstNode *node) {
    if(node == NULL) {
        return;
    }

    // Průchod stromu podle typu uzlu
    switch(node->type) {
        case AST_PROGRAM: {
            cg_generate_header();

            AstNode *current_func = node->left;
            while(current_func != NULL) {
                cg_generate_from_ast(current_func);
                current_func = current_func->next;
            }

            break;
        }

        case AST_MAIN_FUNC:
            // Generování těla hlavní funkce main
            cg_generate_main_start();
            
            if(node->right != NULL) {
                cg_prepare_func(NULL, node->right);
                cg_generate_from_ast(node->right);
            }

            cg_generate_main_end();
            break;

        case AST_FUNC:
            // Návěstí funkce 
            cg_label(node->value);

            cg_generate_func_start();

            // Zpracování parametrů
            if(node->left != NULL) {
                cg_generate_from_ast(node->left);
            }

            // Tělo funkce
            if(node->right != NULL) {
                cg_prepare_func(node->left, node->right);
                cg_generate_from_ast(node->right);
            }

            // Implicitní návrat z funkce 
            cg_push_nil();
            cg_return();

            break;
        case AST_PARAM:
            // Zanoření na konec seznamu
            if(node->next != NULL) {
                cg_generate_from_ast(node->next);
            }

            // Postupné ukládání hodnot od konce zásobníku
            cg_var_declare(node->value);
            cg_pops_var(node->value);

            break;

        case AST_BLOCK: {
            AstNode *current_stmt = node->left;

            while(current_stmt != NULL) {
                cg_generate_from_ast(current_stmt);
                if(current_stmt->type == AST_CALL) {
                    cg_pops_trash();
                }
                current_stmt = current_stmt->next;
            }

            break;
        }
        case AST_VAL_DEF:
        case AST_VAR_DEF:

            if(node->left != NULL) {
                cg_generate_from_ast(node->left);
                cg_pops_var(node->value);
            }

            break;
        case AST_ASSIGN:
            cg_generate_from_ast(node->left);
            cg_pops_var(node->value);

            break;
        case AST_IF: {
            // Návěstí pro skoky
            char label_else[32];
            char label_end[32];

            sprintf(label_else, "$$if_else_%d", label_counter);
            sprintf(label_end, "$$if_end_%d", label_counter);
            label_counter++;

            // Vyhodnocení podmínky
            cg_generate_from_ast(node->left);

            // Skok do větve else pokud je podmínka nepravda 
            cg_jump_if_false(label_else);

            // Větev then
            cg_generate_from_ast(node->right);
            cg_jump(label_end);

            // Větev else 
            cg_label(label_else);
            if(node->third != NULL) {
                cg_generate_from_ast(node->third);
            }

            // Konec if
            cg_label(label_end);
            break;
        }

        case AST_WHILE: {
            // Návěstí pro skoky
            char label_start[32];
            char label_end[32];

            sprintf(label_start, "$$while_start_%d", label_counter);
            sprintf(label_end, "$$while_end_%d", label_counter);
            label_counter++;

            // Začátek cyklu while
            cg_label(label_start);

            // Vyhodnocení podmínky
            cg_generate_from_ast(node->left);

            // Skok z cyklu pokud podmínka není pravdivá
            cg_jump_if_false(label_end);

            // Tělo cyklu
            cg_generate_from_ast(node->right);

            // Skok na začátek
            cg_jump(label_start);

            // Konec
            cg_label(label_end);
            break;
        }

        case AST_EXPR_STMT:
            if(node->left != NULL) {
                cg_generate_from_ast(node->left);
                cg_pops_trash();
            }

            break;
        case AST_RETURN:
            if(node->left != NULL) {
                cg_generate_from_ast(node->left);
                if(node->data_type == TYPE_UNIT) {
                    cg_pops_trash();
                    cg_push_nil();
                }
            } else {
                cg_push_nil();
            }

            cg_return();
            break;

        case AST_BINARY:
            cg_generate_from_ast(node->left);
            cg_generate_from_ast(node->right);

            switch(node->op) {
                case OP_ADD:
                    if(node->data_type == TYPE_STRING) {
                        cg_concats();
                    } else {
                        cg_adds();
                    }
                    break;

                case OP_SUB:
                    cg_subs();
                    break;
                case OP_MUL:
                    cg_muls();
                    break;
                case OP_DIV:
                    if(node->data_type == TYPE_INT) {   // Celočíselný výsledek zaokrouhlený k nule
                        cg_idivs();
                    } else {                            // Desetinný výsledek
                        cg_divs();
                    }
                    break;

                case OP_EQ:
                    cg_eqs();
                    break;
                case OP_NEQ:
                    cg_neqs();
                    break;
                case OP_LT:
                    cg_lts();
                    break;
                case OP_GT:
                    cg_gts();
                    break;
                case OP_LTE:
                    cg_lteqs();
                    break;
                case OP_GTE:
                    cg_gteqs();
                    break;

                default:
                    break;
            }
            break;
        
        case AST_UNARY:
            if(node->op == OP_UMINUS) {
                cg_generate_from_ast(node->left);

                if(node->data_type == TYPE_DOUBLE) {
                    cg_push_double(-1.0);
                } else {
                    cg_push_int(-1);
                }

                // x * (-1) = -x
                cg_muls();
            }
            break;

        case AST_INT_LIT:
            cg_push_int(cg_filter_int_literal(node->value));
            break;
        
        case AST_DOUBLE_LIT:
            cg_push_double(cg_filter_double_literal(node->value));
            break;

        case AST_STRING_LIT:
            cg_push_string(node->value);
            break;

        case AST_UNIT_LIT:
            cg_push_nil();
            break;
        
        case AST_ID:
            cg_push_var(node->value);
            break;

        case AST_INT2DOUBLE:
            cg_generate_from_ast(node->left);
            cg_int2floats();
            break;

        case AST_CALL: {
            AstNode *arg = node->left;
            while(arg != NULL) {
                cg_generate_from_ast(arg);
                arg = arg->next;
            }

            cg_call(node->value);
            break;
        }

        default:
            break;
    }
}