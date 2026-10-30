#ifndef AST_H
#define AST_H

// Udává typ uzlu, u každého je uvedeno, jak se z něj má větvit strom, příp. co
// má být jeho value...
typedef enum {
    // Funkce
    AST_PROGRAM, // left = první funkce (další přes next)
    AST_FUNC, // value = jméno, data_type = uvedený návratový typ (TYPE_NONE =
              // neuveden, doplní semantika), left = první parametr, right =
              // AST_BLOCK
    AST_CALL, // value = jméno funkce, left = první argument (další přes next)
    AST_MAIN_FUNC, // jako AST_FUNC, ale pouze pro @main

    // Uzly vedoucí z funkce
    AST_PARAM, // value = jméno, data_type = typ, next = další parametr
    AST_BLOCK, // left = první příkaz (další přes next)

    // Definice hodnoty/proměnné (val/var)
    AST_VAL_DEF, // val: value = jméno, data_type = uvedený typ
                 // (TYPE_NONE = odvodit), left = inicializace
    AST_VAR_DEF, // var: stejně jako AST_VAL_DEF

    // Ostatní
    AST_ASSIGN,     // value = jméno proměnné, left = přiřazovaný výraz
    AST_RETURN,     // left = výraz (NULL u samostatného return), po sémantické
                    // analýze končí blok funkce vždy uzlem AST_RETURN
    AST_EXPR_STMT,  // left = samostatně stojící výraz
    AST_INT2DOUBLE, // implicitní konverze z int na double, vkládá ji semantika,
                    // left = převáděný výraz (TYPE_INT), data_type =
                    // TYPE_DOUBLE

    // Bloky kódu
    AST_IF,    // left = podmínka, right = blok then, third = blok else
    AST_WHILE, // left = podmínka, right = blok těla

    // Hodnoty/proměnné
    AST_INT_LIT,    // value = text literálu
    AST_DOUBLE_LIT, // value = text literálu
    AST_STRING_LIT, // value = text literálu
    AST_UNIT_LIT,   // ()
    AST_ID,         // value = jméno proměnné

    // Operace
    AST_UNARY,  // op = OP_UMINUS (jediná podporovaná unární operace), left =
                // operand
    AST_BINARY, // op = aritmetický nebo relační operátor,
                // left, right = porovnávané operandy
} AstType;

// Operátory (používané u typů AST_UNARY a AST_BINARY)
typedef enum {
    OP_NONE,

    // Aritmetické operátory
    OP_ADD,    // +
    OP_SUB,    // -
    OP_MUL,    // *
    OP_DIV,    // /
    OP_UMINUS, // (změna znaménka pomocí -)

    // Relační operátory (vrácí TYPE_BOOL)
    OP_EQ,  // ==
    OP_NEQ, // !=
    OP_LT,  // <
    OP_GT,  // >
    OP_LTE, // <=
    OP_GTE  // >=
} AstOp;

// Datové typy
typedef enum {
    TYPE_NONE,      // používáno parserem, který nemá kontext
    TYPE_UNDEFINED, // používáno semantikou pro výrazy, které nelze určit (což
                    // je chyba)
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL // zatím pouze interní pro porovnávání relačních výrazů
} DataType;

typedef struct AstNode {
    AstType type;       // udává typ uzlu
    AstOp op;           // operace, pouze pro AST_UNARY a AST_BINARY
    DataType data_type; // u deklarací uvedený typ, u výrazů typ
                        // vyplněný sémantikou
    char *value;        // jméno nebo text literálu
    int line;           // řádek v kódu (pro návrat čísla řádku v případě chyby)

    struct AstNode *left;  // levý uzel
    struct AstNode *right; // pravý uzel
    struct AstNode *third; // pouze pro else větev u AST_IF
    struct AstNode *next;  // další prvek seznamu (příkaz, parametr, argument)
} AstNode;

/**
 * @brief Vytvoří nový uzel AST
 *
 * @param type Typ uzlu
 * @param line Řádek kódu
 * @return Ukazatel na nově alokovaný uzel, při neúspěchu NULL
 */
AstNode *ast_new(AstType type, int line);

/**
 * @brief Připojí uzel na konec seznamu propojeného přes next
 *
 * @param head Adresa ukazatele na první prvek v seznamu
 * @param node Uzel vkládaný do seznamu
 */
void ast_list_append(AstNode **head, AstNode *node);

/**
 * @brief Uvolní celý AST (left/right/third/next i value)
 *
 * @param root Ukazatel na kořenový uzel AST
 */
void ast_free(AstNode *root);

#endif