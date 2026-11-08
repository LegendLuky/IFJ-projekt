#include "semantics.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Struktura zásobníku rozsahů platnosti (tabulek symbolů)
 */
typedef struct {
    TTable **tables; /**< Pole tabulek, poslední je aktuální rozsah (tedy
                        nejvnitřnější) */
    int count;    /**< Počet aktuálně uložených rozsahů (tabulek) v zásobníku*/
    int capacity; /**< Velikost pole tables */
} ScopeStack;

/**
 * @brief Struktura uchovávající stav sémantické analýzy
 */
typedef struct {
    TTable *functions; /**< Tabulka symbolů s uloženými funkcemi */
    ScopeStack scopes; /**< Zásobník rozsahů platnosti */
    // pravděpodobně ještě něco přibyde
} AnalysisContext;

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

/**
 * @brief Funkce, která slouží k najití vestavěné funkce (ty budou
 * inicializované v poli)
 *
 * @param name Název funkce
 * @return Ukazatel na funkci v případě úspěchu, v případě neúspěchu NULL
 */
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

/**
 * @brief Rozhoduje, zda je přiřazení dvou datových typů v pořádku
 *
 * @param target Cílová proměnná
 * @param source Zdrojová proměnná
 * @return kód podle úspěchu/neúspěchu
 */
static ErrorCode check_type_assignment(DataType target, DataType source) {
    // Neplatné typy
    if (target == TYPE_NONE || target == TYPE_UNDEFINED ||
        source == TYPE_NONE || source == TYPE_UNDEFINED || target == TYPE_ANY ||
        source == TYPE_ANY) {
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

/**
 * @brief Rozhodne o výsledném datovém typu při provedení binární operace
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Aritmetická binární operace (nesmí být relační)
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě
 * neplatné operace
 */
static DataType math_operation_output(DataType first, DataType second,
                                      AstOp operation) {

    // Operace + pro string
    if (operation == OP_ADD &&
        (first == TYPE_STRING && second == TYPE_STRING)) {
        return TYPE_STRING;
    }

    // Všechny binární arit. operace pro int a double
    if (operation == OP_ADD || operation == OP_SUB || operation == OP_MUL ||
        operation == OP_DIV) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return TYPE_INT;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return TYPE_DOUBLE;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return TYPE_DOUBLE;
        }

        return TYPE_UNDEFINED;
    }

    return TYPE_UNDEFINED;
}

/**
 * @brief Rozhoduje zda je porovnání dvou proměnných relačním operátorem v
 * pořádku
 *
 * @param first První proměnná
 * @param second Druhá proměnná
 * @param operation Relační binární operace
 * @return kód podle úspěchu/neúspěchu
 */
static ErrorCode check_relation_operation(DataType first, DataType second,
                                          AstOp operation) {
    if (first == TYPE_NONE || first == TYPE_UNDEFINED || second == TYPE_NONE ||
        second == TYPE_UNDEFINED || first == TYPE_ANY || second == TYPE_ANY) {
        return ERR_SEM_TYPE;
    }

    // Operace <, <=, >, >=
    if (operation == OP_LT || operation == OP_LTE || operation == OP_GT ||
        operation == OP_GTE) {

        // int a int
        if (first == TYPE_INT && second == TYPE_INT) {
            return ERR_OK;
        }

        // double a double
        if (first == TYPE_DOUBLE && second == TYPE_DOUBLE) {
            return ERR_OK;
        }

        // int a double
        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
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

        if ((first == TYPE_INT && second == TYPE_DOUBLE) ||
            (first == TYPE_DOUBLE && second == TYPE_INT)) {
            return ERR_OK;
        }

        return ERR_SEM_TYPE;
    }

    return ERR_SEM_TYPE;
}

/**
 * @brief Rozhodne o výsledném datovém typu při provedení unární operace
 *
 * @param operand Zadaný operand
 * @param operation Zadaná unární operace
 * @return Výsledný datový typ po provedení operace (TYPE_UNDEFINED) v případě
 * neplatné operace
 */
static DataType unary_operation_output(DataType operand, AstOp operation) {
    if (operation == OP_UMINUS) {
        if (operand == TYPE_INT || operand == TYPE_DOUBLE) {
            return operand;
        }
        return TYPE_UNDEFINED;
    }
    return TYPE_UNDEFINED;
}

/**
 * @brief Převede výstup funkce z tabulky symbolů na chybový kód
 *
 * @param result Výsledek funkce z tabulky symbolů
 * @return Odpovídající chybový kód
 */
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

/**
 * @brief Uloží funkci nalezenou v uzlu AST do tabulky symbolů
 *
 * @param table Tabulka symbolů
 * @param function Uzel AST, který reprezentuje funkci
 * @return Odpovídající chybový kód
 */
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

    // počet parametrů
    int param_count = 0;
    for (AstNode *p = function->left; p != NULL; p = p->next) {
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

    TB_result result = insert_function(
        table, function->value, function->data_type, param_count, param_types);

    // tabulka symbolů si vytváří vlastní kopii, takže naše pole uvolníme
    free(param_types);

    return tb_result_to_err(result);
}

/**
 * @brief Projde AST a uloží do tabulky symbolů všechny funkce
 *
 * @param table Tabulka symbolů
 * @param program První uzel AST
 * @return Odpovídající chybový kód
 */
static ErrorCode register_all_functions(TTable **table, AstNode *program) {
    // zkontrolujeme argumenty
    if (program == NULL || program->type != AST_PROGRAM) {
        return ERR_INTERNAL;
    }

    // počet nalezených main funkcí, zatím je 0
    int main_count = 0;

    for (AstNode *function = program->left; function != NULL;
         function = function->next) {

        ErrorCode err = register_function(table, function);
        if (err != ERR_OK) {
            return err;
        }

        // kontrola mainu
        if (function->type == AST_MAIN_FUNC) {
            main_count++;

            // main nesmí mít parametry
            if (function->left != NULL) {
                return ERR_SEM_ARGUMENTS;
            }

            // návratový typ musí být unit nebo neuvedený (při prvním průchodu
            // nemusíme vědět návratový typ!)
            if (function->data_type != TYPE_NONE &&
                function->data_type != TYPE_UNIT) {
                return ERR_SEM_TYPE;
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

/**
 * @brief Do zásobníku přidá na vrchol další tabulku (rozsah)
 *
 * @param stack Zásobník
 * @return Odpovídající chybový kód
 */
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

        TTable **new_tables =
            realloc(stack->tables, new_capacity * sizeof(TTable *));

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

/**
 * @brief Z vrcholu zásobníku odebere tabulku (rozsah)
 *
 * @param stack Zásobník
 */
static void scope_pop(ScopeStack *stack) {
    if (stack == NULL || stack->tables == NULL || stack->count <= 0) {
        return;
    }

    // uvolníme tabulku
    table_dtor(&stack->tables[stack->count - 1]);
    stack->count--;
}

/**
 * @brief Uvolní paměť používanou zásobníkem s rozsahy
 *
 * @param stack Zásobník
 */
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

/**
 * @brief Vloží deklarovanou proměnnou do tabulky na vrcholu zásobníku
 *
 * @param stack Zásobník
 * @param key Název proměnné
 * @param type Datový typ proměnné
 * @param is_mutable Rozhoduje, zda lze proměnnou měnit v průběhu
 * @return Odpovídající chybový kód
 */
static ErrorCode scope_declare(ScopeStack *stack, char *key, DataType type,
                               bool is_mutable) {
    if (stack == NULL || stack->count == 0 || key == NULL || type == TYPE_ANY ||
        type == TYPE_NONE || type == TYPE_UNDEFINED) {
        return ERR_INTERNAL;
    }

    TTable **table = &stack->tables[stack->count - 1];

    return tb_result_to_err(insert_variable(table, key, type, is_mutable));
}

/**
 * @brief Vyhledá nejbližší definici proměnné (tedy nejblíže vrcholu zásobníku)
 *
 * @param stack Zásobník
 * @param key Název proměnné
 * @param output Data, do kterých uložíme výslednou proměnnou
 * @return Odpovídající chybový kód
 */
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

/**
 * @brief Vloží uzel určený pro implicitní konverzi z int na double před uzel,
 * který reprezentuje int (obalí ho)
 *
 * @param int_node Adresa ukazatele na uzel, který bude implicitně konvertován
 * (MUSÍ MÍT TYPE_INT)
 * @return Odpovídající chybový kód
 */
static ErrorCode wrap_int2double(AstNode **int_node) {
    if (int_node == NULL || *int_node == NULL ||
        (*int_node)->data_type != TYPE_INT) {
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