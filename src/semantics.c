/**
 * @file semantics.c
 *
 * @brief Hlavní soubor implementující sémantickou analýzu programu
 * @author David Jonák (xjonakd00)
 */

#include "semantics.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// proměnná, do které si budeme ukládat číslo řádku, abychom ho mohli vypsat při chybě
static int err_line = 0;

// ############################################################
// #                                                          #
// #                        STRUKTURY                         #
// #                                                          #
// ############################################################

/**
 * @brief Struktura zásobníku rozsahů platnosti (tabulek symbolů)
 */
typedef struct {
    TTable **tables; /**< Pole tabulek, poslední je aktuální rozsah (tedy nejvnitřnější) */
    int count;       /**< Počet aktuálně uložených rozsahů (tabulek) v zásobníku*/
    int capacity;    /**< Velikost pole tables */
} ScopeStack;

/**
 * @brief Rámec zavolaných funkcí
 */
typedef struct CallFrame {
    AstNode *cur_function;           /**< Funkce, která se právě analyzuje */
    struct CallFrame *prev_function; /**< Funkce, která současně analyzovanou funkci zavolala */
} CallFrame;

/**
 * @brief Struktura uchovávající stav sémantické analýzy
 */
typedef struct {
    TTable *functions;         /**< Tabulka symbolů s uloženými funkcemi */
    ScopeStack scopes;         /**< Zásobník rozsahů platnosti */
    AstNode *program;          /**< Pro dohledání uzlu funkce podle jména*/
    AstNode *current_function; /**< Právě analyzovaná funkce */
    CallFrame *frames;         /**< Vrchol zásobníku rozpracovaných volaných funkcí */
} SemContext;

/**
 * @brief Struktura popisující vestavěnou (built-in) funkci
 */
typedef struct {
    char *name;            /**< Název funkce */
    DataType return_type;  /**< Návratový typ funkce */
    int param_count;       /**< Počet parametrů funkce */
    DataType *param_types; /**< Pole s datovými typy parametrů, NULL pokud param_count = 0*/
} BuiltInInfo;

// pole obsahující vestavěné funkce a informace o nich
// název | návratový typ | počet parametrů | pole s datovými typy parametrů
static BuiltInInfo built_in_functions[] = {
    {"print", TYPE_UNIT, 1, (DataType[]){TYPE_ANY}},
    {"readLine", TYPE_STRING, 0, NULL},
    {"readInt", TYPE_INT, 0, NULL},
    {"readDouble", TYPE_DOUBLE, 0, NULL},
    {"toStr", TYPE_STRING, 1, (DataType[]){TYPE_ANY}},
    {"toInt", TYPE_INT, 1, (DataType[]){TYPE_DOUBLE}},
    {"strLength", TYPE_INT, 1, (DataType[]){TYPE_STRING}},
    {"subStr", TYPE_STRING, 3, (DataType[]){TYPE_STRING, TYPE_INT, TYPE_INT}},
    {"ord", TYPE_INT, 2, (DataType[]){TYPE_STRING, TYPE_INT}},
    {"chr", TYPE_STRING, 1, (DataType[]){TYPE_INT}},
};

// ############################################################
// #                                                          #
// #                 PROTOTYPY STATIC FUNKCÍ                  #
// #                                                          #
// ############################################################

/**
 * @brief Funkce, která slouží k najití vestavěné funkce (ty budou inicializované v poli)
 *
 * @param name Název funkce
 * @return Ukazatel na funkci v případě úspěchu, v případě neúspěchu NULL
 */
static BuiltInInfo *find_builtin(char *name);

/**
 * @brief Rozhoduje, zda je přiřazení dvou datových typů v pořádku
 *
 * @param target Cílová proměnná
 * @param source Zdrojová proměnná
 * @return Odpovídající chybový kód
 */
static ErrorCode check_type_assignment(DataType target, DataType source);

/**
 * @brief Rozhodne o výsledném datovém typu při provedení binární operace
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Aritmetická binární operace (nesmí být relační)
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě neplatné operace
 */
static DataType math_operation_output(DataType first, DataType second, AstOp operation);

/**
 * @brief Rozhoduje zda je porovnání dvou proměnných relačním operátorem v pořádku
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Relační binární operace
 * @return Odpovídající chybový kód
 */
static ErrorCode check_relation_operation(DataType first, DataType second, AstOp operation);

/**
 * @brief Rozhodne o výsledném datovém typu při provedení unární operace
 *
 * @param operand Zadaný operand
 * @param operation Zadaná unární operace
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě neplatné operace
 */
static DataType unary_operation_output(DataType operand, AstOp operation);

/**
 * @brief Převede výstup funkce z tabulky symbolů na chybový kód
 *
 * @param result Výsledek funkce z tabulky symbolů
 * @return Odpovídající chybový kód
 */
static ErrorCode tb_result_to_err(TB_result result);

/**
 * @brief Uloží funkci nalezenou v uzlu AST do tabulky symbolů
 *
 * @param table Tabulka symbolů
 * @param function Uzel AST, který reprezentuje funkci
 * @return Odpovídající chybový kód
 */
static ErrorCode register_function(TTable **table, AstNode *function);

/**
 * @brief Projde AST a uloží do tabulky symbolů všechny funkce
 *
 * @param table Tabulka symbolů
 * @param program První uzel AST
 * @return Odpovídající chybový kód
 */
static ErrorCode register_all_functions(TTable **table, AstNode *program);

/**
 * @brief Do zásobníku přidá na vrchol další tabulku (rozsah)
 *
 * @param stack Zásobník
 * @return Odpovídající chybový kód
 */
static ErrorCode scope_push(ScopeStack *stack);

/**
 * @brief Z vrcholu zásobníku odebere tabulku (rozsah)
 *
 * @param stack Zásobník
 */
static void scope_pop(ScopeStack *stack);

/**
 * @brief Uvolní paměť používanou zásobníkem s rozsahy
 *
 * @param stack Zásobník
 */
static void scope_destroy(ScopeStack *stack);

/**
 * @brief Vloží deklarovanou proměnnou do tabulky na vrcholu zásobníku
 *
 * @param stack Zásobník
 * @param key Název proměnné
 * @param type Datový typ proměnné
 * @param is_mutable Rozhoduje, zda lze proměnnou měnit v průběhu
 * @return Odpovídající chybový kód
 */
static ErrorCode scope_declare(ScopeStack *stack, char *key, DataType type, bool is_mutable);

/**
 * @brief Vyhledá nejbližší definici proměnné (tedy nejblíže vrcholu zásobníku)
 *
 * @param stack Zásobník
 * @param key Název proměnné
 * @param output Data, do kterých uložíme výslednou proměnnou
 * @return Odpovídající chybový kód
 */
static ErrorCode scope_lookup(ScopeStack *stack, char *key, TData *output);

/**
 * @brief Vloží uzel určený pro implicitní konverzi z int na double před uzel, který reprezentuje int (obalí ho)
 *
 * @param int_node Adresa ukazatele na uzel, který bude implicitně konvertován (MUSÍ MÍT TYPE_INT)
 * @return Odpovídající chybový kód
 */
static ErrorCode wrap_int2double(AstNode **int_node);

/**
 * @brief Určí, zda je zadaná operace relační (pomocná funkce pro analyze_expr při analýze binární operace)
 *
 * @param operation Operace
 * @return True pokud jde o relační operaci, jinak false
 */
static bool is_relation_op(AstOp operation);

/**
 * @brief Zanalyzuje výraz, určí jeho datový typ a zapíše ho do uzlu
 *
 * @param context Kontext sémantické analýzy
 * @param expr Adresa ukazatele na uzel (výraz)
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_expr(SemContext *context, AstNode **expr);

/**
 * @brief Pomocná funkce, zanalyzuje argumenty zavolané funkce a jejich správnost
 *
 * @param context Kontext sémantické analýzy
 * @param call AST uzel volání funkce (argumenty jsou v left, další přes next u daného argumentu)
 * @param param_count Očekávaný počet parametrů
 * @param param_types Očekávané typy parametrů
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_call_args(SemContext *context, AstNode *call, int param_count, DataType *param_types);

/**
 * @brief Zanalyzuje volání funkce a zapíše do uzlu její návratový typ
 *
 * @param context Kontext sémantické analýzy
 * @param call Uzel volání funkce
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_call(SemContext *context, AstNode *call);

/**
 * @brief Pomocná funkce pro analyze_statement, kontroluje přiřazení a v případě potřeby provede implicitní konverzi z
 * int na double
 *
 * @param expr Adresa ukazatele na již zkontrolovaný výraz
 * @param target Cílový datový typ
 * @return Odpovídající chybový kód
 */
static ErrorCode check_and_convert(AstNode **expr, DataType target);

/**
 * @brief Zanalyzuje podmínku if nebo while
 *
 * @param context Kontext sémantické analýzy
 * @param condition Adresa ukazatele na uzel s výrazem podmínky
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_condition(SemContext *context, AstNode **condition);

/**
 * @brief Zanalyzuje příkaz, určí jeho správnost
 *
 * @param context Kontext sémantické analýzy
 * @param stmt AST uzel příkazu
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_stmt(SemContext *context, AstNode *stmt);

/**
 * @brief Zanalyzuje blok kódu
 *
 * @param context Kontext sémantické analýzy
 * @param block Uzel AST reprezentující blok kódu
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_block(SemContext *context, AstNode *block);

/**
 * @brief Zanalyzuje tělo funkce a parametry
 *
 * @param context Kontext sémantické analýzy
 * @param function Uzel AST reprezentující funkci
 * @return Odpovídající chybový kód
 */
static ErrorCode analyze_function(SemContext *context, AstNode *function);

/**
 * @brief Určí poslední příkaz v bloku
 *
 * @param block Uzel AST reprezentující blok
 * @return Ukazatel na poslední příkaz v bloku
 */
static AstNode *block_last_stmt(AstNode *block);

/**
 * @brief Zjistí zda blok vždy končí příkazem return nebo ne
 *
 * @param block Uzel AST reprezentující blok
 * @return True pokud blok vždy končí příkazem return, false pokud ne
 */
static bool block_always_returns(AstNode *block);

/**
 * @brief Určí zda je výsledek bloku unit
 *
 * @param block Uzel AST reprezentující blok
 * @return True pokud je výsledek Unit, false pokud ne
 */
static bool block_is_result_unit(AstNode *block);

/**
 * @brief Připojí za příkaz uzel implicitní return (AST_RETURN)
 *
 * @param last Poslední příkaz v bloku
 * @return Odpovídající chybový kód
 */
static ErrorCode append_implicit_return(AstNode *last);

/**
 * @brief Zkontroluje tělo funkce, odvodí chybějící návratový typ a zajistí, aby tělo končilo příkazem return
 *
 * @param function Uzel funkce, jejíž tělo už bylo zanalyzováno
 * @return Odpovídající chybový kód
 */
static ErrorCode function_return(AstNode *function);

/**
 * @brief Najde zadanou funkci podle jejího jména v AST
 *
 * @param program První uzel AST (AST_PROGRAM)
 * @param key Jméno funkce
 * @return Ukazatel na uzel obsahující funkci v AST, při selhání NULL
 */
static AstNode *find_function_node(AstNode *program, char *key);

/**
 * @brief Zajistí, že funkce byla, je nebo bude analyzována
 *
 * @param context Kontext sémantické analýzy
 * @param ast_function Uzel AST dané funkce
 * @param table_function Záznam v tabulce symbolů o dané funkci
 * @return Odpovídající chybový kód
 */
static ErrorCode ensure_function_analyzed(SemContext *context, AstNode *ast_function, TData *table_function);

/**
 * @brief Zjistí, zda se z daného uzlu AST dá přes volání funkcí dostat k volání cílové funkce
 *
 * @param context Kontext sémantické analýzy
 * @param node Uzel od kterého prohledáváme
 * @param target Funkce jejíž volání se hledá
 * @return true pokud se k volání dostat dá, false pokud ne
 */
static bool reaches(SemContext *context, AstNode *node, AstNode *target);

// ############################################################
// #                                                          #
// #              IMPLEMENTACE STATIC FUNKCÍ                  #
// #                                                          #
// ############################################################

static BuiltInInfo *find_builtin(char *name) {
    if (name == NULL) {
        return NULL;
    }

    // pomocná proměnná obsahující délku pole built_in_functions
    int array_len = sizeof(built_in_functions) / sizeof(BuiltInInfo);

    for (int i = 0; i < array_len; i++) {
        if (strcmp(name, built_in_functions[i].name) == 0) {
            return &built_in_functions[i];
        }
    }

    return NULL;
}

static ErrorCode check_type_assignment(DataType target, DataType source) {
    // Neplatné typy
    if (target == TYPE_NONE || target == TYPE_UNDEFINED || source == TYPE_NONE || source == TYPE_UNDEFINED ||
        target == TYPE_ANY || source == TYPE_ANY) {
        return ERR_SEM_TYPE;
    }

    if (target == source) {
        return ERR_OK;
    }

    if (target == TYPE_DOUBLE && source == TYPE_INT) {
        return ERR_OK;
    }

    return ERR_SEM_TYPE;
}

static DataType math_operation_output(DataType first, DataType second, AstOp operation) {

    // Operace + pro string
    if (operation == OP_ADD && (first == TYPE_STRING && second == TYPE_STRING)) {
        return TYPE_STRING;
    }

    // Všechny binární arit. operace pro int a double
    if (operation == OP_ADD || operation == OP_SUB || operation == OP_MUL || operation == OP_DIV) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return TYPE_INT;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) || (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return TYPE_DOUBLE;
        }

        return TYPE_UNDEFINED;
    }

    return TYPE_UNDEFINED;
}

static ErrorCode check_relation_operation(DataType first, DataType second, AstOp operation) {
    if (first == TYPE_NONE || first == TYPE_UNDEFINED || second == TYPE_NONE || second == TYPE_UNDEFINED ||
        first == TYPE_ANY || second == TYPE_ANY) {
        return ERR_SEM_TYPE;
    }

    // Operace <, <=, >, >=
    if (operation == OP_LT || operation == OP_LTE || operation == OP_GT || operation == OP_GTE) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return ERR_OK;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return ERR_OK;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) || (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return ERR_OK;
        }

        // string a string
        if (first == TYPE_STRING && second == TYPE_STRING) {
            return ERR_OK;
        }

        return ERR_SEM_TYPE;
    }

    // Operace ==, !=
    if (operation == OP_EQ || operation == OP_NEQ) {
        if (first == second) {
            return ERR_OK;
        }

        if ((first == TYPE_INT && second == TYPE_DOUBLE) || (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return ERR_OK;
        }

        return ERR_SEM_TYPE;
    }

    return ERR_SEM_TYPE;
}

static DataType unary_operation_output(DataType operand, AstOp operation) {
    if (operation == OP_UMINUS) {
        if (operand == TYPE_INT || operand == TYPE_DOUBLE) {
            return operand;
        }
        return TYPE_UNDEFINED;
    }
    return TYPE_UNDEFINED;
}

static ErrorCode tb_result_to_err(TB_result result) {
    if (result == TABLE_OK) {
        return ERR_OK;
    }

    if (result == TABLE_ERR_DUPLICATE) {
        return ERR_SEM_REDEFINITION;
    }

    if (result == TABLE_ERR_NOT_FOUND) {
        return ERR_SEM_UNDEFINED;
    }

    // TABLE_ERR_ALLOC, TABLE_ERR_FULL a TABLE_ERR_INVALID_ARG
    return ERR_INTERNAL;
}

static ErrorCode register_function(TTable **table, AstNode *function) {
    // kontrola předaných argumentů
    if (function == NULL || table == NULL || *table == NULL ||
        (function->type != AST_FUNC && function->type != AST_MAIN_FUNC)) {
        return ERR_INTERNAL;
    }

    // pokud má funkce stejné jméno jako built-in funkce, jedná se o redefinici
    if (find_builtin(function->value) != NULL) {
        return ERR_SEM_REDEFINITION;
    }

    // explicitně uvedený návratový typ musí být platný
    if (function->data_type == TYPE_UNDEFINED) {
        return ERR_SEM_UNDEFINED;
    }

    // počet parametrů
    int param_count = 0;
    for (AstNode *p = function->left; p != NULL; p = p->next) {
        if (p->data_type == TYPE_UNDEFINED) {
            return ERR_SEM_UNDEFINED;
        }
        param_count++;
    }

    // pole typů parametrů (NULL pokud žádné nejsou)
    DataType *param_types = NULL;
    if (param_count > 0) {
        param_types = malloc(param_count * sizeof(DataType));

        if (param_types == NULL) {
            return ERR_INTERNAL;
        }

        // pomocný index i
        int i = 0;
        for (AstNode *p = function->left; p != NULL; p = p->next) {
            param_types[i] = p->data_type;
            i++;
        }
    }

    TB_result result = insert_function(table, function->value, function->data_type, param_count, param_types);

    // tabulka symbolů si vytváří vlastní kopii, takže naše pole uvolníme
    free(param_types);

    return tb_result_to_err(result);
}

static ErrorCode register_all_functions(TTable **table, AstNode *program) {
    // zkontrolujeme argumenty
    if (program == NULL || program->type != AST_PROGRAM) {
        return ERR_INTERNAL;
    }

    // počet nalezených main funkcí, zatím je 0
    int main_count = 0;

    for (AstNode *function = program->left; function != NULL; function = function->next) {

        ErrorCode err = register_function(table, function);
        if (err != ERR_OK) {
            return err;
            err_line = function->line;
        }

        // kontrola mainu
        if (function->type == AST_MAIN_FUNC) {
            main_count++;

            // main nesmí mít parametry
            if (function->left != NULL) {
                return ERR_SEM_ARGUMENTS;
                err_line = function->line;
            }

            // návratový typ musí být unit nebo neuvedený (při prvním průchodu
            // nemusíme vědět návratový typ!)
            if (function->data_type != TYPE_NONE && function->data_type != TYPE_UNIT) {
                return ERR_SEM_TYPE;
                err_line = function->line;
            }
        }
    }

    // vyhodnocení počtu main funkcí (musí být jeden)
    if (main_count == 0) {
        return ERR_SEM_UNDEFINED;
    }
    if (main_count > 1) {
        return ERR_SEM_REDEFINITION;
    }

    return ERR_OK;
}

static ErrorCode scope_push(ScopeStack *stack) {
    if (stack == NULL) {
        return ERR_INTERNAL;
    }

    // pokud je zásobník plný, musíme ho zvětšit
    if (stack->count == stack->capacity) {
        int new_capacity;

        if (stack->capacity == 0) {
            // defaultní kapacita bude 8
            new_capacity = 8;
        } else {
            new_capacity = stack->capacity * 2;
        }

        TTable **new_tables = realloc(stack->tables, new_capacity * sizeof(TTable *));

        if (new_tables == NULL) {
            return ERR_INTERNAL;
        }

        stack->tables = new_tables;
        stack->capacity = new_capacity;
    }

    // vytvoříme novou tabulku
    TTable *table = table_ctor(8);
    if (table == NULL) {
        return ERR_INTERNAL;
    }

    // uložíme ji na vrchol zásobníku
    stack->tables[stack->count] = table;
    stack->count++;

    return ERR_OK;
}

static void scope_pop(ScopeStack *stack) {
    if (stack == NULL || stack->tables == NULL || stack->count <= 0) {
        return;
    }

    // uvolníme tabulku
    table_dtor(&stack->tables[stack->count - 1]);
    stack->count--;
}

static void scope_destroy(ScopeStack *stack) {
    if (stack == NULL) {
        return;
    }

    while (stack->count > 0) {
        scope_pop(stack);
    }

    free(stack->tables);
    stack->tables = NULL;
    stack->capacity = 0;
}

static ErrorCode scope_declare(ScopeStack *stack, char *key, DataType type, bool is_mutable) {
    if (stack == NULL || stack->count == 0 || key == NULL || type == TYPE_ANY || type == TYPE_NONE ||
        type == TYPE_UNDEFINED) {
        return ERR_INTERNAL;
    }

    TTable **table = &stack->tables[stack->count - 1];

    return tb_result_to_err(insert_variable(table, key, type, is_mutable));
}

static ErrorCode scope_lookup(ScopeStack *stack, char *key, TData *output) {
    if (stack == NULL || key == NULL || output == NULL) {
        return ERR_INTERNAL;
    }

    for (int i = stack->count - 1; i >= 0; i--) {

        bool found = false;
        TData data = get_data(stack->tables[i], key, &found);

        if (found) {
            *output = data;
            return ERR_OK;
        }
    }

    return ERR_SEM_UNDEFINED;
}

static ErrorCode wrap_int2double(AstNode **int_node) {
    if (int_node == NULL || *int_node == NULL || (*int_node)->data_type != TYPE_INT) {
        return ERR_INTERNAL;
    }

    // nový uzel konverze (bude double, jelikož konvertujeme na double)
    AstNode *double_node = ast_new(AST_INT2DOUBLE, (*int_node)->line);

    if (double_node == NULL) {
        return ERR_INTERNAL;
    }

    double_node->data_type = TYPE_DOUBLE;

    // původní výraz mohl být v seznamu
    double_node->next = (*int_node)->next;

    // původní výraz je už jen operandem konverze
    (*int_node)->next = NULL;

    double_node->left = *int_node;
    *int_node = double_node;

    return ERR_OK;
}

static bool is_relation_op(AstOp operation) {
    return operation == OP_LT || operation == OP_LTE || operation == OP_GT || operation == OP_GTE ||
           operation == OP_EQ || operation == OP_NEQ;
}

static ErrorCode analyze_call_args(SemContext *context, AstNode *call, int param_count, DataType *param_types) {
    // zanalyzujeme každý argument volané funkce
    int arg_count = 0;
    for (AstNode **arg = &call->left; *arg != NULL; arg = &(*arg)->next) {
        ErrorCode err = analyze_expr(context, arg);
        if (err != ERR_OK) {
            return err;
        }
        arg_count++;
    }

    // pokud je počet volaných parametrů jiný než počet očekávaných parametrů,
    // končíme
    if (arg_count != param_count) {
        return ERR_SEM_ARGUMENTS;
    }

    // pomocný index
    int i = 0;
    for (AstNode **arg = &call->left; *arg != NULL; arg = &(*arg)->next) {
        DataType expected = param_types[i];
        DataType actual = (*arg)->data_type;
        i++;

        // zpracujeme parametr, který přijímá cokoliv (např print), jen nesmí
        // být TYPE_BOOL
        if (expected == TYPE_ANY) {
            if (actual == TYPE_BOOL) {
                return ERR_SEM_ARGUMENTS;
            }
            // argument je v pořádku, můžeme rovnou zkontrolovat další
            continue;
        }

        // check_type_assignment vrátí v případě chyby ERR_SEM_TYPE, v tomto
        // případě se však jedná o ERR_SEM_ARGUMENTS
        if (check_type_assignment(expected, actual) != ERR_OK) {
            return ERR_SEM_ARGUMENTS;
        }

        // implicitní konverze z int na double
        if (expected == TYPE_DOUBLE && actual == TYPE_INT) {
            ErrorCode err = wrap_int2double(arg);
            if (err != ERR_OK) {
                return err;
            }
        }
    }

    return ERR_OK;
}

static ErrorCode analyze_call(SemContext *context, AstNode *call) {
    if (context == NULL || call == NULL || call->type != AST_CALL) {
        return ERR_INTERNAL;
    }

    // pomocné proměnné
    int param_count;
    DataType *param_types;
    DataType return_type;

    BuiltInInfo *builtin = find_builtin(call->value);
    if (builtin != NULL) {
        // zpracování vestavěné funkce
        param_count = builtin->param_count;
        param_types = builtin->param_types;
        return_type = builtin->return_type;
    } else {
        // pokusíme se funkci najít
        bool found = false;
        TData function = get_data(context->functions, call->value, &found);
        if (!found) {
            return ERR_SEM_UNDEFINED;
        }

        // funkce existuje
        param_count = function.param_count;
        param_types = function.param_types;
        return_type = function.type;
    }

    // zkontrolujeme parametry funkce
    ErrorCode err = analyze_call_args(context, call, param_count, param_types);
    if (err != ERR_OK) {
        return err;
    }

    if (builtin == NULL) {
        TData *table_function = get_data_ptr(context->functions, call->value);
        AstNode *ast_function = find_function_node(context->program, call->value);

        // volaná funkce se právě analyzuje, funkce které ji zavolaly rekurzí musí mít explicitní návratový typ
        if (table_function != NULL && table_function->function_state == FUNC_IN_PROGRESS) {
            if (ast_function == NULL) {
                return ERR_INTERNAL;
            }

            for (CallFrame *frame = context->frames; frame != NULL; frame = frame->prev_function) {
                if (frame->cur_function->data_type == TYPE_NONE) {
                    return ERR_SEM_TYPE;
                }
                if (frame->cur_function == ast_function) {
                    break;
                }
            }
        }

        // analyzujeme vždy, i při explicitním typu
        ErrorCode err = ensure_function_analyzed(context, ast_function, table_function);
        if (err != ERR_OK) {
            return err;
        }

        if (return_type == TYPE_NONE || return_type == TYPE_UNDEFINED) {
            return_type = table_function->type;
        }
    }

    call->data_type = return_type;
    return ERR_OK;
}

static ErrorCode analyze_expr(SemContext *context, AstNode **expr) {
    if (context == NULL || expr == NULL || *expr == NULL) {
        return ERR_INTERNAL;
    }

    err_line = (*expr)->line;

    // lokální alias pro jednodušší zápis
    AstNode *node = *expr;

    // u literálů je datový typ dán typem uzlu
    if (node->type == AST_INT_LIT) {
        node->data_type = TYPE_INT;
        return ERR_OK;
    }

    if (node->type == AST_DOUBLE_LIT) {
        node->data_type = TYPE_DOUBLE;
        return ERR_OK;
    }

    if (node->type == AST_STRING_LIT) {
        node->data_type = TYPE_STRING;
        return ERR_OK;
    }

    if (node->type == AST_UNIT_LIT) {
        node->data_type = TYPE_UNIT;
        return ERR_OK;
    }

    // u identifikátoru zjistíme typ proměnné podle nejbližší definice ze
    // zásobníku rozsahů platnosti
    if (node->type == AST_ID) {

        // pro uložení výsledku
        TData variable;

        // vyhledáme proměnnou
        ErrorCode err = scope_lookup(&context->scopes, node->value, &variable);

        if (err != ERR_OK) {
            return err;
        }

        node->data_type = variable.type;
        return ERR_OK;
    }

    // zpracování unární operace
    if (node->type == AST_UNARY) {

        // unární operace má operand v levém poduzlu, ten rekurzivně
        // zkontrolujeme
        ErrorCode err = analyze_expr(context, &node->left);
        if (err != ERR_OK) {
            return err;
        }

        DataType result = unary_operation_output(node->left->data_type, node->op);
        if (result == TYPE_UNDEFINED) {
            return ERR_SEM_TYPE;
        }

        node->data_type = result;
        return ERR_OK;
    }

    // zpracování binární operace
    if (node->type == AST_BINARY) {
        // rekurzivně zkontrolujeme levý operand
        ErrorCode err = analyze_expr(context, &node->left);
        if (err != ERR_OK) {
            return err;
        }

        // rekurzivně zkontrolujeme pravý operand
        err = analyze_expr(context, &node->right);
        if (err != ERR_OK) {
            return err;
        }

        // uložíme si datový typ do vlastních proměnných
        DataType left_type = node->left->data_type;
        DataType right_type = node->right->data_type;

        // bez rozšíření BOOLTHEN zatím nepodporujeme operandy typu TYPE_BOOL
        if (left_type == TYPE_BOOL || right_type == TYPE_BOOL) {
            return ERR_SEM_TYPE;
        }

        if (is_relation_op(node->op)) {
            // relační operace
            err = check_relation_operation(left_type, right_type, node->op);
            if (err != ERR_OK) {
                return err;
            }

            node->data_type = TYPE_BOOL;
        } else {
            // aritmetická operace
            DataType result = math_operation_output(left_type, right_type, node->op);
            if (result == TYPE_UNDEFINED) {
                return ERR_SEM_TYPE;
            }

            node->data_type = result;
        }

        // vyřešíme implicitní konverzi int na double pokud je potřeba
        if (left_type == TYPE_INT && right_type == TYPE_DOUBLE) {
            return wrap_int2double(&node->left);
        }
        if (left_type == TYPE_DOUBLE && right_type == TYPE_INT) {
            return wrap_int2double(&node->right);
        }
        return ERR_OK;
    }

    // zpracování volání funkce
    if (node->type == AST_CALL) {
        return analyze_call(context, node);
    }

    return ERR_INTERNAL;
}

static ErrorCode check_and_convert(AstNode **expr, DataType target) {
    // lokální alias pro zdrojovou proměnnou pro jednodušší zápis
    DataType source = (*expr)->data_type;

    if (source == TYPE_BOOL || source == TYPE_UNDEFINED || source == TYPE_NONE) {
        return ERR_SEM_TYPE;
    }

    // kontrola přiřazení
    ErrorCode err = check_type_assignment(target, source);
    if (err != ERR_OK) {
        return err;
    }

    if (target == TYPE_DOUBLE && source == TYPE_INT) {
        return wrap_int2double(expr);
    }

    return ERR_OK;
}

static ErrorCode analyze_condition(SemContext *context, AstNode **condition) {
    if (condition == NULL || *condition == NULL || context == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = analyze_expr(context, condition);
    if (err != ERR_OK) {
        return err;
    }

    // podmínka musí být TYPE_BOOL
    if ((*condition)->data_type != TYPE_BOOL) {
        return ERR_SEM_TYPE;
    }

    return ERR_OK;
}

static ErrorCode analyze_stmt(SemContext *context, AstNode *stmt) {
    if (context == NULL || stmt == NULL) {
        return ERR_INTERNAL;
    }

    err_line = stmt->line;

    // deklarace proměnné val i var (liší se v is_mutable)
    if (stmt->type == AST_VAL_DEF || stmt->type == AST_VAR_DEF) {
        // zanalyzujeme inicializaci
        ErrorCode err = analyze_expr(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        if (stmt->data_type == TYPE_NONE) {
            // datovy typ není uveden, odvodíme ho z inicializace
            if (stmt->left->data_type == TYPE_BOOL || stmt->left->data_type == TYPE_NONE ||
                stmt->left->data_type == TYPE_UNDEFINED) {
                return ERR_SEM_TYPE;
            }

            stmt->data_type = stmt->left->data_type;
        } else {
            // typ je uveden, inicializace i typ musejí být platné
            if (stmt->data_type == TYPE_UNDEFINED) {
                return ERR_SEM_UNDEFINED;
            }
            err = check_and_convert(&stmt->left, stmt->data_type);
            if (err != ERR_OK) {
                return err;
            }
        }

        // uložíme deklarovanou proměnnou do tabulky symbolů
        return scope_declare(&context->scopes, stmt->value, stmt->data_type, stmt->type == AST_VAR_DEF);
    }

    // přiřazení do již deklarované proměnné
    if (stmt->type == AST_ASSIGN) {
        // proměnná, do které si uložíme data
        TData variable;

        // vyhledáme proměnnou
        ErrorCode err = scope_lookup(&context->scopes, stmt->value, &variable);
        if (err != ERR_OK) {
            return err;
        }

        // pokud proměnná není mutable, jedná se o chybu
        if (!variable.is_mutable) {
            return ERR_SEM_IMMUTABLE;
        }

        err = analyze_expr(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        err = check_and_convert(&stmt->left, variable.type);
        if (err != ERR_OK) {
            return err;
        }

        stmt->data_type = variable.type;
        return ERR_OK;
    }

    // zpracování samostatného výrazu
    if (stmt->type == AST_EXPR_STMT) {
        ErrorCode err = analyze_expr(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        // samostatný výraz nelze nikam uložit ani použít
        if (stmt->left->data_type == TYPE_BOOL || stmt->left->data_type == TYPE_NONE ||
            stmt->left->data_type == TYPE_UNDEFINED) {
            return ERR_SEM_TYPE;
        }

        return ERR_OK;
    }

    // zpracování IF
    if (stmt->type == AST_IF) {
        ErrorCode err = analyze_condition(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        err = analyze_block(context, stmt->right);
        if (err != ERR_OK) {
            return err;
        }

        // blok else je povinný takže ho rovnou kontrolujeme
        return analyze_block(context, stmt->third);
    }

    // zpracování WHILE
    if (stmt->type == AST_WHILE) {
        ErrorCode err = analyze_condition(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        return analyze_block(context, stmt->right);
    }

    // zpracování návratu z funkce (return)
    if (stmt->type == AST_RETURN) {
        // lokální ukazatel pro jednodušší zápis
        AstNode *function = context->current_function;
        if (function == NULL) {
            return ERR_INTERNAL;
        }

        // samostný return bez vraceného výrazu je povolen pouze pokud je unit explicitně návratový typ funkce
        if (stmt->left == NULL) {
            if (function->data_type == TYPE_NONE) {
                return ERR_SEM_TYPE;
            }
            if (function->data_type != TYPE_UNIT) {
                return ERR_SEM_TYPE;
            }
            stmt->data_type = TYPE_UNIT;
            return ERR_OK;
        }

        // return s návrátovou hodnotou vyžaduje explicitně napsaný návratový typ funkce
        if (function->data_type == TYPE_NONE) {
            return ERR_SEM_TYPE;
        }

        // analýza vraceného výrazu
        ErrorCode err = analyze_expr(context, &stmt->left);
        if (err != ERR_OK) {
            return err;
        }

        if (function->data_type == TYPE_UNIT) {
            // hodnota se vyhodnotí a zahodí
            if (stmt->left->data_type == TYPE_BOOL || stmt->left->data_type == TYPE_NONE ||
                stmt->left->data_type == TYPE_UNDEFINED) {
                return ERR_SEM_TYPE;
            }
        } else {
            // zkontrolujeme zda se vracená hodnota odpovídá návratovému typu funkce
            err = check_and_convert(&stmt->left, function->data_type);
            if (err != ERR_OK) {
                return err;
            }
        }

        stmt->data_type = function->data_type;
        return ERR_OK;
    }

    return ERR_INTERNAL;
}

static ErrorCode analyze_block(SemContext *context, AstNode *block) {
    if (context == NULL || block == NULL || block->type != AST_BLOCK) {
        return ERR_INTERNAL;
    }

    // analyzujeme nový blok, takže si přidáme další rozsah
    ErrorCode err = scope_push(&context->scopes);
    if (err != ERR_OK) {
        return err;
    }

    // analyzujeme každý příkaz v bloku
    for (AstNode *stmt = block->left; stmt != NULL; stmt = stmt->next) {
        err = analyze_stmt(context, stmt);
        if (err != ERR_OK) {
            break;
        }
    }

    // blok končí (nebo došlo k chybě), takže uvolníme rozsah
    scope_pop(&context->scopes);
    return err;
}

static ErrorCode analyze_function(SemContext *context, AstNode *function) {
    if (context == NULL || function == NULL || (function->type != AST_FUNC && function->type != AST_MAIN_FUNC) ||
        function->right == NULL || function->right->type != AST_BLOCK) {
        return ERR_INTERNAL;
    }

    // vytvoříme si rozsah pro parametry i tělo funkce
    ErrorCode err = scope_push(&context->scopes);
    if (err != ERR_OK) {
        return err;
    }

    context->current_function = function;

    // uložení parametrů do rozsahu jako nemodifikovatelné lokální proměnné
    for (AstNode *param = function->left; param != NULL; param = param->next) {
        err = scope_declare(&context->scopes, param->value, param->data_type, false);
        if (err != ERR_OK) {
            scope_pop(&context->scopes);
            context->current_function = NULL;
            return err;
        }
    }

    // analyzujeme tělo funkce ve stejném rozsahu, kde jsou parametry
    for (AstNode *stmt = function->right->left; stmt != NULL; stmt = stmt->next) {
        err = analyze_stmt(context, stmt);
        if (err != ERR_OK) {
            break;
        }
    }

    if (err == ERR_OK) {
        err = function_return(function);
    }

    // main musí vracet unit
    if (err == ERR_OK && function->type == AST_MAIN_FUNC && function->data_type != TYPE_UNIT) {
        err = ERR_SEM_TYPE;
    }

    scope_pop(&context->scopes);
    context->current_function = NULL;

    return err;
}

static AstNode *block_last_stmt(AstNode *block) {
    if (block == NULL || block->left == NULL) {
        return NULL;
    }

    AstNode *stmt = block->left;
    while (stmt->next != NULL) {
        stmt = stmt->next;
    }
    return stmt;
}

static bool block_always_returns(AstNode *block) {
    if (block == NULL) {
        return false;
    }

    AstNode *last = block_last_stmt(block);

    if (last == NULL) {
        return false;
    }

    if (last->type == AST_RETURN) {
        return true;
    }

    if (last->type == AST_IF) {
        return block_always_returns(last->right) && block_always_returns(last->third);
    }

    return false;
}

static bool block_is_result_unit(AstNode *block) {
    if (block == NULL) {
        return false;
    }

    AstNode *last = block_last_stmt(block);

    if (last == NULL) {
        return false;
    }

    if (last->type == AST_EXPR_STMT) {
        return last->left->data_type == TYPE_UNIT;
    }

    if (last->type == AST_IF) {
        return block_is_result_unit(last->right) && block_is_result_unit(last->third);
    }

    // tyto typy uzlu mají jako výsledek unit
    return last->type == AST_VAL_DEF || last->type == AST_VAR_DEF || last->type == AST_ASSIGN ||
           last->type == AST_WHILE;
}

static ErrorCode append_implicit_return(AstNode *last) {
    if (last == NULL) {
        return ERR_INTERNAL;
    }
    // vytvoříme nový uzel
    AstNode *node_return = ast_new(AST_RETURN, last->line);
    if (node_return == NULL) {
        return ERR_INTERNAL;
    }

    node_return->data_type = TYPE_UNIT;
    last->next = node_return;

    return ERR_OK;
}

static ErrorCode function_return(AstNode *function) {
    if (function == NULL) {
        return ERR_INTERNAL;
    }

    AstNode *last = block_last_stmt(function->right);
    if (last == NULL) {
        return ERR_INTERNAL;
    }

    if (last->type == AST_RETURN) {
        return ERR_OK;
    }

    DataType target = function->data_type;

    // posledním příkazem je samostatný výraz, tudíž je jeho hodnota výsledkem funkce
    if (last->type == AST_EXPR_STMT) {
        if (target == TYPE_NONE) {
            // pokud funkce nemá explicitní návratový typ, jejím návratovým typem je datový typ samostatného výrazu
            function->data_type = last->left->data_type;
        } else if (target != TYPE_UNIT) {
            // u unit se hodnota zahodí, jinak musí typ odpovídat
            ErrorCode err = check_and_convert(&last->left, target);

            if (err != ERR_OK) {
                return err;
            }
        }

        // samostatný výraz se změní na return
        last->type = AST_RETURN;
        last->data_type = function->data_type;

        return ERR_OK;
    }

    // posledním příkazem je if
    if (last->type == AST_IF) {
        if (target == TYPE_NONE) {
            // pokud není typ uveden, musí každá větev mít jako výsledek unit
            if (!block_is_result_unit(last->right) || !block_is_result_unit(last->third)) {
                return ERR_SEM_TYPE;
            }

            function->data_type = TYPE_UNIT;

            return append_implicit_return(last);
        }

        if (target == TYPE_UNIT) {
            return append_implicit_return(last);
        }

        // pokud je explicitní návratový typ jiný než unit, každá větev musí končit return
        if (!block_always_returns(last->right) || !block_always_returns(last->third)) {
            return ERR_SEM_TYPE;
        }

        return ERR_OK;
    }

    // u těchto příkazů je výsledek unit
    if (last->type == AST_VAL_DEF || last->type == AST_VAR_DEF || last->type == AST_ASSIGN || last->type == AST_WHILE) {
        if (target == TYPE_NONE) {
            function->data_type = TYPE_UNIT;
        } else if (target != TYPE_UNIT) {
            return ERR_SEM_TYPE;
        }

        return append_implicit_return(last);
    }

    return ERR_INTERNAL;
}

static AstNode *find_function_node(AstNode *program, char *key) {
    if (program == NULL || key == NULL) {
        return NULL;
    }

    for (AstNode *node = program->left; node != NULL; node = node->next) {
        if ((node->type == AST_FUNC || node->type == AST_MAIN_FUNC) && strcmp(node->value, key) == 0) {
            return node;
        }
    }
    return NULL;
}

static ErrorCode ensure_function_analyzed(SemContext *context, AstNode *ast_function, TData *table_function) {
    if (ast_function == NULL || table_function == NULL) {
        return ERR_INTERNAL;
    }

    // funkce byla již analyzována
    if (table_function->function_state == FUNC_DONE) {
        return ERR_OK;
    }

    if (table_function->function_state == FUNC_IN_PROGRESS) {
        // nacházíme se v rekurzi, ta vyžaduje explicitní návratový typ funkce
        if (table_function->type == TYPE_NONE) {
            return ERR_SEM_TYPE;
        }

        return ERR_OK;
    }

    // funkce ještě nebyla analyzována, takže ji zanalyzujeme
    table_function->function_state = FUNC_IN_PROGRESS;

    CallFrame frame = {ast_function, context->frames};
    context->frames = &frame;

    // uložíme si současný kontext
    ScopeStack saved_scopes = context->scopes;
    AstNode *saved_function = context->current_function;
    context->scopes = (ScopeStack){0};

    int saved_line = err_line;

    ErrorCode err = analyze_function(context, ast_function);

    // vrátíme si zpět současný kontext
    scope_destroy(&context->scopes);
    context->scopes = saved_scopes;
    context->current_function = saved_function;
    context->frames = frame.prev_function;

    if (err != ERR_OK) {
        return err;
    }

    err_line = saved_line;

    table_function->type = ast_function->data_type;
    table_function->function_state = FUNC_DONE;

    return err;
}

static bool reaches(SemContext *context, AstNode *node, AstNode *target) {
    if (node == NULL) {
        return false;
    }

    if (node->type == AST_CALL) {
        AstNode *called_function = find_function_node(context->program, node->value);

        // volá se hledaná funkce, našli jsme cyklus
        if (called_function == target) {
            return true;
        }

        TData *data = get_data_ptr(context->functions, node->value);

        // ignorujeme vestavěné, nedefinované funkce a již navštívené funkce
        if (data != NULL && data->function_state == FUNC_PENDING) {
            data->function_state = FUNC_IN_PROGRESS;

            // pokračujeme do těla volané funkce
            if (reaches(context, called_function->right, target)) {
                return true;
            }
        }
    }

    // projdeme zbytek AST
    return reaches(context, node->left, target) || reaches(context, node->right, target) ||
           reaches(context, node->third, target) || reaches(context, node->next, target);
}

// ############################################################
// #                                                          #
// #          IMPLEMENTACE JEDINÉ VEŘEJNÉ FUNKCE              #
// #                                                          #
// ############################################################

ErrorCode sem_analyze(AstNode *program) {
    if (program == NULL || program->type != AST_PROGRAM) {
        return ERR_INTERNAL;
    }

    SemContext context = {0};
    context.program = program;
    context.functions = table_ctor(16);

    if (context.functions == NULL) {
        return ERR_INTERNAL;
    }

    // 1. průchod AST - registrování všech funkcí a kontrola @main
    ErrorCode err = register_all_functions(&context.functions, program);

    // 2. průchod AST - funkce v cyklu volání musí mít explicitní návratový typ
    for (AstNode *function = program->left; err == ERR_OK && function != NULL; function = function->next) {

        // zkontrolujeme rekurzi
        if (function->data_type == TYPE_NONE && reaches(&context, function->right, function)) {
            err = ERR_SEM_TYPE;
            err_line = function->line;
        }

        // vymažeme značky navštívení abychom mohli později opět analyzovat funkce
        for (AstNode *function2 = program->left; err == ERR_OK && function2 != NULL; function2 = function2->next) {
            get_data_ptr(context.functions, function2->value)->function_state = FUNC_PENDING;
        }
    }

    // 3. průchod AST - analýza funkcí (parametrů a těl)
    if (err == ERR_OK) {
        for (AstNode *function = program->left; function != NULL; function = function->next) {
            TData *table_function = get_data_ptr(context.functions, function->value);
            err = ensure_function_analyzed(&context, function, table_function);

            if (err != ERR_OK) {
                break;
            }
        }
    }

    // úklid
    scope_destroy(&context.scopes);
    table_dtor(&context.functions);

    // výpis typu chyby a chybového řádku
    if (err != ERR_OK && err != ERR_INTERNAL) {
        fprintf(stderr, "CHYBA: Sémantická chyba %d na řádku %d\n", err, err_line);
    }

    return err;
}