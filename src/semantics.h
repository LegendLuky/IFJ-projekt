#ifndef SEMANTICS_H
#define SEMANTICS_H

#include "token.h"

// Enum reprezentující datový typ
typedef enum {
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
} DataType;

// Aritmetické operátory
typedef enum {
    MATH_ADD, // +
    MATH_SUB, // -
    MATH_MUL, // *
    MATH_DIV // /
} MathOp;

// Porovnávací operátory
typedef enum {
    REL_EQ,  // ==
    REL_NEQ, // !=
    REL_LT,  // <
    REL_GT,  // >
    REL_LTE, // <=
    REL_GTE, // >=
} RelOp;

/**

 * @brief Převede token na datový typ

 *

 * @param token Převáděný token

 * @return Datový typ po převodu
 */
DataType token_to_data_type(TokenType token);

/**

 * @brief Převede token na matematickou operaci

 *

 * @param token Převáděný token

 * @return Matematická operace po převodu
 */
MathOp token_to_math_op(TokenType token);

/**

 * @brief Převede token na relační operaci

 *

 * @param token Převáděný token

 * @return Relační operace po převodu
 */
RelOp token_to_rel_op(TokenType token);


/**

 * @brief Rozhoduje, zda je přirazení dvou datových typů kompatibilní (pokud ne, ukončí překlad s chybou)

 *

 * @param target Cílová proměnná

 * @param source Zdrojová proměnná

 */
void check_type_assignment(DataType target, DataType source);

/**

 * @brief Rozhodne o výsledném datovém typu při provedení binární operace

 *

 * @param first První proměnná

 * @param second Druhá proměnná

 * @param operation Binární operace

 * @return Výsledný datový typ po provedení operace

 */
DataType math_operation_output(DataType first, DataType second,
                                  MathOp operation);

/**

 * @brief Rozhoduje zda je porovnání dvou proměnných v pořádku (pokud ne, ukončí překlad s chybou)

 *

 * @param first První proměnná

 * @param second Druhá proměnná

 * @param operation Relační operace
 
 */
void check_relation_operation(DataType first, DataType second,
                              RelOp operation);

#endif