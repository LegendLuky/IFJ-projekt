/**
 * @file ast.h
 *
 * @brief Hlavičkový soubor popisující enumy, struktury a veřejné funkce AST (abstraktní syntaktický strom)
 * @author David Jonák (xjonakd00)
 */

#ifndef AST_H
#define AST_H

/**
 * @brief Enum reprezentující typ uzlu
 */
typedef enum {
    // Funkce
    AST_PROGRAM,   /**< První uzel programu, left = první funkce (další přes
                        next) */
    AST_FUNC,      /**< Funkce, value = jméno, data_type = návratový typ
                        (TYPE_NONE = neuveden, doplní sémantika), left = první
                        parametr (AST_PARAM), right = blok kódu funkce
                        (AST_BLOCK) */
    AST_CALL,      /**< Volaná funkce, zbytek stejný jako AST_FUNC */
    AST_MAIN_FUNC, /**< Main, stejné jako AST_FUNC ale pro @main */

    // Uzly vedoucí z funkce
    AST_PARAM, /**< Parametr funkce, value = jméno, data_type = typ, next =
                    další parametr */
    AST_BLOCK, /**< Blok funkce, left = první příkaz, další přes next */

    // Definice hodnoty/proměnné (val/var)
    AST_VAL_DEF, /**< Proměnná deklarovaná přes val (const), value = jméno,
                      data_type = uvedený typ, (TYPE_NONE = odvodit), left =
                      inicializace */
    AST_VAR_DEF, /**< Proměnná deklarovná přes var (lze měnit), stejně jako
                      AST_VAL_DEF */

    // Ostatní
    AST_ASSIGN,     /**< Přiřazení, value = jméno proměnné, left = přiřazovaný
                         výraz */
    AST_RETURN,     /**< Return, left = výraz (NULL u samostatného return), po
                         sémantické analýze končí blok funkce vždy uzlem
                         AST_RETURN */
    AST_EXPR_STMT,  /**< Samostatný výraz, left = samostatně stojící výraz */
    AST_INT2DOUBLE, /**< Implicitní konverze z int na double, vkládá ji
                         semantika, left = převáděný výraz (TYPE_INT),
                         data_type = TYPE_DOUBLE */

    // Bloky kódu
    AST_IF,    /**< If, left = podmínka, right = blok then, third = blok else */
    AST_WHILE, /**< While, left = podmínka, right = blok těla */

    // Hodnoty/proměnné
    AST_INT_LIT,    /**< Int, value = text literálu */
    AST_DOUBLE_LIT, /**< Double, value = text literálu */
    AST_STRING_LIT, /**< String, value = text literálu */
    AST_UNIT_LIT,   /**< Unit, () */
    AST_ID,         /**< Identifikace, value = jméno proměnné */

    // Operace
    AST_UNARY,  /**< Unární operace, op = OP_UMINUS (jediná podporovaná
                     unární operace), left = operand */
    AST_BINARY, /**< Binární operace, op = aritmetický nebo relační
                     operátor, left, right = porovnávané operandy */
} AstType;

/**
 * @brief Enum reprezentující operaci
 */
typedef enum {
    OP_NONE, /**< Reprezentuje neznámou operaci (např. používáno parserem, který
                  ještě nezná kontext) */

    // Aritmetické operátory
    OP_ADD,    /**< Reprezentuje sčítání + */
    OP_SUB,    /**< Reprezentuje odčítání - */
    OP_MUL,    /**< Reprezentuje násobení * */
    OP_DIV,    /**< Reprezentuje dělení / */
    OP_UMINUS, /**< Reprezentuje unární mínus (-), změní znaménko hodnoty */

    // Relační operátory (vrací TYPE_BOOL)
    OP_EQ,  /**< Reprezentuje relační == */
    OP_NEQ, /**< Reprezentuje relační != */
    OP_LT,  /**< Reprezntuje relační < */
    OP_GT,  /**< Reprezentuje relační > */
    OP_LTE, /**< Reprezentuje relační <= */
    OP_GTE  /**< Reprezentuje relační >= */
} AstOp;

/**
 * @brief Enum reprezentující datový typ
 */
typedef enum {
    TYPE_NONE,      /**< Reprezentuje neznámý typ (např. používáno parserem, který
                         ještě nezná kontext) */
    TYPE_UNDEFINED, /**< Reprezentuje nedefinovaný typ, pro výrazy, které nelze
                         určit (což je chyba) */
    TYPE_ANY,       /**< Reprezentuje libovolný datový typ (využije se jen pro
                       vestavěné funkce) */
    TYPE_INT,       /**< Reprezentuje datový typ INT */
    TYPE_DOUBLE,    /**< Reprezentuje datový typ DOUBLE */
    TYPE_STRING,    /**< Reprezentuje datový typ STRING */
    TYPE_UNIT,      /**< Reprezentuje datový typ UNIT (pro výrazy, které nevracejí
                         hodnotu) */
    TYPE_BOOL       /**< Reprezentuje datový typ BOOLEAN (zatím pouze slouží pro
                         interní vyhodnocení relačních výrazů) */
} DataType;

/**
 * @brief Struktura reprezentující samotný uzel AST
 */
typedef struct AstNode {
    AstType type;       /**< Udává typ uzlu */
    AstOp op;           /**< Operace (pouze pro typy uzlu AST_UNARY a AST_BINARY) */
    DataType data_type; /**< U deklarací uvedený typ, u výrazů typ vyplněný
                             sémantikou */
    char *value;        /**< Jméno nebo text literálu */
    int line;           /**< Řádek v kódu (pro návrat čísla řádku v případě chyby) */

    // Poduzly
    struct AstNode *left;  /**< Levý poduzel */
    struct AstNode *right; /**< Pravý poduzel */
    struct AstNode *third; /**< Třetí uzel (pouze pro else u AST_IF) */
    struct AstNode *next;  /**< Další uzel v seznamu (je na stejné úrovni jako
                                současný uzel, příkaz, parametr, argument...) */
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