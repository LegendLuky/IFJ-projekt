/**
 * @file lexer.h
 *
 * @brief Hlavičkový soubor obsahující veřejné a statické funkce pro lexer
 * @author Lukáš Zwetz (xzwetzl00)
 */

#ifndef LEXER_H
#define LEXER_H
#include "indent_stack.h"
#include "symtable.h"
#include "token.h"
#include "token_queue.h"
#include <stdbool.h>

/**
 * @brief Struktura pro stavy lexeru
 */
typedef enum {
    // nekoncové stavy
    START,              /**< Počáteční stav */
    INV_ID,             /**< Neplatný identifikátor */
    INV_NUM,            /**< Neplatný zápis čísla */
    INV_DOUBLE_0,       /**< Neplatný double */
    INV_DOUBLE_1,       /**< Neplatný double */
    INV_DOUBLE_2,       /**< Neplatný double */
    INV_DOUBLE_3,       /**< Neplatný double */
    INV_DOUBLE_4,       /**< Neplatný double */
    INV_STR_0,          /**< Neplatný string */
    INV_STR_1,          /**< Neplatný string */
    INV_STR_2,          /**< Neplatný string */
    INV_STR_3,          /**< Neplatný string */
    INV_ML_STR_0,       /**< Neplatný víceřádkový string */
    INV_ML_STR_1,       /**< Neplatný víceřádkový string */
    INV_ML_STR_2,       /**< Neplatný víceřádkový string */
    MID_COMM,           /**< Uprostřed komentáře */
    MID_ML_COMM_0,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_1,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_2,      /**< Uprostřed blokového komentáře */
    MID_ML_COMM_3,      /**< Uprostřed blokového komentáře */
    ONLY_WS,            /**< Pouze bílé znaky */
    ONLY_WS_1,          /**< Pouze bílé znaky */
    ONLY_WS_2,          /**< Pouze bílé znaky */
    NON_EMPTY_LINE_INV, /**< Neplatný neprázdný řádek */
    INV_MAIN_ANNOT_0,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_1,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_2,   /** Neplatná main anotace */
    INV_MAIN_ANNOT_3,   /** Neplatná main anotace */

    // koncové stavy
    VALID_ID,            /**< Validní identifikátor */
    VALID_INT,           /**< Validní integer */
    VALID_INT_ZERO,      /**< Validní nulový integer */
    VALID_DOUBLE,        /**< Validní double */
    VALID_DOUBLE_EXP,    /**< Validní double s exponentem */
    VALID_DOUBLE_SUFFIX, /**< Validní double se suffixem d,D */
    VALID_STR,           /**< Validní řetězec */
    VALID_EMPTY_STRING,  /**< Validní prázdný řetězec */
    VALID_ML_STR,        /**< Validní víceřádkový řetězec */
    NO_TOKEN_1,          /**< Žádný token */
    VALID_ANNOT_MAIN,    /**< Validní main anotace */
    DOT,                 /**< . */
    ASSIGN,              /**< = */
    NOT,                 /**< ! */
    INDENT,              /**< odsazení */
    DEDENT,              /**< zpětné odsazení */
    L_DIV,               /**< / */
    L_LT,                /**< < */
    L_GT,                /**< > */
    L_EOL,               /**< Konec řádku */
    L_EOF,               /**<  Konec souboru */
    L_EOL_EOF,           /**< Konec řádku a souboru zároveň  */

    // speicální stav
    MULTIPLE_TOKEN /**< V případě kdy je potřeba uložit více tokenů naráz */
} lexer_state;

/**
 * @brief Struktura lexeru pro ukládání aktuálního stavu
 */
typedef struct Lexer {
    lexer_state state;          /**< Aktuální stav lexeru */
    bool line_empty;            /**< Zda se lexer nachází na prázdném řádku */
    bool tab_on_start;          /**< Pokud byl tab na začátku řádku */
    bool contains_eol;          /**< Pro blokový komentář zda obsahoval konec řádku */
    unsigned int line;          /**< Aktuální řádek, ze kterého se čte */
    int comment_depth;          /**< Úroveň vnoření v blokovém komentáři */
    int bracket_depth;          /**< Úroveň vnoření v závorkách */
    unsigned int indent_count;  /**< Velikost odsazení aktuálního řádku */
    Indent_stack indent_stack;  /**< Zásobník pro ukládání úrovně odsazení */
    LL_Token_queue token_queue; /**< Fronta sloužící jako buffer pro vrácení více tokenů z jedné analýzy */
    unsigned int lexem_size;    /**< Maximální velikost ukládaného lexému (dynamická) */
    char *lexem;                /**< Aktuálně přečtený lexém */
    TTable *keyword_table;      /**< Tabulka klíčových slov */
} Lexer;

/**
 * @brief Funkce pro inicializaci lexeru
 * @return vrátí ukazatel na inicializovaný lexer (NULL v případě neúspěchu)
 */
Lexer *lexer_init();

/**
 * @brief Funkce implementovaná jako konečný automat (s pár rozšířeními)
 * @param *lexer Ukazatel na konkrétní lexer
 * @return vrací následující token
 */
Token get_next_token(Lexer *lexer);

/**
 * @brief Připojí znak na konec řetězce (případně zvětší pokud dosáhne řetězec své maximální délky)
 * @param **str Adresa řetězce, ke kterému se připojí znak
 * @param to_be_appended Znak, který se připojí na konec řetězce
 * @param *str_size Maximální velikost řetězce (dynamická)
 * @return Při úspěšném připojení (případně realokace řetězce) ERR_OK, jinak ERR_INTERNAL
 */
int append_char(char **str, char to_be_appended, unsigned int *str_size);

/**
 * @brief Vyčistí veškerou paměť využívanou lexerem (včetně ukládaného lexému, tabulky symbolů a ostatních struktur)
 * @param **lexer_addr Adresa lexeru, který se má uvolnit
 */
void lexer_cleanup(Lexer **lexer_addr);

/**
 * @brief Vytvoří hotový token
 * @param type Konkrétní druh tokenu
 * @param *value Aktuální lexém (pouze u klíčových slov/identifikátorů a čísel)
 * @param line Aktuánlí řádek, na kterém se token nachází
 * @return Hotový konkrétní token (případně chybový)
 */
Token create_token(TokenType type, char *value, unsigned int line);

/**
 * @brief Pomocná funkce pro určení konkrétního klíčového slova
 * @param *str Lexém, u kterého se jedná o klíčové slovo
 * @return Konkrétní druh tokenu daného klíčového slova
 */
TokenType which_keyword(char *str);

/**
 * @brief Funkce pro rozpoznání platné escape sekvence
 * @param input Znak po zpětném lomítku u sekvence (např. \t = t)
 * @param *resolved Konkrétní rozpoznaný znak ekvivalentní k dané sekvenci (např. \t = tabulátor)
 * @return true pokud byla zadaná escape sekvence platná, jinak false
 */
bool is_valid_escape_sequence(char input, char *resolved);

#endif