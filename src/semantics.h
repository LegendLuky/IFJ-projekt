#ifndef SEMANTICS_H

#define SEMANTICS_H

#include <stdbool.h>

typedef enum {

    TYPE_INT,

    TYPE_DOUBLE,

    TYPE_STRING,

    TYPE_UNIT,

    TYPE_UNKNOWN

} data_type;

/**

 * @brief Rozhoduje, zda je přirazení dvou datových typů kompatibilní

 *

 * @param target Cílová proměnná

 * @param source Zdrojová proměnná

 * @return True/false podle toho, zda je přiřazení v pořádku

 */
bool check_type_assignment(data_type target, data_type source);

/**

 * @brief Rozhodne o výsledném datovém typu při provedení binární operace

 *

 * @param first První proměnná

 * @param second Druhá proměnná

 * @param operation Binární operace

 * @return Výsledný datový typ po provedení operace

 */
data_type binary_operation_output(data_type first, data_type second,
                                  char operation);

/**

 * @brief Rozhoduje zda je porovnání dvou proměnných v pořádku

 *

 * @param first První proměnná

 * @param second Druhá proměnná

 * @param operation Relační operace

 * @return True/false podle toho, zda je porovnání v pořádku
 */
bool check_relation_operation(data_type first, data_type second,
                              char *operation);

#endif