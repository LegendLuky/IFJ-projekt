/*
 * test_lexer.c - testy lexikalniho analyzatoru IFJ26 (bez externich knihoven)
 *
 * Preklad (upravte nazvy souboru podle sveho projektu):
 *   gcc -std=gnu11 -Wall -Wextra -g -o test_lexer test_lexer.c lexer.c \
 *       indent_stack.c symtable.c token_queue.c
 *
 * Spusteni:
 *   ./test_lexer             vsechny testy
 *   ./test_lexer str_        jen testy, jejichz nazev obsahuje "str_"
 *   ./test_lexer -l          vypis nazvu testu
 *
 * Princip:
 *   - lexer cte pres getchar(), takze kazdy test zapise vstup do docasneho
 *     souboru a presmeruje na nej stdin (freopen).
 *   - kazdy test bezi ve vlastnim procesu (fork) s casovym limitem 3 s a
 *     limitem pameti -> nekonecna smycka = TIMEOUT, segfault = CRASH, ostatni
 *     testy tim nejsou ovlivneny.
 *   - tabulkove testy kontroluji vsechny radky tabulky a vypisou vsechny chyby.
 *   - testy vychazi ze SPECIFIKACE (PDF), ne z toho, co lexer aktualne dela.
 *
 * Poznamky ke zkratkam v testech:
 *   TOK(src, ...)     ocekavana posloupnost tokenu, EOL/INDENT/DEDENT se IGNORUJI
 *   LAY(src, ...)     presna posloupnost vcetne EOL/INDENT/DEDENT
 *   LAYL(src, ...)    jako LAY, ale koncove EOL/DEDENT pred EOF se ignoruji
 *                     (zalezi na vasem navrhu, zda lexer na konci souboru
 *                     generuje DEDENTy / EOL)
 *   TOKERR / LAYERR   ocekavane tokeny, pak musi prijit chybovy token
 *   ERRANY(src)       lexer musi vratit nejaky chybovy token
 *   EOF se v ocekavanych seznamech neuvadi, pridava se automaticky.
 */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lexer.h"
#include "token.h"

void lexer_cleanup(Lexer **lexer_addr); /* v lexer.h chybi deklarace */

/* ------------------------------------------------------------------ */
/* kratke aliasy typu tokenu                                           */
/* ------------------------------------------------------------------ */
#define T_ID TOKEN_IDENTIFIER
#define T_INT TOKEN_INT_LITERAL
#define T_DBL TOKEN_DOUBLE_LITERAL
#define T_STR TOKEN_STRING_LITERAL
#define T_EOL TOKEN_EOL
#define T_IND TOKEN_INDENT
#define T_DED TOKEN_DEDENT
#define T_LBR TOKEN_LBRACKET
#define T_RBR TOKEN_RBRACKET
#define T_ASG TOKEN_ASSIGN
#define T_EQ TOKEN_EQ
#define T_NEQ TOKEN_NEQ
#define T_NOT TOKEN_NOT
#define T_LT TOKEN_LT
#define T_LTE TOKEN_LTE
#define T_GT TOKEN_GT
#define T_GTE TOKEN_GTE
#define T_ADD TOKEN_ADD
#define T_SUB TOKEN_SUB
#define T_MUL TOKEN_MUL
#define T_DIV TOKEN_DIV
#define T_DOT TOKEN_DOT
#define T_COL TOKEN_COLON
#define T_SEM TOKEN_SEMICOLON
#define T_COM TOKEN_COMMA
#define T_MAIN TOKEN_MAIN

#define TN(t) {t, #t}
static const struct {
    TokenType t;
    const char *n;
} TNAMES[] = {
    TN(TOKEN_EOF),      TN(TOKEN_EOL),     TN(TOKEN_INDENT),     TN(TOKEN_DEDENT),
    TN(TOKEN_IDENTIFIER), TN(TOKEN_INT_LITERAL), TN(TOKEN_DOUBLE_LITERAL), TN(TOKEN_STRING_LITERAL),
    TN(TOKEN_ERROR),    TN(INDENT_ERROR),  TN(INTERNAL_ERROR),   TN(TOKEN_MAIN),
    TN(TOKEN_DOT),      TN(TOKEN_SEMICOLON), TN(TOKEN_COLON),    TN(TOKEN_COMMA),
    TN(TOKEN_LBRACKET), TN(TOKEN_RBRACKET), TN(TOKEN_ASSIGN),    TN(TOKEN_EQ),
    TN(TOKEN_NEQ),      TN(TOKEN_NOT),     TN(TOKEN_LT),         TN(TOKEN_LTE),
    TN(TOKEN_GT),       TN(TOKEN_GTE),     TN(TOKEN_ADD),        TN(TOKEN_SUB),
    TN(TOKEN_MUL),      TN(TOKEN_DIV),     TN(TOKEN_DEF),        TN(TOKEN_DO),
    TN(TOKEN_DOUBLE),   TN(TOKEN_ELSE),    TN(TOKEN_IF),         TN(TOKEN_IMPORT),
    TN(TOKEN_INT),      TN(TOKEN_RETURN),  TN(TOKEN_STRING),     TN(TOKEN_THEN),
    TN(TOKEN_UNIT),     TN(TOKEN_VAL),     TN(TOKEN_VAR),        TN(TOKEN_WHILE),
};

static const char *tname(TokenType t) {
    for (size_t i = 0; i < sizeof TNAMES / sizeof TNAMES[0]; i++)
        if (TNAMES[i].t == t)
            return TNAMES[i].n;
    return "?";
}

/* ------------------------------------------------------------------ */
/* rizeni chyb: tvrde (exit) nebo mekke (longjmp, v tabulkovych testech) */
/* ------------------------------------------------------------------ */
static int g_line, g_failed, g_armed;
static int *g_runs; /* pocet spusteni lexeru (sdileno mezi procesy) */
static jmp_buf g_jb;

static void die(void) {
    if (g_armed)
        longjmp(g_jb, 1);
    _exit(1);
}

#define FAILF(...)                                                                                                     \
    do {                                                                                                               \
        fprintf(stderr, "    ! (test_lexer.c:%d) ", g_line);                                                           \
        fprintf(stderr, __VA_ARGS__);                                                                                  \
        fputc('\n', stderr);                                                                                           \
        die();                                                                                                         \
    } while (0)

#define CHK(c)                                                                                                         \
    do {                                                                                                               \
        g_line = __LINE__;                                                                                             \
        if (!(c))                                                                                                      \
            FAILF("CHK selhal: %s", #c);                                                                               \
    } while (0)

/* mekka varianta: chyba se vypise, test pokracuje dalsim radkem tabulky */
#define SOFT(stmt)                                                                                                     \
    do {                                                                                                               \
        if (setjmp(g_jb) == 0) {                                                                                       \
            g_armed = 1;                                                                                               \
            stmt;                                                                                                      \
        } else {                                                                                                       \
            g_failed++;                                                                                                \
        }                                                                                                              \
        g_armed = 0;                                                                                                   \
    } while (0)

static void pesc(FILE *f, const char *s, size_t len) {
    fputc('"', f);
    for (size_t i = 0; i < len && i < 120; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n')
            fputs("\\n", f);
        else if (c == '\t')
            fputs("\\t", f);
        else if (c == '\r')
            fputs("\\r", f);
        else if (c == '\\')
            fputs("\\\\", f);
        else if (c < 32 || c > 126)
            fprintf(f, "\\x%02x", c);
        else
            fputc(c, f);
    }
    if (len > 120)
        fprintf(f, "...(%zu znaku)", len);
    fputc('"', f);
}

static void show_src(const char *src, size_t len) {
    fputs("    vstup: ", stderr);
    pesc(stderr, src, len);
    fputc('\n', stderr);
}

/* ------------------------------------------------------------------ */
/* spusteni lexeru nad retezcem                                        */
/* ------------------------------------------------------------------ */
#define MAXTOK 20000
typedef struct {
    TokenType type;
    char *value;
    unsigned line;
} Tk;
static Tk got[MAXTOK];

static void feed(const char *src, size_t len) {
    char path[] = "/tmp/lexer_test_XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0)
        FAILF("mkstemp selhal");
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, src + off, len - off);
        if (w <= 0)
            FAILF("write selhal");
        off += (size_t)w;
    }
    close(fd);
    if (!freopen(path, "r", stdin))
        FAILF("freopen selhal");
    unlink(path);
}

static int is_err(TokenType t) { return t == TOKEN_ERROR || t == INDENT_ERROR || t == INTERNAL_ERROR; }
static int is_layout(TokenType t) { return t == TOKEN_EOL || t == TOKEN_INDENT || t == TOKEN_DEDENT; }

/* vrati pocet tokenu (vcetne posledniho EOF / chyby); MAXTOK = nezastavilo se */
static int lex_all(const char *src, size_t len) {
    if (g_runs)
        (*g_runs)++;
    feed(src, len);
    Lexer *lx = lexer_init();
    if (!lx)
        FAILF("lexer_init vratil NULL");
    int n = 0;
    while (n < MAXTOK) {
        Token t = get_next_token(lx);
        got[n].type = t.type;
        got[n].value = t.value;
        got[n].line = t.line;
        n++;
        if (t.type == TOKEN_EOF || is_err(t.type))
            break;
    }
    return n;
}

static void print_types(const char *label, const TokenType *a, int n) {
    fprintf(stderr, "    %s:", label);
    if (n == 0)
        fputs(" (nic)", stderr);
    for (int i = 0; i < n; i++)
        fprintf(stderr, " %s", tname(a[i]));
    fputc('\n', stderr);
}

enum { F_NOLAYOUT = 1, F_LENIENT_END = 2, F_ERR_END = 4 };

static int filter(const TokenType *in, int n, TokenType *out, int flags) {
    int k = 0;
    for (int i = 0; i < n; i++) {
        if ((flags & F_NOLAYOUT) && is_layout(in[i]))
            continue;
        out[k++] = in[i];
    }
    if (!(flags & F_NOLAYOUT) && (flags & F_LENIENT_END))
        while (k > 0 && (out[k - 1] == TOKEN_EOL || out[k - 1] == TOKEN_DEDENT))
            k--;
    return k;
}

static void expect_seq(const char *src, size_t len, const TokenType *exp, int ne, int flags) {
    int n = lex_all(src, len);
    if (n >= MAXTOK) {
        show_src(src, len);
        FAILF("lexer se nezastavil (%d tokenu bez EOF/chyby) - nekonecna smycka?", n);
    }
    TokenType *act = malloc(sizeof(TokenType) * (size_t)(n + 1));
    TokenType *fa = malloc(sizeof(TokenType) * (size_t)(n + 1));
    TokenType *fe = malloc(sizeof(TokenType) * (size_t)(ne + 1));
    for (int i = 0; i < n - 1; i++)
        act[i] = got[i].type;
    TokenType last = got[n - 1].type;
    int term_ok = (flags & F_ERR_END) ? is_err(last) : (last == TOKEN_EOF);
    int na = filter(act, n - 1, fa, flags);
    int nf = filter(exp, ne, fe, flags);
    int same = term_ok && na == nf && (na == 0 || memcmp(fa, fe, sizeof(TokenType) * (size_t)na) == 0);
    if (!same) {
        show_src(src, len);
        print_types("ocekavano", fe, nf);
        fprintf(stderr, "    ocekavany konec: %s\n", (flags & F_ERR_END) ? "chybovy token" : "TOKEN_EOF");
        print_types("skutecne ", fa, na);
        fprintf(stderr, "    skutecny konec : %s\n", tname(last));
        free(act);
        free(fa);
        free(fe);
        FAILF("posloupnost tokenu nesouhlasi");
    }
    free(act);
    free(fa);
    free(fe);
}

static void expect_err_any(const char *src, size_t len) {
    int n = lex_all(src, len);
    if (n >= MAXTOK) {
        show_src(src, len);
        FAILF("lexer se nezastavil - nekonecna smycka?");
    }
    if (!is_err(got[n - 1].type)) {
        TokenType *a = malloc(sizeof(TokenType) * (size_t)n);
        for (int i = 0; i < n; i++)
            a[i] = got[i].type;
        show_src(src, len);
        print_types("skutecne", a, n);
        free(a);
        FAILF("ocekavana lexikalni chyba (TOKEN_ERROR), lexer ji nehlasi");
    }
}

static void expect_tok(const char *src, size_t len, int idx, TokenType type, const char *val) {
    int n = lex_all(src, len);
    if (idx >= n) {
        show_src(src, len);
        FAILF("token #%d neexistuje (lexer vratil %d tokenu)", idx, n);
    }
    if (got[idx].type != type) {
        show_src(src, len);
        FAILF("token #%d: ocekavano %s, vraceno %s", idx, tname(type), tname(got[idx].type));
    }
    if (val) {
        if (!got[idx].value) {
            show_src(src, len);
            FAILF("token #%d (%s) ma value == NULL, ocekavano \"%s\"", idx, tname(type), val);
        }
        if (strcmp(got[idx].value, val) != 0) {
            show_src(src, len);
            fputs("    ocekavana hodnota: ", stderr);
            pesc(stderr, val, strlen(val));
            fputs("\n    skutecna hodnota : ", stderr);
            pesc(stderr, got[idx].value, strlen(got[idx].value));
            fputc('\n', stderr);
            FAILF("hodnota tokenu #%d nesouhlasi", idx);
        }
    }
}

static void expect_line(const char *src, size_t len, int nth, unsigned line) {
    int n = lex_all(src, len);
    int k = -1;
    for (int i = 0; i < n; i++) {
        if (is_layout(got[i].type) || got[i].type == TOKEN_EOF)
            continue;
        if (++k == nth) {
            if (got[i].line != line) {
                show_src(src, len);
                FAILF("%d. token (%s) ma line=%u, ocekavano %u", nth, tname(got[i].type), got[i].line, line);
            }
            return;
        }
    }
    show_src(src, len);
    FAILF("%d. neprazdny token neexistuje", nth);
}

static void seq1(const char *src, TokenType t, int flags) { expect_seq(src, strlen(src), &t, 1, flags); }

static char *build(const char *pre, char c, size_t n, const char *post) {
    size_t lp = strlen(pre), ls = strlen(post);
    char *s = malloc(lp + n + ls + 1);
    memcpy(s, pre, lp);
    memset(s + lp, c, n);
    memcpy(s + lp + n, post, ls);
    s[lp + n + ls] = '\0';
    return s;
}

#define SEQ_(fl, src, ...)                                                                                             \
    do {                                                                                                               \
        g_line = __LINE__;                                                                                             \
        const TokenType e_[] = {TOKEN_EOF, ##__VA_ARGS__};                                                             \
        expect_seq((src), strlen(src), e_ + 1, (int)(sizeof e_ / sizeof e_[0]) - 1, (fl));                             \
    } while (0)
#define TOK(src, ...) SEQ_(F_NOLAYOUT, src, ##__VA_ARGS__)
#define LAY(src, ...) SEQ_(0, src, ##__VA_ARGS__)
#define LAYL(src, ...) SEQ_(F_LENIENT_END, src, ##__VA_ARGS__)
#define TOKERR(src, ...) SEQ_(F_NOLAYOUT | F_ERR_END, src, ##__VA_ARGS__)
#define LAYERR(src, ...) SEQ_(F_ERR_END, src, ##__VA_ARGS__)
#define ERRANY(src)                                                                                                    \
    do {                                                                                                               \
        g_line = __LINE__;                                                                                             \
        expect_err_any((src), strlen(src));                                                                            \
    } while (0)

/* ------------------------------------------------------------------ */
/* registrace testu                                                    */
/* ------------------------------------------------------------------ */
typedef void (*test_fn)(void);
#define MAXTESTS 512
static struct {
    const char *name;
    test_fn fn;
} tests[MAXTESTS];
static int ntests;

#define TEST(tn)                                                                                                       \
    static void tn(void);                                                                                              \
    __attribute__((constructor)) static void reg_##tn(void) {                                                          \
        tests[ntests].name = #tn;                                                                                      \
        tests[ntests++].fn = tn;                                                                                       \
    }                                                                                                                  \
    static void tn(void)

/* ================================================================== */
/* 0. zaklad                                                           */
/* ================================================================== */
TEST(a_init_and_cleanup) {
    Lexer *l = lexer_init();
    CHK(l != NULL);
    CHK(l->line == 1);
    lexer_cleanup(&l);
    CHK(l == NULL);
}

TEST(a_null_lexer_gives_error) {
    Token t = get_next_token(NULL);
    CHK(t.type == TOKEN_ERROR);
}

TEST(a_empty_input_is_only_eof) { TOK(""); }

TEST(a_eof_is_sticky) {
    feed("a\n", 2);
    Lexer *l = lexer_init();
    CHK(l != NULL);
    Token t;
    int guard = 0;
    do {
        t = get_next_token(l);
    } while (t.type != TOKEN_EOF && ++guard < 20);
    CHK(t.type == TOKEN_EOF);
    for (int i = 0; i < 3; i++) {
        t = get_next_token(l);
        CHK(t.type == TOKEN_EOF);
    }
}

/* ================================================================== */
/* 1. klicova slova a identifikatory                                   */
/* ================================================================== */
TEST(kw_recognized) {
    static const struct {
        const char *s;
        TokenType t;
    } K[] = {{"def", TOKEN_DEF},       {"do", TOKEN_DO},       {"Double", TOKEN_DOUBLE}, {"else", TOKEN_ELSE},
             {"if", TOKEN_IF},         {"import", TOKEN_IMPORT}, {"Int", TOKEN_INT},       {"return", TOKEN_RETURN},
             {"String", TOKEN_STRING}, {"then", TOKEN_THEN},   {"Unit", TOKEN_UNIT},     {"val", TOKEN_VAL},
             {"var", TOKEN_VAR},       {"while", TOKEN_WHILE}};
    static const char *suf[] = {"", " ", "\n", "(", ")", ":", "=", ",", "//c", " x"};
    char buf[64];
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof K / sizeof K[0]; i++)
        for (size_t j = 0; j < sizeof suf / sizeof suf[0]; j++) {
            snprintf(buf, sizeof buf, "%s%s", K[i].s, suf[j]);
            SOFT(expect_tok(buf, strlen(buf), 0, K[i].t, NULL));
        }
}

TEST(kw_case_sensitive_and_lookalikes_are_identifiers) {
    static const char *ids[] = {"Def",    "DEF",    "Do",      "DO",      "double",  "DOUBLE",  "Else",    "If",
                                "IF",     "Import", "int",     "INT",     "Return",  "string",  "STRING",  "Then",
                                "unit",   "Val",    "VAL",     "Var",     "While",   "WHILE",   "define",  "dof",
                                "iff",    "importx", "Integer", "Ints",    "values",  "variable", "whiled",  "thenn",
                                "returns", "Unit1", "String_", "_def",    "def_",    "def1",    "d",       "D",
                                "e",      "i",      "I",       "r",       "S",       "t",       "U",       "v",
                                "w",      "va",     "vx",      "dx",      "ifj26",   "main",    "print",   "x"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++)
        SOFT(expect_tok(ids[i], strlen(ids[i]), 0, T_ID, ids[i]));
}

TEST(id_valid_forms) {
    static const char *ids[] = {"a",   "Z",    "abc",    "aBc",     "a1",    "a_1",     "x_1_y",  "_a",
                                "_1",  "__a",  "___x",   "a_",      "a__",   "A_B_C_9", "_a_b",   "name123"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        SOFT(expect_tok(ids[i], strlen(ids[i]), 0, T_ID, ids[i]));
        SOFT(seq1(ids[i], T_ID, F_NOLAYOUT));
    }
}

TEST(id_lone_underscore_is_error) {
    ERRANY("_");
    ERRANY("_\n");
    ERRANY("_ x\n");
    ERRANY("__");
    ERRANY("___\n");
    ERRANY("_+\n");
    ERRANY("_(\n");
}

TEST(id_followed_by_stuff) {
    TOK("a+b", T_ID, T_ADD, T_ID);
    TOK("a-b", T_ID, T_SUB, T_ID);
    TOK("a_b-c", T_ID, T_SUB, T_ID);
    TOK("x1 2", T_ID, T_INT);
    TOK("a(b)", T_ID, T_LBR, T_ID, T_RBR);
    TOK("a,b", T_ID, T_COM, T_ID);
    TOK("a:b", T_ID, T_COL, T_ID);
    TOK("a;b", T_ID, T_SEM, T_ID);
    TOK("a\"x\"", T_ID, T_STR);
    TOK("a//c", T_ID);
    TOK("a/*c*/", T_ID);
    TOK("a/*c*/b", T_ID, T_ID);
}

TEST(kw_in_context) {
    TOK("if(x)", TOKEN_IF, T_LBR, T_ID, T_RBR);
    TOK("while(x)", TOKEN_WHILE, T_LBR, T_ID, T_RBR);
    TOK("val x=1", TOKEN_VAL, T_ID, T_ASG, T_INT);
    TOK("var x:Int=5", TOKEN_VAR, T_ID, T_COL, TOKEN_INT, T_ASG, T_INT);
    TOK("def f()=()", TOKEN_DEF, T_ID, T_LBR, T_RBR, T_ASG, T_LBR, T_RBR);
    TOK("return()", TOKEN_RETURN, T_LBR, T_RBR);
    TOK("Int,String,Double,Unit", TOKEN_INT, T_COM, TOKEN_STRING, T_COM, TOKEN_DOUBLE, T_COM, TOKEN_UNIT);
    TOK("if x then y else z", TOKEN_IF, T_ID, TOKEN_THEN, T_ID, TOKEN_ELSE, T_ID);
    TOK("while x do y", TOKEN_WHILE, T_ID, TOKEN_DO, T_ID);
    TOK("if/**/x", TOKEN_IF, T_ID);
}

/* ================================================================== */
/* 2. delky lexemu (hranice realloc v append_char: 50/51 znaku)        */
/* ================================================================== */
static const size_t LENS[] = {1, 2, 48, 49, 50, 51, 52, 59, 60, 61, 62, 100, 1000, 10000};

TEST(len_identifier) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("", 'a', LENS[i], "");
        SOFT(expect_tok(s, strlen(s), 0, T_ID, s));
        free(s);
    }
}

TEST(len_int) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("", '7', LENS[i], "");
        SOFT(expect_tok(s, strlen(s), 0, T_INT, s));
        free(s);
    }
}

TEST(len_double) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("1.", '5', LENS[i], "");
        SOFT(expect_tok(s, strlen(s), 0, T_DBL, s));
        free(s);
    }
}

TEST(len_string) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("\"", 'x', LENS[i], "\"");
        char *v = build("", 'x', LENS[i], "");
        SOFT(expect_tok(s, strlen(s), 0, T_STR, v));
        free(s);
        free(v);
    }
}

TEST(len_multiline_string) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("\"\"\"", 'x', LENS[i], "\"\"\"");
        char *v = build("", 'x', LENS[i], "");
        SOFT(expect_tok(s, strlen(s), 0, T_STR, v));
        free(s);
        free(v);
    }
}

TEST(len_comments) {
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof LENS / sizeof LENS[0]; i++) {
        char *s = build("// ", 'x', LENS[i], "\ny\n");
        SOFT(TOK(s, T_ID));
        free(s);
        s = build("/* ", 'x', LENS[i], " */ y");
        SOFT(TOK(s, T_ID));
        free(s);
    }
}

TEST(len_many_lines) {
    enum { L = 3000 };
    char *s = malloc(L * 3 + 1);
    for (int i = 0; i < L; i++)
        memcpy(s + i * 3, "ab\n", 3);
    s[L * 3] = '\0';
    int n = lex_all(s, strlen(s));
    CHK(n < MAXTOK);
    CHK(got[n - 1].type == TOKEN_EOF);
    int ids = 0, eols = 0;
    for (int i = 0; i < n; i++) {
        ids += got[i].type == T_ID;
        eols += got[i].type == T_EOL;
    }
    CHK(ids == L);
    CHK(eols == L);
}

/* ================================================================== */
/* 3. cela cisla                                                       */
/* ================================================================== */
TEST(int_valid) {
    static const char *v[] = {"0", "1", "7", "10", "42", "123456789", "2147483647", "1_000", "1_000_000", "9_9"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++) {
        SOFT(seq1(v[i], T_INT, F_NOLAYOUT));
        char buf[64];
        snprintf(buf, sizeof buf, "%s\n", v[i]);
        SOFT(seq1(buf, T_INT, F_NOLAYOUT));
        if (!strchr(v[i], '_'))
            SOFT(expect_tok(v[i], strlen(v[i]), 0, T_INT, v[i]));
    }
}

TEST(int_underscore_errors) {
    ERRANY("1_");
    ERRANY("1_\n");
    ERRANY("1_a\n");
    ERRANY("1__\n");
    ERRANY("1_000_\n");
    ERRANY("1_+2\n");
    ERRANY("1_.5\n");
}

TEST(int_leading_zero_is_error) {
    /* "Nenulovy literal nesmi zacinat nulou" */
    g_line = __LINE__;
    SOFT(ERRANY("01\n"));
    SOFT(ERRANY("007\n"));
    SOFT(ERRANY("09\n"));
    SOFT(ERRANY("0_1\n"));
}

TEST(int_with_unary_and_operators) {
    TOK("-5", T_SUB, T_INT);
    TOK("- 5", T_SUB, T_INT);
    TOK("--5", T_SUB, T_SUB, T_INT);
    TOK("5-3", T_INT, T_SUB, T_INT);
    TOK("5 -3", T_INT, T_SUB, T_INT);
    TOK("1 2", T_INT, T_INT);
    TOK("1+2*3/4", T_INT, T_ADD, T_INT, T_MUL, T_INT, T_DIV, T_INT);
    TOK("12abc", T_INT, T_ID);
    TOK("1//c", T_INT);
    TOK("1/**/2", T_INT, T_INT);
    TOK("(1)", T_LBR, T_INT, T_RBR);
}

/* ================================================================== */
/* 4. desetinna cisla                                                  */
/* ================================================================== */
TEST(dbl_valid_types) {
    static const char *v[] = {"0.0",  "0.5",   "1.5",  "123.456", ".5",     ".25",  "1e5",    "1E5",     "1e+5",
                              "1e-5", "1E-5",  "1.5e10", "1.5E+10", "1.5e-10", ".5e3", "0e0",    "0e1",     "0.5e-3",
                              "1.5d", "1.5D",  ".5d",  "1.5e3d",  "1e3D",   "1_000.5", "1e1_0", "1_0e5",   "0.5d"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++) {
        SOFT(seq1(v[i], T_DBL, F_NOLAYOUT));
        char buf[64];
        snprintf(buf, sizeof buf, "%s\n", v[i]);
        SOFT(seq1(buf, T_DBL, F_NOLAYOUT));
    }
}

TEST(dbl_values_preserved) {
    /* bez sufixu d a bez podtrzitek musi lexem odpovidat zdroji (pozor na nulu na zacatku) */
    static const char *v[] = {"0.0", "0.5", "1.5", "123.456", ".5", ".25", "1e5", "1E5", "1e+5", "1e-5",
                              "1.5e10", "1.5E+10", "1.5e-10", ".5e3", "0e0", "0e1", "0.5e-3", "10.01"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++)
        SOFT(expect_tok(v[i], strlen(v[i]), 0, T_DBL, v[i]));
}

TEST(dbl_invalid) {
    static const char *bad[] = {"1.\n",   "1.",     "0.\n",   "1.e5\n", "1e\n",    "1e",      "1e+\n",  "1e-\n",
                                "1E\n",   "1e+x\n", "1.5e\n", "1.5e+\n", "1.5e-\n", "0e\n",     "0e+\n",  "1.x\n",
                                "1._\n",  "1.5e+_\n", "1e_5\n"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

TEST(dbl_with_operators) {
    TOK("1.5+.5", T_DBL, T_ADD, T_DBL);
    TOK("1.5-1e-3", T_DBL, T_SUB, T_DBL);
    TOK("1e5+1", T_DBL, T_ADD, T_INT);
    TOK("1e5-1", T_DBL, T_SUB, T_INT);
    TOK("1 .5", T_INT, T_DBL);
    TOK("12.5abc", T_DBL, T_ID);
    TOK("1.5 2.5", T_DBL, T_DBL);
    TOK("(1.5)", T_LBR, T_DBL, T_RBR);
    TOK("x=.5", T_ID, T_ASG, T_DBL);
    TOK("1.5//c", T_DBL);
}

/* ================================================================== */
/* 5. tecka                                                            */
/* ================================================================== */
TEST(dot_does_not_eat_next_char) {
    TOK("a.b", T_ID, T_DOT, T_ID);
    TOK("a.b.c", T_ID, T_DOT, T_ID, T_DOT, T_ID);
    TOK("a. b", T_ID, T_DOT, T_ID);
    TOK("a .b", T_ID, T_DOT, T_ID);
    TOK("..", T_DOT, T_DOT);
    TOK(".(", T_DOT, T_LBR);
    TOK(".+", T_DOT, T_ADD);
    TOK(".\"x\"", T_DOT, T_STR);
    TOK("ifj26.*", T_ID, T_DOT, T_MUL);
    TOK("x.toInt", T_ID, T_DOT, T_ID);
    TOK(".", T_DOT);
    TOK(". 5", T_DOT, T_INT);
}

/* ================================================================== */
/* 6. retezce                                                          */
/* ================================================================== */
TEST(str_valid_values) {
    static const struct {
        const char *src, *val;
    } S[] = {
        {"\"\"", ""},
        {"\"a\"", "a"},
        {"\"hello world\"", "hello world"},
        {"\"   \"", "   "},
        {"\"\\n\"", "\n"},
        {"\"\\t\"", "\t"},
        {"\"\\r\"", "\r"},
        {"\"\\\\\"", "\\"},
        {"\"\\\"\"", "\""},
        {"\"a\\nb\"", "a\nb"},
        {"\"\\n\\n\"", "\n\n"},
        {"\"\\\\n\"", "\\n"},
        {"\"\\\\\\\\\"", "\\\\"},
        {"\"\\\"\\\"\"", "\"\""},
        {"\"say \\\"hi\\\"\"", "say \"hi\""},
        {"\"a\\\\\"", "a\\"},
        {"\"\\\\a\"", "\\a"},
        {"\"// not comment\"", "// not comment"},
        {"\"/* not comment */\"", "/* not comment */"},
        {"\"#$%&'`@\"", "#$%&'`@"},
        {"\"tab\there\"", "tab\there"},
        {"\"a)b(\"", "a)b("},
        {"\"1.5e3\"", "1.5e3"},
        {"\"\\n\"", "\n"},
        {"\"a\\tb\\tc\"", "a\tb\tc"},
        {"\"\\r\\n\"", "\r\n"},
    };
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) {
        SOFT(expect_tok(S[i].src, strlen(S[i].src), 0, T_STR, S[i].val));
        SOFT(seq1(S[i].src, T_STR, F_NOLAYOUT));
    }
}

TEST(str_invalid) {
    static const char *bad[] = {
        "\"abc\n",     "\"abc",      "\"",         "\"\n",        "\"\\x\"",     "\"\\a\"",    "\"\\0\"",
        "\"\\'\"",     "\"\\ \"",    "\"abc\\",    "\"\\",        "\"abc\\\"",   "\"a\\qb\"",  "\"\\u0041\"",
        "\"\\/\"",     "\"\\b\"",    "\"\\f\"",    "\"\\$\"",     "\"ab\ncd\"",  "\"a",        "\"a\n\"",
        "x = \"abc\n", "\"abc\\n",
    };
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

TEST(str_in_context) {
    TOK("\"a\" \"b\"", T_STR, T_STR);
    TOK("\"a\"\"b\"", T_STR, T_STR);
    TOK("\"a\"+\"b\"", T_STR, T_ADD, T_STR);
    TOK("(\"x\")", T_LBR, T_STR, T_RBR);
    TOK("\"a\",\"b\"", T_STR, T_COM, T_STR);
    TOK("x=\"y\"", T_ID, T_ASG, T_STR);
    TOK("\"\"+\"\"", T_STR, T_ADD, T_STR);
    TOK("\"\" \"\"", T_STR, T_STR);
    TOK("\"\",\"\"", T_STR, T_COM, T_STR);
    TOK("\"\")", T_STR, T_RBR);
    TOK("x = \"a\" + \"b\" // c", T_ID, T_ASG, T_STR, T_ADD, T_STR);
    TOK("\"a\" // c \"d\"", T_STR);
    TOK("\"a\" /* \" */ \"b\"", T_STR, T_STR);
    TOK("// \"abc\nx", T_ID);
    TOK("print(\"hi\")", T_ID, T_LBR, T_STR, T_RBR);
}

/* ================================================================== */
/* 7. viceradkove retezce                                              */
/* ================================================================== */
TEST(ml_valid_values) {
    static const struct {
        const char *src, *val;
    } S[] = {
        {"\"\"\"abc\"\"\"", "abc"},
        {"\"\"\"\"\"\"", ""},
        {"\"\"\"a\"b\"\"\"", "a\"b"},
        {"\"\"\"a\"\"b\"\"\"", "a\"\"b"},
        {"\"\"\"a\\nb\"\"\"", "a\\nb"}, /* escape sekvence se nevyhodnocuji */
        {"\"\"\"A\nhoj s\\nvete\n\"\"\"", "A\nhoj s\\nvete\n"}, /* priklad ze specifikace */
        {"\"\"\"  \"\"\"", "  "},
        {"\"\"\"//x\"\"\"", "//x"},
        {"\"\"\"/*\"\"\"", "/*"},
        {"\"\"\"\n\"\"\"", "\n"},
        {"\"\"\"\n\n\n\"\"\"", "\n\n\n"},
        {"\"\"\"\"a\"\"\"", "\"a"},
        {"\"\"\"a\\\"\"\"", "a\\"},
        {"\"\"\"line1\nline2\"\"\"", "line1\nline2"},
        {"\"\"\"\tx\t\"\"\"", "\tx\t"},
    };
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) {
        SOFT(expect_tok(S[i].src, strlen(S[i].src), 0, T_STR, S[i].val));
        SOFT(seq1(S[i].src, T_STR, F_NOLAYOUT));
    }
}

TEST(ml_unterminated_is_error) {
    static const char *bad[] = {"\"\"\"abc", "\"\"\"", "\"\"\"abc\"\"", "\"\"\"abc\"", "\"\"\"abc\n\n", "\"\"\"\"\"",
                                "x = \"\"\"abc\n"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

TEST(ml_in_context) {
    TOK("\"\"\"a\"\"\" + x", T_STR, T_ADD, T_ID);
    TOK("x=\"\"\"a\nb\"\"\"", T_ID, T_ASG, T_STR);
    LAY("x = \"\"\"a\nb\"\"\"\ny\n", T_ID, T_ASG, T_STR, T_EOL, T_ID, T_EOL);
}

/* ================================================================== */
/* 8. operatory a interpunkce                                          */
/* ================================================================== */
static const struct {
    const char *s;
    TokenType t;
} OPS[] = {{"+", TOKEN_ADD},      {"-", TOKEN_SUB},       {"*", TOKEN_MUL},      {"/", TOKEN_DIV},
           {"=", TOKEN_ASSIGN},   {"==", TOKEN_EQ},       {"!=", TOKEN_NEQ},     {"!", TOKEN_NOT},
           {"<", TOKEN_LT},       {"<=", TOKEN_LTE},      {">", TOKEN_GT},       {">=", TOKEN_GTE},
           {"(", TOKEN_LBRACKET}, {")", TOKEN_RBRACKET},  {":", TOKEN_COLON},    {";", TOKEN_SEMICOLON},
           {",", TOKEN_COMMA},    {".", TOKEN_DOT}};
#define NOPS (sizeof OPS / sizeof OPS[0])

static void ops_variant(const char *pre, const char *post, int has_id_before, int has_id_after) {
    for (size_t i = 0; i < NOPS; i++) {
        char buf[64];
        snprintf(buf, sizeof buf, "%s%s%s", pre, OPS[i].s, post);
        TokenType e[3];
        int k = 0;
        if (has_id_before)
            e[k++] = T_ID;
        e[k++] = OPS[i].t;
        if (has_id_after)
            e[k++] = T_ID;
        g_line = __LINE__;
        SOFT(expect_seq(buf, strlen(buf), e, k, F_NOLAYOUT));
    }
}

TEST(op_alone) { ops_variant("", "", 0, 0); }
TEST(op_with_newline) { ops_variant("", "\n", 0, 0); }
TEST(op_after_space) { ops_variant(" ", "", 0, 0); }
TEST(op_then_ident_spaced) { ops_variant("", " a", 0, 1); }
TEST(op_then_ident_glued) { ops_variant("", "a", 0, 1); }
TEST(op_after_ident_glued) { ops_variant("a", "", 1, 0); }
TEST(op_between_idents_glued) { ops_variant("a", "b", 1, 1); }
TEST(op_between_idents_spaced) { ops_variant("a ", " b", 1, 1); }

TEST(op_sequences) {
    TOK("===", T_EQ, T_ASG);
    TOK("!==", T_NEQ, T_ASG);
    TOK("<=<=", T_LTE, T_LTE);
    TOK("<<", T_LT, T_LT);
    TOK(">>", T_GT, T_GT);
    TOK("<>", T_LT, T_GT);
    TOK("=<", T_ASG, T_LT);
    TOK("=>", T_ASG, T_GT);
    TOK("!!", T_NOT, T_NOT);
    TOK("!=!", T_NEQ, T_NOT);
    TOK("<==", T_LTE, T_ASG);
    TOK(">==", T_GTE, T_ASG);
    TOK("+=", T_ADD, T_ASG);
    TOK("-=", T_SUB, T_ASG);
    TOK("*=", T_MUL, T_ASG);
    TOK("/=", T_DIV, T_ASG);
    TOK("->", T_SUB, T_GT);
    TOK("<-", T_LT, T_SUB);
    TOK("!(", T_NOT, T_LBR);
    TOK("= =", T_ASG, T_ASG);
    TOK("! =", T_NOT, T_ASG);
    TOK("< =", T_LT, T_ASG);
    TOK("a=-1", T_ID, T_ASG, T_SUB, T_INT);
    TOK("a==-b", T_ID, T_EQ, T_SUB, T_ID);
    TOK("a*-b", T_ID, T_MUL, T_SUB, T_ID);
    TOK("a+ +b", T_ID, T_ADD, T_ADD, T_ID);
    TOK("a/-b", T_ID, T_DIV, T_SUB, T_ID);
    TOK("1--1", T_INT, T_SUB, T_SUB, T_INT);
    TOK("a<=b", T_ID, T_LTE, T_ID);
    TOK("a>=b", T_ID, T_GTE, T_ID);
    TOK("a!=b", T_ID, T_NEQ, T_ID);
    TOK("a==b", T_ID, T_EQ, T_ID);
    TOK("a<b>c", T_ID, T_LT, T_ID, T_GT, T_ID);
}

TEST(op_brackets) {
    TOK("()", T_LBR, T_RBR);
    TOK("((()))", T_LBR, T_LBR, T_LBR, T_RBR, T_RBR, T_RBR);
    TOK("f(a,b)", T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR);
    TOK("f(a, b)", T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR);
    TOK("();", T_LBR, T_RBR, T_SEM);
    TOK("(;)", T_LBR, T_SEM, T_RBR);
    TOK(")(", T_RBR, T_LBR);
}

/* ================================================================== */
/* 9. neznama a divna znaky                                            */
/* ================================================================== */
TEST(chr_unknown_printable) {
    /* '[' ']' '&' '|' zamerne vynechany - patri do rozsireni */
    static const char chars[] = "#$%^~`?'\\{}";
    g_line = __LINE__;
    for (size_t i = 0; chars[i]; i++) {
        char a[8] = {chars[i], 0};
        char b[16] = {'x', ' ', chars[i], ' ', 'y', '\n', 0};
        char c[8] = {chars[i], '\n', 0};
        char d[8] = {'x', '\n', chars[i], '\n', 0};
        char e[8] = {'x', chars[i], 'y', 0};
        SOFT(expect_err_any(a, strlen(a)));
        SOFT(expect_err_any(b, strlen(b)));
        SOFT(expect_err_any(c, strlen(c)));
        SOFT(expect_err_any(d, strlen(d)));
        SOFT(expect_err_any(e, strlen(e)));
    }
}

TEST(chr_unknown_control_and_highbit) {
    static const unsigned char codes[] = {1, 2, 7, 27, 127, 128, 160, 195, 200, 254, 255};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof codes; i++) {
        char b[8] = {'x', ' ', (char)codes[i], ' ', 'y', '\n', 0};
        SOFT(expect_err_any(b, strlen(b)));
    }
}

TEST(chr_nul_byte) {
    char src[] = {'a', ' ', 0, ' ', 'b', '\n'};
    CHK((expect_err_any(src, sizeof src), 1));
}

TEST(chr_unknown_after_valid_tokens) {
    ERRANY("x = 1 # c\n");
    ERRANY("x = 1 $\n");
    ERRANY("print(\"a\") ?\n");
    TOKERR("a ? b", T_ID);
    TOKERR("1 + #", T_INT, T_ADD);
}

/* ================================================================== */
/* 10. @main                                                           */
/* ================================================================== */
TEST(main_annotation_ok) {
    TOK("@main", T_MAIN);
    TOK("@main def run(): Unit =", T_MAIN, TOKEN_DEF, T_ID, T_LBR, T_RBR, T_COL, TOKEN_UNIT, T_ASG);
    TOK("@main\ndef run", T_MAIN, TOKEN_DEF, T_ID);
    TOK("@main ", T_MAIN);
}

TEST(main_annotation_layout) {
    LAY("@main\ndef f\n", T_MAIN, T_EOL, TOKEN_DEF, T_ID, T_EOL);
    LAY("@main def f\n", T_MAIN, TOKEN_DEF, T_ID, T_EOL);
}

TEST(main_annotation_invalid) {
    static const char *bad[] = {"@",   "@\n",   "@m",   "@m\n",  "@ma\n", "@mai\n", "@x\n",
                                "@ main\n", "@Main\n", "@@main\n", "@MAIN\n", "@mian\n", "@ma in\n"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

/* ================================================================== */
/* 11. komentare                                                       */
/* ================================================================== */
TEST(com_line) {
    TOK("// comment\n");
    TOK("// comment");
    TOK("//");
    TOK("//\n");
    TOK("a // c\nb\n", T_ID, T_ID);
    TOK("a//c\nb", T_ID, T_ID);
    TOK("// /* \nx", T_ID);
    TOK("// */ x");
    TOK("///\nx", T_ID);
    TOK("// # $ @ ` \" \\ \nx", T_ID);
    TOK("//\t\n//  \nx", T_ID);
}

TEST(com_block_simple) {
    TOK("/**/");
    TOK("/* */");
    TOK("/* c */");
    TOK("a/**/b", T_ID, T_ID);
    TOK("a/* */b/* */c", T_ID, T_ID, T_ID);
    TOK("1/**/2", T_INT, T_INT);
    TOK("a/* c */ +b", T_ID, T_ADD, T_ID);
    TOK("x/*c*/=1", T_ID, T_ASG, T_INT);
    TOK("/* // */ x", T_ID);
    TOK("/* \" */ x", T_ID);
    TOK("/* # $ @ ` */ x", T_ID);
}

TEST(com_block_star_slash_edge_cases) {
    /* konce komentare s vice hvezdickami / lomitky uvnitr */
    TOK("/* a **/ b", T_ID);
    TOK("/***/ b", T_ID);
    TOK("/* a ***/ b", T_ID);
    TOK("/** doc **/ b", T_ID);
    TOK("/* * / */ b", T_ID);
    TOK("/* / * */ b", T_ID);
    TOK("/* a */* b", T_MUL, T_ID);
    TOK("/* a *//* b */ c", T_ID);
    TOK("/* a */ /* b */ c", T_ID);
}

TEST(com_block_nested) {
    TOK("/* a /* b */ c */ d", T_ID);
    TOK("/* /* /* */ */ */ x", T_ID);
    TOK("/*/**/*/ x", T_ID);
    TOK("/* a /* b */ c /* d */ e */ x", T_ID);
    TOK("/* /**/ */ x", T_ID);
}

TEST(com_block_nested_edge) {
    /* sekvence slash-hvezdicka za jinym lomitkem uvnitr komentare ma otevrit vnoreny komentar (Scala) */
    TOKERR("/* a //* b */ c"); /* vnoreny komentar zustane neuzavreny -> chyba */
    TOKERR("/* //* */ x");
}

TEST(com_block_unterminated_is_error) {
    static const char *bad[] = {"/*",        "/* abc",    "/* /* */",   "/* a *",  "/* a *\n", "x /* y\n",
                                "/* a\n\n",  "/*/",       "/* /* /* */ */", "a /* b"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

TEST(com_stray_closers_and_slashes) {
    TOK("*/", T_MUL, T_DIV);
    TOK("a*/b", T_ID, T_MUL, T_DIV, T_ID);
    TOK("/ /", T_DIV, T_DIV);
    TOK("/ *", T_DIV, T_MUL);
    TOK("a / b", T_ID, T_DIV, T_ID);
    TOK("a/b", T_ID, T_DIV, T_ID);
    TOK("a/ /b", T_ID, T_DIV, T_DIV, T_ID);
    TOK("x=1/2", T_ID, T_ASG, T_INT, T_DIV, T_INT);
    TOK("5 / 2 // div", T_INT, T_DIV, T_INT);
}

TEST(com_block_with_newline_then_token_is_error) {
    /* po blokovem komentari s LF uvnitr nesmi na stejnem radku nasledovat token */
    ERRANY("/* a\n */ x\n");
    ERRANY("x /* a\n */ y\n");
    ERRANY("/*\n*/ 1\n");
}

TEST(com_block_with_newline_acts_as_eol) {
    LAY("x /* a\nb */\ny\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("/* a\n */\nx\n", T_ID, T_EOL);
    LAY("x /* a\n */   \ny\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("x /* a\n */ // c\ny\n", T_ID, T_EOL, T_ID, T_EOL);
}

TEST(com_before_prolog) {
    LAY("// c\n/* b */\nimport ifj26.*\n", TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL);
    LAY("/* a\nb */\n\nimport ifj26.*\n", TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL);
    LAY("\n\n// c\n\nimport ifj26.*\n", TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL);
}

/* ================================================================== */
/* 12. prazdne radky, EOL, odsazeni                                    */
/* ================================================================== */
TEST(lay_blank_only) {
    LAY("");
    LAY("\n");
    LAY("\n\n\n");
    LAY("   ");
    LAY("   \n");
    LAY("  \n   \n\n  ");
    LAY("\t");
    LAY("\t\n");
    LAY("\t\n\n  \t \n");
    LAY("// c\n");
    LAY("/* c */");
    LAY("/* c\n d */\n");
    LAY("   // c\n  /* d */\n");
}

TEST(lay_simple_lines) {
    LAY("a\nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n\n\nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("\n\na\n", T_ID, T_EOL);
    LAY("a\n\n", T_ID, T_EOL);
    LAY("a\n   \nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n  \t \nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("a b\nc d\n", T_ID, T_ID, T_EOL, T_ID, T_ID, T_EOL);
    LAY("1\n2\n", T_INT, T_EOL, T_INT, T_EOL);
    LAY("\"a\"\n\"b\"\n", T_STR, T_EOL, T_STR, T_EOL);
    /* ")" na novem radku musi byt odsazena vic nez zacatek logickeho radku (spec s. 3) */
    LAYERR("(\n)\n", T_LBR);      /* ")" ve sloupci 0 -> chyba */
    LAY("(\n )\n", T_LBR, T_RBR, T_EOL); /* ")" odsazena o 1 mezeru -> OK */
    LAY("a;b\n", T_ID, T_SEM, T_ID, T_EOL);
    LAY("a; b;\n", T_ID, T_SEM, T_ID, T_SEM, T_EOL);
}

TEST(lay_every_token_kind_ends_line_with_eol) {
    /* radek koncici kazdym druhem tokenu musi dostat EOL */
    LAY("a\n", T_ID, T_EOL);
    LAY("1\n", T_INT, T_EOL);
    LAY("1.5\n", T_DBL, T_EOL);
    LAY("\"s\"\n", T_STR, T_EOL);
    LAY("\"\"\"s\"\"\"\n", T_STR, T_EOL);
    LAY("()\n", T_LBR, T_RBR, T_EOL);
    LAY("x=\n", T_ID, T_ASG, T_EOL);
    LAY("x +\n", T_ID, T_ADD, T_EOL);
    LAY("x /\n", T_ID, T_DIV, T_EOL);
    LAY("x <\n", T_ID, T_LT, T_EOL);
    LAY("x ==\n", T_ID, T_EQ, T_EOL);
    LAY("x !\n", T_ID, T_NOT, T_EOL);
    LAY("x:\n", T_ID, T_COL, T_EOL);
    LAY("x,\n", T_ID, T_COM, T_EOL);
    LAY("x;\n", T_ID, T_SEM, T_EOL);
    LAY("x.\n", T_ID, T_DOT, T_EOL);
    LAY("if\n", TOKEN_IF, T_EOL);
    LAY("@main\n", T_MAIN, T_EOL);
    LAY("x // c\n", T_ID, T_EOL);
    LAY("x /* c */\n", T_ID, T_EOL);
}

TEST(lay_no_trailing_newline) {
    LAYL("a", T_ID);
    LAYL("a b", T_ID, T_ID);
    LAYL("a\nb", T_ID, T_EOL, T_ID);
    LAYL("a\n  b", T_ID, T_EOL, T_IND, T_ID);
    LAYL("x = 1", T_ID, T_ASG, T_INT);
    LAYL("a // c", T_ID);
    LAYL("a\n  ", T_ID, T_EOL);
    LAYL("a\n\t", T_ID, T_EOL);
}

TEST(lay_indent_basic) {
    LAY("a\n    b\n    c\nd\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL, T_DED, T_ID, T_EOL);
    LAY("a\n b\nc\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL);
    LAY("a\n  b\n    c\nd\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_DED, T_ID, T_EOL);
    LAY("a\n  b\n    c\n  d\ne\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL, T_DED,
        T_ID, T_EOL);
    LAY("a\n  b\nc\n  d\ne\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID,
        T_EOL);
    LAYL("a\n  b\n  c\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL, T_ID, T_EOL);
}

TEST(lay_dedent_to_zero_from_deep) {
    LAY("a\n b\n  c\n   d\n    e\nf\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_IND, T_ID, T_EOL, T_IND, T_ID, T_EOL,
        T_IND, T_ID, T_EOL, T_DED, T_DED, T_DED, T_DED, T_ID, T_EOL);
}

TEST(lay_indent_error_cases) {
    /* dedent na uroven, ktera nebyla na zasobniku */
    LAYERR("a\n    b\n  c\n", T_ID, T_EOL, T_IND, T_ID, T_EOL);
    LAYERR("a\n  b\n    c\n   d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_IND, T_ID, T_EOL);
}

TEST(lay_tab_errors) {
    LAYERR("a\n\tb\n", T_ID, T_EOL);
    LAYERR("\ta\n");
    LAYERR("a\n  \tb\n", T_ID, T_EOL);
    LAYERR("a\n\t  b\n", T_ID, T_EOL);
    LAYERR("a\n \t \tb\n", T_ID, T_EOL);
}

TEST(lay_tab_inside_line_ok) {
    TOK("a\tb", T_ID, T_ID);
    TOK("a \t b", T_ID, T_ID);
    TOK("a\t\t\tb", T_ID, T_ID);
    LAY("a\tb\n", T_ID, T_ID, T_EOL);
    LAYL("a\n  b\tc\n", T_ID, T_EOL, T_IND, T_ID, T_ID, T_EOL);
}

TEST(lay_blank_lines_do_not_leak_state) {
    /* prazdne radky s mezerami/tabulatory nesmi ovlivnit odsazeni dalsiho radku */
    LAYL("a\n  b\n\t\n  c\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n   \n  c\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n          \n  c\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n\n\n\n  c\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n  b\n   \nc\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL);
    LAY("a\n  b\n\t\nc\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL);
    LAY("  \nx\n", T_ID, T_EOL);
    LAY("   \n   \nx\ny\n", T_ID, T_EOL, T_ID, T_EOL);
}

TEST(lay_comment_lines_do_not_change_indent) {
    LAYL("a\n  b\n// c\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n      // c\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n  /* c */\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b\n/* c\n c */\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n  b\n// c\nd\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_DED, T_ID, T_EOL);
    LAYL("a // c\n  b\n", T_ID, T_EOL, T_IND, T_ID, T_EOL);
    LAYL("a\n  b // c\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
    LAYL("a\n  b /* c */\n  d\n", T_ID, T_EOL, T_IND, T_ID, T_EOL, T_ID, T_EOL);
}

TEST(lay_inside_brackets_newline_is_whitespace) {
    LAY("f(a,\n    b)\n", T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR, T_EOL);
    /* koncova carka + ")" na vlastnim radku: ")" ve sloupci 0 je chyba, odsazena je OK */
    LAYERR("f(\n  a,\n  b,\n)\n", T_ID, T_LBR, T_ID, T_COM, T_ID, T_COM);
    LAY("f(\n  a,\n  b,\n )\n", T_ID, T_LBR, T_ID, T_COM, T_ID, T_COM, T_RBR, T_EOL);
    LAY("f(a, // c\n  b)\n", T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR, T_EOL);
    LAY("f(g(\n  1),\n  2)\n", T_ID, T_LBR, T_ID, T_LBR, T_INT, T_RBR, T_COM, T_INT, T_RBR, T_EOL);
    LAY("f(a,\n b)\nc\n", T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR, T_EOL, T_ID, T_EOL);
    LAYL("a\n  f(x,\n      y)\n  z\n", T_ID, T_EOL, T_IND, T_ID, T_LBR, T_ID, T_COM, T_ID, T_RBR, T_EOL, T_ID,
         T_EOL);
    LAYERR("(\n\n  1\n\n)\n", T_LBR, T_INT);
    LAY("(\n\n  1\n\n )\n", T_LBR, T_INT, T_RBR, T_EOL);
    LAYERR("f(\n  /* c */ a\n)\n", T_ID, T_LBR, T_ID);
    LAY("f(\n  /* c */ a\n )\n", T_ID, T_LBR, T_ID, T_RBR, T_EOL);
}

TEST(lay_unbalanced_closing_bracket_does_not_break_eol) {
    LAY("a)\nb\n", T_ID, T_RBR, T_EOL, T_ID, T_EOL);
    LAY(")\nx\ny\n", T_RBR, T_EOL, T_ID, T_EOL, T_ID, T_EOL);
    LAY("))\nx\n", T_RBR, T_RBR, T_EOL, T_ID, T_EOL);
}

/* ================================================================== */
/* 13. cisla radku                                                     */
/* ================================================================== */
TEST(line_numbers) {
    const char *s;
    s = "a\nb\n\nc";
    expect_line(s, strlen(s), 0, 1);
    expect_line(s, strlen(s), 1, 2);
    expect_line(s, strlen(s), 2, 4);
    s = "// c\n/* x\ny */\nz\n";
    expect_line(s, strlen(s), 0, 4);
    s = "x /* \n \n */\ny";
    expect_line(s, strlen(s), 0, 1);
    expect_line(s, strlen(s), 1, 4);
    s = "\"\"\"a\nb\n\"\"\"\nx";
    expect_line(s, strlen(s), 1, 4);
    s = "f(\n  a,\n  b)\nc";
    expect_line(s, strlen(s), 2, 2);
    expect_line(s, strlen(s), 4, 3);
    expect_line(s, strlen(s), 6, 4);
    s = "a\n  \n\t\n\nb";
    expect_line(s, strlen(s), 1, 5);
    s = "a\n  b\n// c\n  d";
    expect_line(s, strlen(s), 2, 4);
    s = "\n\n\nx";
    expect_line(s, strlen(s), 0, 4);
}

/* ================================================================== */
/* 14. EOF ve vsech stavech                                            */
/* ================================================================== */
TEST(eof_in_every_state_valid) {
    TOK("a", T_ID);
    TOK("1", T_INT);
    TOK("0", T_INT);
    TOK("1.5", T_DBL);
    TOK("1e5", T_DBL);
    TOK(".5", T_DBL);
    TOK("1.5d", T_DBL);
    TOK("1e5D", T_DBL);
    TOK("\"a\"", T_STR);
    TOK("\"\"", T_STR);
    TOK("\"\"\"a\"\"\"", T_STR);
    TOK("=", T_ASG);
    TOK("==", T_EQ);
    TOK("!", T_NOT);
    TOK("!=", T_NEQ);
    TOK("<", T_LT);
    TOK("<=", T_LTE);
    TOK(">", T_GT);
    TOK(">=", T_GTE);
    TOK("/", T_DIV);
    TOK(".", T_DOT);
    TOK("@main", T_MAIN);
    TOK("// x");
    TOK("/**/");
    TOK("+", T_ADD);
    TOK(")", T_RBR);
}

/* ================================================================== */
/* 15. cele programy                                                   */
/* ================================================================== */
TEST(prog_prolog_and_function) {
    LAYL("import ifj26.*\n"
         "def f(n: Int): Int =\n"
         "    var r = 1\n"
         "    while n > 1 do\n"
         "        r = r * n\n"
         "    r\n"
         "@main def run(): Unit =\n"
         "    print(f(3))\n",
         TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL,
         TOKEN_DEF, T_ID, T_LBR, T_ID, T_COL, TOKEN_INT, T_RBR, T_COL, TOKEN_INT, T_ASG, T_EOL,
         T_IND, TOKEN_VAR, T_ID, T_ASG, T_INT, T_EOL,
         TOKEN_WHILE, T_ID, T_GT, T_INT, TOKEN_DO, T_EOL,
         T_IND, T_ID, T_ASG, T_ID, T_MUL, T_ID, T_EOL,
         T_DED, T_ID, T_EOL,
         T_DED, T_MAIN, TOKEN_DEF, T_ID, T_LBR, T_RBR, T_COL, TOKEN_UNIT, T_ASG, T_EOL,
         T_IND, T_ID, T_LBR, T_ID, T_LBR, T_INT, T_RBR, T_RBR, T_EOL);
}

TEST(prog_if_else) {
    LAYL("import ifj26.*\n"
         "def g(x: Int): Unit =\n"
         "    if x < 5 then\n"
         "        print(\"small\")\n"
         "    else\n"
         "        ()\n"
         "@main def run(): Unit =\n"
         "    g(1)\n",
         TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL,
         TOKEN_DEF, T_ID, T_LBR, T_ID, T_COL, TOKEN_INT, T_RBR, T_COL, TOKEN_UNIT, T_ASG, T_EOL,
         T_IND, TOKEN_IF, T_ID, T_LT, T_INT, TOKEN_THEN, T_EOL,
         T_IND, T_ID, T_LBR, T_STR, T_RBR, T_EOL,
         T_DED, TOKEN_ELSE, T_EOL,
         T_IND, T_LBR, T_RBR, T_EOL,
         T_DED, T_DED, T_MAIN, TOKEN_DEF, T_ID, T_LBR, T_RBR, T_COL, TOKEN_UNIT, T_ASG, T_EOL,
         T_IND, T_ID, T_LBR, T_INT, T_RBR, T_EOL);
}

TEST(prog_comments_strings_annotation_on_own_line) {
    LAYL("import ifj26.*\n"
         "// komentar\n"
         "@main\n"
         "def run(): Unit =\n"
         "    val s = \"a\\n\"   // text\n"
         "    /* blok */\n"
         "    print(s)\n",
         TOKEN_IMPORT, T_ID, T_DOT, T_MUL, T_EOL,
         T_MAIN, T_EOL,
         TOKEN_DEF, T_ID, T_LBR, T_RBR, T_COL, TOKEN_UNIT, T_ASG, T_EOL,
         T_IND, TOKEN_VAL, T_ID, T_ASG, T_STR, T_EOL,
         T_ID, T_LBR, T_ID, T_RBR, T_EOL);
}

TEST(prog_expression_statements) {
    LAYL("x = 2 * (3 + 4) - 5 / 1.5e0\n"
         "y = a <= b\n"
         "z = \"a\" + \"b\"\n",
         T_ID, T_ASG, T_INT, T_MUL, T_LBR, T_INT, T_ADD, T_INT, T_RBR, T_SUB, T_INT, T_DIV, T_DBL, T_EOL,
         T_ID, T_ASG, T_ID, T_LTE, T_ID, T_EOL,
         T_ID, T_ASG, T_STR, T_ADD, T_STR, T_EOL);
}

/* ================================================================== */
/* 16. zatez                                                           */
/* ================================================================== */
TEST(stress_deep_indentation) {
    enum { L = 50 };
    char *s = malloc((size_t)(L * (L + 4) + 16));
    size_t p = 0;
    for (int i = 0; i < L; i++) {
        memset(s + p, ' ', (size_t)i);
        p += (size_t)i;
        memcpy(s + p, "x\n", 2);
        p += 2;
    }
    memcpy(s + p, "y\n", 2);
    p += 2;
    s[p] = '\0';
    int n = lex_all(s, p);
    CHK(n < MAXTOK);
    CHK(got[n - 1].type == TOKEN_EOF);
    int ind = 0, ded = 0;
    for (int i = 0; i < n; i++) {
        ind += got[i].type == T_IND;
        ded += got[i].type == T_DED;
    }
    CHK(ind == L - 1);
    CHK(ded == L - 1);
}

TEST(stress_many_tokens_one_line) {
    enum { N = 4000 };
    char *s = malloc(N * 2 + 2);
    for (int i = 0; i < N; i++) {
        s[i * 2] = 'a';
        s[i * 2 + 1] = ' ';
    }
    s[N * 2] = '\n';
    s[N * 2 + 1] = '\0';
    int n = lex_all(s, strlen(s));
    CHK(n < MAXTOK);
    int ids = 0;
    for (int i = 0; i < n; i++)
        ids += got[i].type == T_ID;
    CHK(ids == N);
}


/* ================================================================== */
/* 17. doplnujici testy                                                */
/* ================================================================== */

/* nesmi vzniknout JEDEN ciselny literal (jak chyba, tak rozdeleni na vice tokenu je v poradku) */
static void reject_as_single_literal(const char *src) {
    int n = lex_all(src, strlen(src));
    if (n == 2 && (got[0].type == T_INT || got[0].type == T_DBL) && got[1].type == TOKEN_EOF) {
        show_src(src, strlen(src));
        FAILF("nepodporovany zapis nesmi projit jako jediny ciselny literal (%s)", tname(got[0].type));
    }
}

TEST(num_double_underscores_in_fraction) {
    /* spec: "Cislice mohou byt oddeleny podtrzitky stejne jako u celociselneho literalu" */
    static const char *v[] = {"1.5_5", "1.0_0_1", ".5_5", "1_0.5_5", "1.5_5e1_0", "1.5_5d", "1.5e1_0d"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++)
        SOFT(seq1(v[i], T_DBL, F_NOLAYOUT));
}

TEST(num_double_trailing_underscore_is_error) {
    static const char *bad[] = {"1.5_\n", "1.5_5_\n", ".5_\n", "1e5_\n", "1.5e1_\n", "1.5_e1\n", "1e_1\n"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(expect_err_any(bad[i], strlen(bad[i])));
}

TEST(num_unsupported_bases_and_suffixes) {
    /* "Jine ciselne soustavy a sufix L nejsou podporovany", sufixy f a F take ne */
    static const char *bad[] = {"0x10", "0xFF", "0b1", "0B1", "0o7", "1L", "10l", "1.5f", "1.5F", "1e5f", "1e5L"};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        SOFT(reject_as_single_literal(bad[i]));
}

TEST(err_token_has_line_number) {
    static const struct {
        const char *src;
        unsigned line;
    } C[] = {{"#", 1},         {"a\n#\n", 2},        {"a\nb\n$", 3},      {"a\n\n\n?\n", 4},
             {"x = 1\ny = \"abc\n", 2}, {"a\n\n_\n", 3}, {"a\n  b\n\tc\n", 3}};
    g_line = __LINE__;
    for (size_t i = 0; i < sizeof C / sizeof C[0]; i++) {
        SOFT({
            int n = lex_all(C[i].src, strlen(C[i].src));
            if (!is_err(got[n - 1].type)) {
                show_src(C[i].src, strlen(C[i].src));
                FAILF("ocekavana chyba");
            }
            if (got[n - 1].line != C[i].line) {
                show_src(C[i].src, strlen(C[i].src));
                FAILF("chybovy token ma line=%u, ocekavano %u", got[n - 1].line, C[i].line);
            }
        });
    }
}

TEST(eof_after_multiline_block_comment) {
    LAY("x /* a\n */", T_ID, T_EOL);
    LAY("/* a\n */");
    LAY("x /* a\n */  ", T_ID, T_EOL);
    LAY("x /* a\n */ // c", T_ID, T_EOL);
}

TEST(tab_in_comment_only_lines_is_ok) {
    /* radek tvoreny jen komentarem je "prazdny" -> tabulator na jeho zacatku nevadi */
    LAY("\t// c\nx\n", T_ID, T_EOL);
    LAY("a\n\t// c\nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n  \t// c\nb\n", T_ID, T_EOL, T_ID, T_EOL);
    LAY("a\n\t/* c */\nb\n", T_ID, T_EOL, T_ID, T_EOL);
}

TEST(deep_nested_comments) {
    enum { D = 200 };
    char *s = malloc(D * 6 + 32);
    size_t p = 0;
    for (int i = 0; i < D; i++) {
        memcpy(s + p, "/* ", 3);
        p += 3;
    }
    memcpy(s + p, "x ", 2);
    p += 2;
    for (int i = 0; i < D; i++) {
        memcpy(s + p, "*/ ", 3);
        p += 3;
    }
    memcpy(s + p, "y", 2); /* vcetne '\0' */
    TOK(s, T_ID);
    /* o jeden konec min -> neukonceny komentar */
    s[p - 3] = ' ';
    s[p - 2] = ' ';
    s[p - 1] = ' ';
    ERRANY(s);
    free(s);
}

/* vzorky tokenu: kazdy samostatne + kazda dvojice oddelena mezerou musi dat presne 2 tokeny */
static const struct {
    const char *s;
    TokenType t;
} SAMPLES[] = {
    {"x", TOKEN_IDENTIFIER},   {"_a1", TOKEN_IDENTIFIER}, {"1", TOKEN_INT_LITERAL},
    {"0", TOKEN_INT_LITERAL},  {"12_3", TOKEN_INT_LITERAL}, {"1.5", TOKEN_DOUBLE_LITERAL},
    {".5", TOKEN_DOUBLE_LITERAL}, {"1e5", TOKEN_DOUBLE_LITERAL}, {"1.5d", TOKEN_DOUBLE_LITERAL},
    {"\"s\"", TOKEN_STRING_LITERAL}, {"\"\"", TOKEN_STRING_LITERAL}, {"\"\"\"m\"\"\"", TOKEN_STRING_LITERAL},
    {"@main", TOKEN_MAIN},     {"if", TOKEN_IF},          {"val", TOKEN_VAL},
    {"Int", TOKEN_INT},        {"+", TOKEN_ADD},          {"-", TOKEN_SUB},
    {"*", TOKEN_MUL},          {"/", TOKEN_DIV},          {"=", TOKEN_ASSIGN},
    {"==", TOKEN_EQ},          {"!=", TOKEN_NEQ},         {"!", TOKEN_NOT},
    {"<", TOKEN_LT},           {"<=", TOKEN_LTE},         {">", TOKEN_GT},
    {">=", TOKEN_GTE},         {"(", TOKEN_LBRACKET},     {")", TOKEN_RBRACKET},
    {":", TOKEN_COLON},        {";", TOKEN_SEMICOLON},    {",", TOKEN_COMMA},
    {".", TOKEN_DOT}};
#define NSAMP (sizeof SAMPLES / sizeof SAMPLES[0])

TEST(pairs_separated_by_space) {
    for (size_t i = 0; i < NSAMP; i++)
        for (size_t j = 0; j < NSAMP; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s %s", SAMPLES[i].s, SAMPLES[j].s);
            TokenType e[2] = {SAMPLES[i].t, SAMPLES[j].t};
            g_line = __LINE__;
            SOFT(expect_seq(buf, strlen(buf), e, 2, F_NOLAYOUT));
        }
}

TEST(pairs_separated_by_tab) {
    for (size_t i = 0; i < NSAMP; i++)
        for (size_t j = 0; j < NSAMP; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s\t%s", SAMPLES[i].s, SAMPLES[j].s);
            TokenType e[2] = {SAMPLES[i].t, SAMPLES[j].t};
            g_line = __LINE__;
            SOFT(expect_seq(buf, strlen(buf), e, 2, F_NOLAYOUT));
        }
}

TEST(pairs_separated_by_block_comment) {
    for (size_t i = 0; i < NSAMP; i++)
        for (size_t j = 0; j < NSAMP; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s/**/%s", SAMPLES[i].s, SAMPLES[j].s);
            // lomitko a hvezdicka u komentare by se slily s oddelovacem -> nejednoznacne kombinace vynechame
            if (strcmp(SAMPLES[i].s, "/") == 0 || strcmp(SAMPLES[i].s, "*") == 0 || strcmp(SAMPLES[j].s, "/") == 0 ||
                strcmp(SAMPLES[j].s, "*") == 0)
                continue;
            TokenType e[2] = {SAMPLES[i].t, SAMPLES[j].t};
            g_line = __LINE__;
            SOFT(expect_seq(buf, strlen(buf), e, 2, F_NOLAYOUT));
        }
}

TEST(pairs_glued_after_delimiter) {
    /* za oddelovacem / operatorem, ktery se s nicim nesloucuje, muze token nasledovat primo */
    static const char *A[] = {"(", ")", ",", ":", ";", "+", "-"};
    static const TokenType AT[] = {T_LBR, T_RBR, T_COM, T_COL, T_SEM, T_ADD, T_SUB};
    for (size_t i = 0; i < sizeof A / sizeof A[0]; i++)
        for (size_t j = 0; j < NSAMP; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s%s", A[i], SAMPLES[j].s);
            /* "-" + "-"... je v poradku, ale "+"/"-" pred "." ci cislem take; nejednoznacne neni nic */
            TokenType e[2] = {AT[i], SAMPLES[j].t};
            g_line = __LINE__;
            SOFT(expect_seq(buf, strlen(buf), e, 2, F_NOLAYOUT));
        }
}

TEST(pairs_glued_before_delimiter) {
    static const char *B[] = {"(", ")", ",", ":", ";", "+", "-", "*"};
    static const TokenType BT[] = {T_LBR, T_RBR, T_COM, T_COL, T_SEM, T_ADD, T_SUB, T_MUL};
    for (size_t i = 0; i < NSAMP; i++) {
        TokenType t = SAMPLES[i].t;
        /* jen "uzavrene" tokeny: identifikatory, cisla, retezce, klicova slova, @main */
        if (!(t == T_ID || t == T_INT || t == T_DBL || t == T_STR || t == T_MAIN || t == TOKEN_IF || t == TOKEN_VAL ||
              t == TOKEN_INT))
            continue;
        for (size_t j = 0; j < sizeof B / sizeof B[0]; j++) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s%s", SAMPLES[i].s, B[j]);
            TokenType e[2] = {SAMPLES[i].t, BT[j]};
            g_line = __LINE__;
            SOFT(expect_seq(buf, strlen(buf), e, 2, F_NOLAYOUT));
        }
    }
}

/* ================================================================== */
/* runner                                                              */
/* ================================================================== */
static int cmp_tests(const void *a, const void *b) {
    const char *na = *(const char *const *)a, *nb = *(const char *const *)b;
    return strcmp(na, nb);
}

int main(int argc, char **argv) {
    const char *filter = NULL;
    int list_only = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-l") == 0)
            list_only = 1;
        else
            filter = argv[i];
    }
    /* serazeni podle nazvu (struktura zacina ukazatelem na nazev) */
    qsort(tests, (size_t)ntests, sizeof tests[0], cmp_tests);

    g_runs = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    int pass = 0, fail = 0, timeout = 0, crash = 0;
    for (int i = 0; i < ntests; i++) {
        if (filter && !strstr(tests[i].name, filter))
            continue;
        if (list_only) {
            puts(tests[i].name);
            continue;
        }
        printf("[ RUN     ] %s\n", tests[i].name);
        fflush(stdout);
        fflush(stderr);
        pid_t pid = fork();
        if (pid == 0) {
#ifndef __SANITIZE_ADDRESS__ /* AddressSanitizer potrebuje velky virtualni prostor */
            struct rlimit rl = {512u << 20, 512u << 20};
            setrlimit(RLIMIT_AS, &rl);
#endif
            alarm(3);
            tests[i].fn();
            _exit(g_failed ? 1 : 0);
        }
        int st = 0;
        waitpid(pid, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
            printf("[      OK ] %s\n", tests[i].name);
            pass++;
        } else if (WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM) {
            printf("[ TIMEOUT ] %s  (nekonecna smycka?)\n", tests[i].name);
            timeout++;
        } else if (WIFSIGNALED(st)) {
            printf("[   CRASH ] %s  (signal %d)\n", tests[i].name, WTERMSIG(st));
            crash++;
        } else {
            printf("[    FAIL ] %s\n", tests[i].name);
            fail++;
        }
        fflush(stdout);
    }
    if (!list_only) {
        printf("\n==== OK: %d, FAIL: %d, TIMEOUT: %d, CRASH: %d ====\n", pass, fail, timeout, crash);
        printf("(celkem %d spusteni lexeru nad ruznymi vstupy)\n", g_runs ? *g_runs : 0);
    }
    return (fail || timeout || crash) ? 1 : 0;
}
