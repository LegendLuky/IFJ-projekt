/**
 * @file test_parser.c
 *
 * Test syntakticke analyzy (parser.c + expression_parser.c).
 *
 * Lexer je tady nahrazen jednoduchym mock lexerem (get_next_token), ktery
 * z textoveho zdrojaku vyrobi pole tokenu vcetne EOL / INDENT / DEDENT.
 * Diky tomu test nepotrebuje scanner.c a jde spustit samostatne.
 *
 * Predpoklady o lexeru (uprav v lex_all(), pokud vas lexer dela jinak):
 *   - kazdy neprazdny radek konci tokenem EOL
 *   - INDENT/DEDENT se generuji na zacatku radku s jinou urovni odsazeni
 *     (tj. posloupnost je:  prikaz EOL DEDENT dalsi_prikaz)
 *   - na konci souboru se doplni DEDENTy a potom EOF
 *   - hodnota string literalu je bez uvozovek
 *
 * Build:  make test        (viz Makefile)
 * Verbose: ./test_parser -v   (vypisuje i zdroj a stderr parseru)
 *
 * AST se porovnava jako S-vyraz, napr.:
 *   (program (func add:int [a:int b:int] (block (return (+ a b)))))
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ast.h"
#include "error.h"
#include "expression_parser.h"
#include "parser.h"
#include "token.h"

/* ======================================================================
 *  MOCK LEXER
 * ====================================================================== */

static Token *toks = NULL;
static int tok_count = 0, tok_cap = 0, tok_pos = 0;

static char **owned = NULL;
static int owned_count = 0, owned_cap = 0;

static char *own(const char *s, size_t n) {
    char *p = malloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    if (owned_count == owned_cap) {
        owned_cap = owned_cap ? owned_cap * 2 : 256;
        owned = realloc(owned, sizeof(char *) * owned_cap);
    }
    owned[owned_count++] = p;
    return p;
}

static void lex_reset(void) {
    for (int i = 0; i < owned_count; i++) free(owned[i]);
    owned_count = 0;
    tok_count = 0;
    tok_pos = 0;
}

static void emit(TokenType type, char *value, int line) {
    if (tok_count == tok_cap) {
        tok_cap = tok_cap ? tok_cap * 2 : 1024;
        toks = realloc(toks, sizeof(Token) * tok_cap);
    }
    toks[tok_count].type = type;
    toks[tok_count].value = value;
    toks[tok_count].line = line;
    tok_count++;
}

static TokenType keyword_type(const char *w) {
    static const struct { const char *w; TokenType t; } kw[] = {
        {"import", TOKEN_IMPORT}, {"def", TOKEN_DEF},     {"val", TOKEN_VAL},
        {"var", TOKEN_VAR},       {"if", TOKEN_IF},       {"else", TOKEN_ELSE},
        {"then", TOKEN_THEN},     {"while", TOKEN_WHILE}, {"do", TOKEN_DO},
        {"return", TOKEN_RETURN}, {"Int", TOKEN_INT},     {"Double", TOKEN_DOUBLE},
        {"String", TOKEN_STRING}, {"Unit", TOKEN_UNIT},
    };
    for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); i++)
        if (strcmp(kw[i].w, w) == 0) return kw[i].t;
    return TOKEN_IDENTIFIER;
}

static void lex_all(const char *src) {
    lex_reset();
    int indent_stack[512];
    int sp = 0;
    indent_stack[0] = 0;
    int line = 0;
    const char *p = src;

    while (*p) {
        line++;
        const char *ls = p;
        const char *le = strchr(p, '\n');
        size_t len = le ? (size_t)(le - p) : strlen(p);
        p = le ? le + 1 : p + len;

        size_t i = 0;
        while (i < len && ls[i] == ' ') i++;
        if (i == len) continue; /* prazdny radek */

        if ((int)i > indent_stack[sp]) {
            indent_stack[++sp] = (int)i;
            emit(TOKEN_INDENT, NULL, line);
        } else {
            while ((int)i < indent_stack[sp]) {
                sp--;
                emit(TOKEN_DEDENT, NULL, line);
            }
            if ((int)i != indent_stack[sp]) emit(INDENT_ERROR, NULL, line);
        }

        while (i < len) {
            char c = ls[i];
            if (c == ' ') { i++; continue; }

            if (isalpha((unsigned char)c) || c == '_') {
                size_t s = i;
                while (i < len && (isalnum((unsigned char)ls[i]) || ls[i] == '_')) i++;
                char *w = own(ls + s, i - s);
                emit(keyword_type(w), w, line);
            } else if (isdigit((unsigned char)c)) {
                size_t s = i;
                bool dbl = false;
                while (i < len && isdigit((unsigned char)ls[i])) i++;
                if (i + 1 < len && ls[i] == '.' && isdigit((unsigned char)ls[i + 1])) {
                    dbl = true;
                    i++;
                    while (i < len && isdigit((unsigned char)ls[i])) i++;
                }
                emit(dbl ? TOKEN_DOUBLE_LITERAL : TOKEN_INT_LITERAL, own(ls + s, i - s), line);
            } else if (c == '"') {
                size_t s = ++i;
                while (i < len && ls[i] != '"') i++;
                if (i >= len) { emit(TOKEN_ERROR, NULL, line); break; }
                emit(TOKEN_STRING_LITERAL, own(ls + s, i - s), line);
                i++;
            } else if (c == '@') {
                if (strncmp(ls + i, "@main", 5) == 0 &&
                    (i + 5 == len || !isalnum((unsigned char)ls[i + 5]))) {
                    emit(TOKEN_MAIN, NULL, line);
                    i += 5;
                } else {
                    emit(TOKEN_ERROR, NULL, line);
                    i++;
                }
            } else if (i + 1 < len && c == '=' && ls[i + 1] == '=') { emit(TOKEN_EQ, NULL, line);  i += 2; }
            else if (i + 1 < len && c == '!' && ls[i + 1] == '=')    { emit(TOKEN_NEQ, NULL, line); i += 2; }
            else if (i + 1 < len && c == '<' && ls[i + 1] == '=')    { emit(TOKEN_LTE, NULL, line); i += 2; }
            else if (i + 1 < len && c == '>' && ls[i + 1] == '=')    { emit(TOKEN_GTE, NULL, line); i += 2; }
            else {
                TokenType t;
                switch (c) {
                    case '+': t = TOKEN_ADD; break;
                    case '-': t = TOKEN_SUB; break;
                    case '*': t = TOKEN_MUL; break;
                    case '/': t = TOKEN_DIV; break;
                    case '<': t = TOKEN_LT; break;
                    case '>': t = TOKEN_GT; break;
                    case '=': t = TOKEN_ASSIGN; break;
                    case '(': t = TOKEN_LBRACKET; break;
                    case ')': t = TOKEN_RBRACKET; break;
                    case ':': t = TOKEN_COLON; break;
                    case ';': t = TOKEN_SEMICOLON; break;
                    case ',': t = TOKEN_COMMA; break;
                    case '.': t = TOKEN_DOT; break;
                    default:  t = TOKEN_ERROR; break;
                }
                emit(t, NULL, line);
                i++;
            }
        }
        emit(TOKEN_EOL, NULL, line);
    }
    while (sp > 0) { sp--; emit(TOKEN_DEDENT, NULL, line); }
    emit(TOKEN_EOF, NULL, line);
}

/* Tuto funkci parser vola misto skutecneho scanneru */
Token get_next_token(void) {
    if (tok_pos < tok_count) return toks[tok_pos++];
    return toks[tok_count - 1]; /* dal vracime EOF */
}

/* ======================================================================
 *  DUMP AST -> S-vyraz
 * ====================================================================== */

typedef struct { char *buf; size_t len, cap; } SB;

static void sb_add(SB *sb, const char *s) {
    size_t n = strlen(s);
    if (sb->len + n + 1 > sb->cap) {
        sb->cap = sb->cap ? sb->cap : 256;
        while (sb->cap < sb->len + n + 1) sb->cap *= 2;
        sb->buf = realloc(sb->buf, sb->cap);
    }
    memcpy(sb->buf + sb->len, s, n + 1);
    sb->len += n;
}

static const char *tname(DataType t) {
    switch (t) {
        case TYPE_NONE: return "none";
        case TYPE_UNDEFINED: return "undef";
        case TYPE_ANY: return "any";
        case TYPE_INT: return "int";
        case TYPE_DOUBLE: return "double";
        case TYPE_STRING: return "string";
        case TYPE_UNIT: return "unit";
        case TYPE_BOOL: return "bool";
    }
    return "?type";
}

static const char *opname(AstOp op) {
    switch (op) {
        case OP_NONE: return "NONE";
        case OP_ADD: return "+";
        case OP_SUB: return "-";
        case OP_MUL: return "*";
        case OP_DIV: return "/";
        case OP_UMINUS: return "neg";
        case OP_EQ: return "==";
        case OP_NEQ: return "!=";
        case OP_LT: return "<";
        case OP_GT: return ">";
        case OP_LTE: return "<=";
        case OP_GTE: return ">=";
    }
    return "?op";
}

static void dump(SB *sb, const AstNode *n);

static void dump_opt(SB *sb, const AstNode *n) {
    if (n) dump(sb, n); else sb_add(sb, "-");
}

static void dump_seq(SB *sb, const AstNode *n) {
    for (; n; n = n->next) { sb_add(sb, " "); dump(sb, n); }
}

static void dump_func(SB *sb, const AstNode *n, const char *label) {
    sb_add(sb, "("); sb_add(sb, label); sb_add(sb, " ");
    sb_add(sb, n->value ? n->value : "?");
    sb_add(sb, ":"); sb_add(sb, tname(n->data_type));
    sb_add(sb, " [");
    for (const AstNode *p = n->left; p; p = p->next) {
        if (p != n->left) sb_add(sb, " ");
        sb_add(sb, p->value ? p->value : "?");
        sb_add(sb, ":"); sb_add(sb, tname(p->data_type));
    }
    sb_add(sb, "] ");
    dump_opt(sb, n->right);
    sb_add(sb, ")");
}

static void dump_def(SB *sb, const AstNode *n, const char *label) {
    sb_add(sb, "("); sb_add(sb, label); sb_add(sb, " ");
    sb_add(sb, n->value ? n->value : "?");
    sb_add(sb, ":"); sb_add(sb, tname(n->data_type));
    sb_add(sb, " "); dump_opt(sb, n->left); sb_add(sb, ")");
}

static void dump(SB *sb, const AstNode *n) {
    if (!n) { sb_add(sb, "NULL"); return; }
    switch (n->type) {
        case AST_PROGRAM:  sb_add(sb, "(program"); dump_seq(sb, n->left); sb_add(sb, ")"); break;
        case AST_FUNC:     dump_func(sb, n, "func"); break;
        case AST_MAIN_FUNC: dump_func(sb, n, "main"); break;
        case AST_CALL:     sb_add(sb, "(call "); sb_add(sb, n->value ? n->value : "?");
                           dump_seq(sb, n->left); sb_add(sb, ")"); break;
        case AST_PARAM:    sb_add(sb, "(param)"); break;
        case AST_BLOCK:    sb_add(sb, "(block"); dump_seq(sb, n->left); sb_add(sb, ")"); break;
        case AST_VAL_DEF:  dump_def(sb, n, "val"); break;
        case AST_VAR_DEF:  dump_def(sb, n, "var"); break;
        case AST_ASSIGN:   sb_add(sb, "(= "); sb_add(sb, n->value ? n->value : "?");
                           sb_add(sb, " "); dump_opt(sb, n->left); sb_add(sb, ")"); break;
        case AST_RETURN:   sb_add(sb, "(return");
                           if (n->left) { sb_add(sb, " "); dump(sb, n->left); }
                           sb_add(sb, ")"); break;
        case AST_EXPR_STMT: sb_add(sb, "(expr "); dump_opt(sb, n->left); sb_add(sb, ")"); break;
        case AST_INT2DOUBLE: sb_add(sb, "(i2d "); dump_opt(sb, n->left); sb_add(sb, ")"); break;
        case AST_IF:       sb_add(sb, "(if "); dump_opt(sb, n->left); sb_add(sb, " ");
                           dump_opt(sb, n->right); sb_add(sb, " "); dump_opt(sb, n->third);
                           sb_add(sb, ")"); break;
        case AST_WHILE:    sb_add(sb, "(while "); dump_opt(sb, n->left); sb_add(sb, " ");
                           dump_opt(sb, n->right); sb_add(sb, ")"); break;
        case AST_INT_LIT:
        case AST_DOUBLE_LIT:
        case AST_ID:       sb_add(sb, n->value ? n->value : "?"); break;
        case AST_STRING_LIT: sb_add(sb, "\""); sb_add(sb, n->value ? n->value : "?"); sb_add(sb, "\""); break;
        case AST_UNIT_LIT: sb_add(sb, "()"); break;
        case AST_UNARY:    sb_add(sb, "("); sb_add(sb, opname(n->op)); sb_add(sb, " ");
                           dump_opt(sb, n->left); sb_add(sb, ")"); break;
        case AST_BINARY:   sb_add(sb, "("); sb_add(sb, opname(n->op)); sb_add(sb, " ");
                           dump_opt(sb, n->left); sb_add(sb, " "); dump_opt(sb, n->right);
                           sb_add(sb, ")"); break;
        default:           sb_add(sb, "(?node)"); break;
    }
}

/* ======================================================================
 *  HARNESS
 * ====================================================================== */

#define ANY_ERR (-1)

typedef struct {
    const char *name;
    const char *src;
    int code;               /* ocekavany ErrorCode, nebo ANY_ERR */
    const char *expect;     /* ocekavany dump AST (jen pro ERR_OK), nebo NULL */
    bool soft;              /* soft = neshoda je jen varovani (nejasnost ve specifikaci) */
    int (*check)(const AstNode *ast); /* volitelna vlastni kontrola, 0 = OK */
} Case;

static int g_pass = 0, g_fail = 0, g_warn = 0;
static bool g_verbose = false;

static int run_parse(const char *src, AstNode **out) {
    lex_all(src);
    fflush(stderr);
    int saved = dup(2);
    if (!g_verbose) {
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, 2); close(dn); }
    }
    *out = NULL;
    int rc = (int)parse(out);
    fflush(stderr);
    dup2(saved, 2);
    close(saved);
    return rc;
}

static void run_case(const Case *c) {
    AstNode *ast = NULL;
    int rc = run_parse(c->src, &ast);
    char reason[512] = "";
    SB sb = {0};
    bool ok = true;

    if (c->code == ANY_ERR) {
        if (rc == ERR_OK) { ok = false; snprintf(reason, sizeof reason, "ocekavana chyba, parser vratil ERR_OK"); }
    } else if (rc != c->code) {
        ok = false;
        snprintf(reason, sizeof reason, "navratovy kod %d, ocekavan %d", rc, c->code);
    }

    if (ok && c->code == ERR_OK) {
        if (!ast) {
            ok = false;
            snprintf(reason, sizeof reason, "ERR_OK, ale AST je NULL");
        } else {
            dump(&sb, ast);
            if (c->expect && strcmp(sb.buf, c->expect) != 0) {
                ok = false;
                snprintf(reason, sizeof reason, "AST se lisi");
            } else if (c->check && c->check(ast) != 0) {
                ok = false;
                snprintf(reason, sizeof reason, "vlastni kontrola selhala");
            }
        }
    }

    if (ok) {
        g_pass++;
        if (g_verbose) printf("  ok    %s\n", c->name);
    } else {
        if (c->soft) { g_warn++; printf("  WARN  %s: %s\n", c->name, reason); }
        else         { g_fail++; printf("  FAIL  %s: %s\n", c->name, reason); }
        if (strlen(c->src) < 600) printf("        zdroj:\n%s", c->src), printf("\n");
        if (c->code == ERR_OK && c->expect) printf("        ocekavano: %s\n", c->expect);
        if (sb.buf) printf("        dostal:    %s\n", sb.buf);
    }
    free(sb.buf);
    if (ast) ast_free(ast);
}

/* ---- prime testy precedencniho parseru (bez rekurzivniho sestupu) ---- */

typedef struct {
    const char *name;
    const char *src;        /* tokeny vyrazu, za nim libovolny ukoncovac */
    int code;
    const char *expect;
    TokenType follow;       /* token, na kterem ma parse_expression skoncit */
} ExprCase;

static void run_expr_case(const ExprCase *c) {
    lex_all(c->src);
    Token cur = parse_get_next_token();
    AstNode *n = NULL;
    int rc = (int)parse_expression(&cur, &n);
    bool ok = true;
    char reason[256] = "";
    SB sb = {0};

    if (c->code == ANY_ERR ? rc == ERR_OK : rc != c->code) {
        ok = false;
        snprintf(reason, sizeof reason, "navratovy kod %d, ocekavan %d", rc, c->code);
    } else if (c->code == ERR_OK) {
        dump(&sb, n);
        if (strcmp(sb.buf, c->expect) != 0) { ok = false; snprintf(reason, sizeof reason, "AST se lisi"); }
        else if (cur.type != c->follow) {
            ok = false;
            snprintf(reason, sizeof reason, "po vyrazu zustal token %d, ocekavan %d", cur.type, c->follow);
        }
    }
    if (ok) { g_pass++; if (g_verbose) printf("  ok    %s\n", c->name); }
    else {
        g_fail++;
        printf("  FAIL  %s: %s\n        zdroj: %s\n", c->name, reason, c->src);
        if (c->code == ERR_OK) printf("        ocekavano: %s\n", c->expect);
        if (sb.buf) printf("        dostal:    %s\n", sb.buf);
    }
    free(sb.buf);
    if (n) ast_free(n);
}

/* ======================================================================
 *  SADA TESTU
 * ====================================================================== */

#define PRE "import ifj26.*\n"

/* pomocne makro pro testy vyrazu: return <vyraz> uvnitr funkce f */
#define EXPR_SRC(e) PRE "def f() =\n    return " e "\n"
#define EXP_RET(x) "(program (func f:none [] (block (return " x "))))"
#define EXPR_OK(e, x) { "vyraz: " e, EXPR_SRC(e), ERR_OK, EXP_RET(x), false, NULL }
#define EXPR_ERR(e) { "chyba: " e, EXPR_SRC(e), ERR_SYNTAX, NULL, false, NULL }

/* telo funkce f s jednim ci vice prikazy (odsazeni 4 mezery) */
#define BODY(b) PRE "def f() =\n" b
#define EXP_BODY(x) "(program (func f:none [] (block " x ")))"

static int list_len(const AstNode *n) {
    int k = 0;
    for (; n; n = n->next) k++;
    return k;
}

static int check_lines(const AstNode *ast) {
    const AstNode *m = ast->left;
    if (!m || m->line != 3) return 1;
    const AstNode *blk = m->right;
    if (!blk || !blk->left) return 2;
    if (blk->left->line != 5) return 3;
    if (!blk->left->next || blk->left->next->line != 6) return 4;
    return 0;
}

static int check_500_funcs(const AstNode *ast) { return list_len(ast->left) == 500 ? 0 : 1; }
static int check_2000_stmts(const AstNode *ast) {
    return list_len(ast->left->right->left) == 2001 ? 0 : 1;
}
static int check_call_1000_args(const AstNode *ast) {
    const AstNode *st = ast->left->right->left;
    if (!st || st->type != AST_CALL) return 1;
    return list_len(st->left) == 1000 ? 0 : 1;
}

static const Case static_cases[] = {
    /* ---------- A: struktura programu ---------- */
    { "minimalni @main", PRE "@main\ndef main() =\n    return\n", ERR_OK,
      "(program (main main:none [] (block (return))))", false, NULL },
    { "funkce s parametry a navratovym typem",
      PRE "def add(a: Int, b: Int): Int =\n    return a + b\n", ERR_OK,
      "(program (func add:int [a:int b:int] (block (return (+ a b)))))", false, NULL },
    { "koncova carka v parametrech",
      PRE "def f(a: Int,): Int =\n    return a\n", ERR_OK,
      "(program (func f:int [a:int] (block (return a))))", false, NULL },
    { "vsechny datove typy",
      PRE "def f(a: Int, b: Double, c: String, d: Unit): Unit =\n    return\n", ERR_OK,
      "(program (func f:unit [a:int b:double c:string d:unit] (block (return))))", false, NULL },
    { "vice funkci + @main",
      PRE "def add(a: Int, b: Int): Int =\n    return a + b\n\n@main\ndef main() =\n    val r = add(1, 2)\n    return\n",
      ERR_OK,
      "(program (func add:int [a:int b:int] (block (return (+ a b)))) "
      "(main main:none [] (block (val r:none (call add 1 2)) (return))))", false, NULL },
    { "@main uprostred souboru",
      PRE "def a() =\n    return\n@main\ndef main() =\n    return\ndef b() =\n    return\n", ERR_OK,
      "(program (func a:none [] (block (return))) (main main:none [] (block (return))) "
      "(func b:none [] (block (return))))", false, NULL },
    { "cisla radku v AST",
      PRE "\n@main\ndef main() =\n    val x = 1\n    return\n", ERR_OK, NULL, false, check_lines },
    { "jednoradkove telo funkce (zabali se do AST_BLOCK)",
      PRE "def f(): Int = 5\ndef g(a: Int): Int = a + 1\n@main\ndef main() = foo()\n",
      ERR_OK,
      "(program (func f:int [] (block (expr 5))) (func g:int [a:int] (block (expr (+ a 1)))) "
      "(main main:none [] (block (call foo))))", false, NULL },
    { "@main i def na jednom radku",
      PRE "@main def main(): Unit =\n    return\n", ERR_OK,
      "(program (main main:unit [] (block (return))))", false, NULL },
    { "priklad ze specifikace (faktorial)",
      PRE "\ndef factorial(n: Int): Int =\n  var result = 1\n  var i: Int = n\n  while i > 1 do\n"
          "    result = result * i\n    i = i - 1\n  result\n\n@main def runFoo(): Unit =\n"
          "  val n = readInt()\n  val result = factorial(n)\n  print(result)\n  print(\"\\n\")\n",
      ERR_OK,
      "(program (func factorial:int [n:int] (block (var result:none 1) (var i:int n) "
      "(while (> i 1) (block (= result (* result i)) (= i (- i 1)))) (expr result))) "
      "(main runFoo:unit [] (block (val n:none (call readInt)) (val result:none (call factorial n)) "
      "(call print result) (call print \"\\n\"))))", false, NULL },
    { "prolog musi byt presne ifj26",
      "import ifj.*\ndef f() =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "blok tvoreny jen () (napr. else vetev)",
      PRE "def f(x: Int) =\n    if x < 5 then\n        print(\"a\")\n    else\n        ()\n", ERR_OK,
      "(program (func f:none [x:int] (block (if (< x 5) (block (call print \"a\")) (block (expr ()))))))", false, NULL },
    { "samostatny vyraz zacinajici unarnim minusem",
      BODY("    -x\n    return\n"), ERR_OK, EXP_BODY("(expr (neg x)) (return)"), false, NULL },

    /* ---------- B: prikazy ---------- */
    { "val / var / typy / literaly",
      BODY("    val a = 1\n    var b: Int = 2\n    val s: String = \"hi\"\n    val d = 3.14\n    return\n"),
      ERR_OK, EXP_BODY("(val a:none 1) (var b:int 2) (val s:string \"hi\") (val d:none 3.14) (return)"), false, NULL },
    { "prirazeni",
      BODY("    var x = 1\n    x = x + 1\n    return x\n"), ERR_OK,
      EXP_BODY("(var x:none 1) (= x (+ x 1)) (return x)"), false, NULL },
    { "samostatny vyraz zacinajici identifikatorem",
      BODY("    x + 1\n    return\n"), ERR_OK, EXP_BODY("(expr (+ x 1)) (return)"), false, NULL },
    { "samostatny vyraz zacinajici literalem / zavorkou",
      BODY("    42\n    (1 + 2) * 3\n    return\n"), ERR_OK,
      EXP_BODY("(expr 42) (expr (* (+ 1 2) 3)) (return)"), false, NULL },
    { "strednik jako oddelovac",
      BODY("    val a = 1; val b = 2\n    return a\n"), ERR_OK,
      EXP_BODY("(val a:none 1) (val b:none 2) (return a)"), false, NULL },
    { "[SPEC?] strednik na konci radku",
      BODY("    val a = 1;\n    return a\n"), ERR_OK,
      EXP_BODY("(val a:none 1) (return a)"), true, NULL },
    { "dva prikazy na radku bez stredniku musi byt chyba",
      BODY("    val a = 1 val b = 2\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "dve volani na radku bez stredniku musi byt chyba",
      BODY("    foo() foo()\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "return bez vyrazu / s vyrazem",
      BODY("    return 1 + 2\n"), ERR_OK, EXP_BODY("(return (+ 1 2))"), false, NULL },

    { "if / else",
      PRE "def f(a: Int): Int =\n    if a > 0 then\n        return 1\n    else\n        return 2\n", ERR_OK,
      "(program (func f:int [a:int] (block (if (> a 0) (block (return 1)) (block (return 2))))))", false, NULL },
    { "prikaz za if/else",
      PRE "def f(a: Int): Int =\n    if a > 0 then\n        return 1\n    else\n        return 2\n    return 3\n", ERR_OK,
      "(program (func f:int [a:int] (block (if (> a 0) (block (return 1)) (block (return 2))) (return 3))))", false, NULL },
    { "prikaz pred if",
      PRE "def f(a: Int): Int =\n    val b = a\n    if b == 1 then\n        return 1\n    else\n        return 2\n", ERR_OK,
      "(program (func f:int [a:int] (block (val b:none a) (if (== b 1) (block (return 1)) (block (return 2))))))", false, NULL },
    { "if v if (then)",
      PRE "def f(a: Int): Int =\n    if a > 0 then\n        if a > 5 then\n            return 2\n        else\n            return 1\n    else\n        return 0\n", ERR_OK,
      "(program (func f:int [a:int] (block (if (> a 0) (block (if (> a 5) (block (return 2)) (block (return 1)))) (block (return 0))))))", false, NULL },
    { "if v if (else)",
      PRE "def f(a: Int): Int =\n    if a > 0 then\n        return 1\n    else\n        if a < 0 then\n            return 2\n        else\n            return 3\n", ERR_OK,
      "(program (func f:int [a:int] (block (if (> a 0) (block (return 1)) (block (if (< a 0) (block (return 2)) (block (return 3))))))))", false, NULL },
    { "while",
      BODY("    var i = 0\n    while i < 10 do\n        i = i + 1\n    return i\n"), ERR_OK,
      EXP_BODY("(var i:none 0) (while (< i 10) (block (= i (+ i 1)))) (return i)"), false, NULL },
    { "while ve while",
      BODY("    while a < 1 do\n        while b < 2 do\n            b = b + 1\n        a = a + 1\n    return\n"), ERR_OK,
      EXP_BODY("(while (< a 1) (block (while (< b 2) (block (= b (+ b 1)))) (= a (+ a 1)))) (return)"), false, NULL },
    { "if uvnitr while uvnitr @main",
      PRE "@main\ndef main() =\n    var i: Int = 0\n    while i < 3 do\n        if i == 1 then\n            i = i + 2\n        else\n            i = i + 1\n    return\n",
      ERR_OK,
      "(program (main main:none [] (block (var i:int 0) (while (< i 3) (block (if (== i 1) "
      "(block (= i (+ i 2))) (block (= i (+ i 1)))))) (return))))", false, NULL },
    { "while v if",
      PRE "def f() =\n    if a then\n        while b do\n            b = c\n    else\n        return\n", ERR_OK,
      "(program (func f:none [] (block (if a (block (while b (block (= b c)))) (block (return))))))", false, NULL },
    { "prikaz za vnorenymi bloky (dvojity DEDENT)",
      BODY("    while a do\n        while b do\n            b = 1\n    return\n"), ERR_OK,
      EXP_BODY("(while a (block (while b (block (= b 1))))) (return)"), false, NULL },

    /* ---------- C: volani funkci ---------- */
    { "volani funkce jako prikaz",
      BODY("    foo()\n    foo(1)\n    foo(1, 2 + 3, x)\n    return\n"), ERR_OK,
      EXP_BODY("(call foo) (call foo 1) (call foo 1 (+ 2 3) x) (return)"), false, NULL },
    { "koncova carka v argumentech",
      BODY("    foo(1, 2,)\n    return\n"), ERR_OK, EXP_BODY("(call foo 1 2) (return)"), false, NULL },
    { "volani ve val / prirazeni / return",
      BODY("    val r = foo(1)\n    var q = 0\n    q = foo(q, 2)\n    return foo(q)\n"), ERR_OK,
      EXP_BODY("(val r:none (call foo 1)) (var q:none 0) (= q (call foo q 2)) (return (call foo q))"), false, NULL },
    { "unarni minus v argumentech",
      BODY("    foo(-1, -x)\n    return\n"), ERR_OK,
      EXP_BODY("(call foo (neg 1) (neg x)) (return)"), false, NULL },
    { "argumenty se zavorkami a unit",
      BODY("    foo((1 + 2) * 3, ())\n    return\n"), ERR_OK,
      EXP_BODY("(call foo (* (+ 1 2) 3) ()) (return)"), false, NULL },
    /* volani uvnitr vyrazu je az rozsireni FUNEXP, v zakladnim zadani je to chyba (kap. 2.3 a 3) */
    { "[bez FUNEXP] volani funkce uvnitr vyrazu je chyba",
      BODY("    val x = foo(1) + 2\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "[bez FUNEXP] vnorene volani funkce je chyba",
      BODY("    foo(bar(1))\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "[bez FUNEXP] volani funkce v podmince if je chyba",
      BODY("    if foo(1) > 2 then\n        return 1\n    else\n        return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "uzaviraci zavorka navic za volanim",
      BODY("    foo(1))\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "chybejici ')' ve volani",
      BODY("    foo(1, 2\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "volani s prazdnym argumentem uprostred",
      BODY("    foo(1,,2)\n    return\n"), ERR_SYNTAX, NULL, false, NULL },

    /* ---------- D: vyrazy (precedence, asociativita) ---------- */
    EXPR_OK("1 + 2 * 3", "(+ 1 (* 2 3))"),
    EXPR_OK("1 * 2 + 3", "(+ (* 1 2) 3)"),
    EXPR_OK("1 - 2 - 3", "(- (- 1 2) 3)"),
    EXPR_OK("8 / 4 / 2", "(/ (/ 8 4) 2)"),
    EXPR_OK("1 + 2 + 3 + 4", "(+ (+ (+ 1 2) 3) 4)"),
    EXPR_OK("(1 + 2) * 3", "(* (+ 1 2) 3)"),
    EXPR_OK("1 * (2 + 3)", "(* 1 (+ 2 3))"),
    EXPR_OK("((1))", "1"),
    EXPR_OK("((a + b)) * c", "(* (+ a b) c)"),
    EXPR_OK("a + b * c - d / e", "(- (+ a (* b c)) (/ d e))"),
    EXPR_OK("a / b * c", "(* (/ a b) c)"),
    EXPR_OK("1 - (2 - 3)", "(- 1 (- 2 3))"),
    EXPR_OK("a < b", "(< a b)"),
    EXPR_OK("a > b", "(> a b)"),
    EXPR_OK("a <= b", "(<= a b)"),
    EXPR_OK("a >= b", "(>= a b)"),
    EXPR_OK("a == b", "(== a b)"),
    EXPR_OK("a != b", "(!= a b)"),
    EXPR_OK("a + 1 < b * 2", "(< (+ a 1) (* b 2))"),
    EXPR_OK("(a < b) == (c < d)", "(== (< a b) (< c d))"),
    EXPR_OK("1.5 * 2", "(* 1.5 2)"),
    EXPR_OK("\"abc\" == \"abd\"", "(== \"abc\" \"abd\")"),
    EXPR_OK("()", "()"),
    EXPR_OK("(())", "()"),
    EXPR_OK("x", "x"),
    EXPR_ERR("a < b < c"),
    EXPR_ERR("a == b == c"),
    /* podle specifikace ma == a != nizsi prioritu nez < <= > >= */
    EXPR_OK("a < b == c", "(== (< a b) c)"),
    EXPR_OK("a == b < c", "(== a (< b c))"),
    EXPR_OK("a + 1 != b * 2 < c", "(!= (+ a 1) (< (* b 2) c))"),
    EXPR_ERR("a != b == c"),
    EXPR_ERR("a == b < c == d"),

    /* unarni minus */
    EXPR_OK("-a", "(neg a)"),
    EXPR_OK("-a * b", "(* (neg a) b)"),
    EXPR_OK("a * -b", "(* a (neg b))"),
    EXPR_OK("a - -b", "(- a (neg b))"),
    EXPR_OK("--a", "(neg (neg a))"),
    EXPR_OK("a - - - b", "(- a (neg (neg b)))"),
    EXPR_OK("-(a + b)", "(neg (+ a b))"),
    EXPR_OK("- a - b", "(- (neg a) b)"),
    EXPR_OK("a-b", "(- a b)"),
    EXPR_OK("(a) - b", "(- a b)"),
    EXPR_OK("a - (-b)", "(- a (neg b))"),
    EXPR_OK("a * (-b)", "(* a (neg b))"),
    EXPR_OK("-1 + -2", "(+ (neg 1) (neg 2))"),
    EXPR_OK("-a < -b", "(< (neg a) (neg b))"),
    EXPR_OK("-a / -b", "(/ (neg a) (neg b))"),
    EXPR_OK("2 * -3 + 4", "(+ (* 2 (neg 3)) 4)"),

    /* syntakticke chyby ve vyrazech */
    EXPR_ERR("1 +"),
    EXPR_ERR("* 2"),
    EXPR_ERR("1 + * 2"),
    EXPR_ERR("1 2"),
    EXPR_ERR("a b"),
    EXPR_ERR("(1"),
    EXPR_ERR("1)"),
    EXPR_ERR("(1)(2)"),
    EXPR_ERR("1 (2)"),
    EXPR_ERR("-"),
    EXPR_ERR("a +* b"),
    EXPR_ERR("1 / / 2"),
    /* TYTO CTYRI jsou dulezite: redukce nekontroluje tvar pravidla */
    EXPR_ERR("(1 + )"),
    EXPR_ERR("(1 +"),
    EXPR_ERR("(+ 1)"),
    EXPR_ERR("1 + (2 *)"),
    EXPR_ERR("(* 2) + 1"),
    EXPR_ERR("a * (b +"),

    /* ---------- E: chyby na urovni programu ---------- */
    { "prazdny soubor", "", ERR_SYNTAX, NULL, false, NULL },
    { "chybi import", "def f() =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "import bez .*", "import ifj\ndef f() =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "import bez identifikatoru", "import .*\ndef f() =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "pouze import", PRE, ERR_SYNTAX, NULL, false, NULL },
    { "@main bez def", PRE "@main\n", ERR_SYNTAX, NULL, false, NULL },
    { "chybi jmeno funkce", PRE "def () =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "chybi '(' u funkce", PRE "def f =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "chybi ')' u funkce", PRE "def f( =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "chybi '=' u funkce", PRE "def f()\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "parametr bez typu", PRE "def f(a) =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "parametry bez carky", PRE "def f(a: Int b: Int) =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "pouze carka v parametrech", PRE "def f(,) =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "chybi navratovy typ za ':'", PRE "def f(): =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "neznamy navratovy typ", PRE "def f(): Foo =\n    return\n", ERR_SYNTAX, NULL, false, NULL },
    { "telo funkce bez odsazeni", PRE "def f() =\nreturn\n", ERR_SYNTAX, NULL, false, NULL },
    { "funkce bez tela", PRE "def f() =\n", ERR_SYNTAX, NULL, false, NULL },
    { "prikaz mimo funkci", PRE "def f() =\n    return\nval x = 1\n", ERR_SYNTAX, NULL, false, NULL },
    { "')' za poslednim prikazem v souboru", PRE "def f() =\n    return\n)\n", ERR_SYNTAX, NULL, false, NULL },

    /* ---------- F: chyby v prikazech ---------- */
    { "val bez inicializace", BODY("    val x\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "val bez vyrazu", BODY("    val x =\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "val bez jmena", BODY("    val = 1\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "val s prazdnym typem", BODY("    val x: = 1\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "val s neznamym typem", BODY("    val x: Foo = 1\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "prirazeni bez vyrazu", BODY("    x =\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "return +", BODY("    return +\n"), ERR_SYNTAX, NULL, false, NULL },
    { "if bez then", BODY("    if a\n        return 1\n    else\n        return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "if bez podminky", BODY("    if then\n        return 1\n    else\n        return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "if bez else", BODY("    if a then\n        return 1\n    return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "if bez EOL za then", BODY("    if a then return 1\n"), ERR_SYNTAX, NULL, false, NULL },
    { "else bez EOL", BODY("    if a then\n        return 1\n    else return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "then-vetev bez odsazeni", BODY("    if a then\n    return 1\n    else\n        return 2\n"), ERR_SYNTAX, NULL, false, NULL },
    { "while bez do", BODY("    while a < 1\n        a = 1\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "while bez tela", BODY("    while a do\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "while bez podminky", BODY("    while do\n        a = 1\n    return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "else bez if", BODY("    else\n        return\n"), ERR_SYNTAX, NULL, false, NULL },
    { "def uvnitr bloku", BODY("    def g() =\n        return\n    return\n"), ERR_SYNTAX, NULL, false, NULL },

    /* ---------- G: chyby z lexeru ---------- */
    { "neznamy znak -> lexikalni chyba", BODY("    val x = 1 $\n    return\n"), ERR_LEXICAL, NULL, false, NULL },
    { "neuzavreny retezec -> lexikalni chyba", BODY("    val x = \"abc\n    return\n"), ERR_LEXICAL, NULL, false, NULL },
    { "chybny @token -> lexikalni chyba", PRE "@mian\ndef f() =\n    return\n", ERR_LEXICAL, NULL, false, NULL },
    { "nekonzistentni odsazeni", PRE "def f() =\n        return 1\n    return 2\n", ERR_SYNTAX, NULL, false, NULL },
};

static const ExprCase expr_cases[] = {
    { "primo: skonci na carce",       "1 + 2 , 3",   ERR_OK, "(+ 1 2)",   TOKEN_COMMA },
    { "primo: skonci na ')'",          "a * b )",     ERR_OK, "(* a b)",   TOKEN_RBRACKET },
    { "primo: zavorky pak ')'",        "(a + b) )",   ERR_OK, "(+ a b)",   TOKEN_RBRACKET },
    { "primo: skonci na EOL",          "x",           ERR_OK, "x",         TOKEN_EOL },
    { "primo: skonci na then",         "x < 1 then",  ERR_OK, "(< x 1)",   TOKEN_THEN },
    { "primo: skonci na do",           "x < 1 do",    ERR_OK, "(< x 1)",   TOKEN_DO },
    { "primo: skonci na ';'",          "a + b ; c",   ERR_OK, "(+ a b)",   TOKEN_SEMICOLON },
    { "primo: unit",                   "( ) ,",       ERR_OK, "()",        TOKEN_COMMA },
    { "primo: jen ')' = chyba",        ")",           ANY_ERR, NULL,       0 },
    { "primo: jen carka = chyba",      ",",           ANY_ERR, NULL,       0 },
    { "primo: prazdny vyraz = chyba",  "",            ANY_ERR, NULL,       0 },
    { "primo: '1 2' = chyba",          "1 2",         ANY_ERR, NULL,       0 },
};

/* ---------- generovane (zatezove) testy ---------- */

static char *repeat_str(const char *s, int n) {
    size_t l = strlen(s);
    char *r = malloc(l * n + 1);
    for (int i = 0; i < n; i++) memcpy(r + i * l, s, l);
    r[l * n] = '\0';
    return r;
}

static char *cat3(const char *a, const char *b, const char *c) {
    size_t n = strlen(a) + strlen(b) + strlen(c) + 1;
    char *r = malloc(n);
    snprintf(r, n, "%s%s%s", a, b, c);
    return r;
}

static void run_stress(void) {
    char *o, *c, *mid, *src;
    Case cs;

    /* 150 vnorenych zavorek - musi projit (zasobnik MAX_STACK = 200) */
    o = repeat_str("(", 150); c = repeat_str(")", 150);
    mid = cat3(o, "1", c);
    src = cat3(PRE "def f() =\n    return ", mid, "\n");
    cs = (Case){ "stress: 150 vnorenych zavorek", src, ERR_OK, EXP_RET("1"), false, NULL };
    run_case(&cs);
    free(o); free(c); free(mid); free(src);

    /* 1000 vnorenych zavorek - nesmi spadnout (chyba je OK) */
    o = repeat_str("(", 1000); c = repeat_str(")", 1000);
    mid = cat3(o, "1", c);
    src = cat3(PRE "def f() =\n    return ", mid, "\n");
    cs = (Case){ "stress: 1000 zavorek (preteceni zasobniku, nesmi crashnout)", src, ANY_ERR, NULL, false, NULL };
    run_case(&cs);
    free(o); free(c); free(mid); free(src);

    /* prave zanorene: 1-(1-(1-(...))) hloubka 100 -> zasobnik ~ 3 polozky na uroven */
    o = repeat_str("1-(", 100); c = repeat_str(")", 100);
    mid = cat3(o, "1", c);
    src = cat3(PRE "def f() =\n    return ", mid, "\n");
    cs = (Case){ "[LIMIT] prave zanoreni 1-(1-(... hloubka 100", src, ERR_OK, NULL, true, NULL };
    run_case(&cs);
    free(o); free(c); free(mid); free(src);

    /* 2000 clenu 1+1+1+... (leva asociativita, zasobnik zustava maly) */
    mid = repeat_str("+1", 2000);
    char *e = cat3("1", mid, "");
    src = cat3(PRE "def f() =\n    return ", e, "\n");
    cs = (Case){ "stress: vyraz o 2001 operandech", src, ERR_OK, NULL, false, NULL };
    run_case(&cs);
    free(mid); free(e); free(src);

    /* 2000 prikazu v bloku */
    mid = repeat_str("    val a = 1\n", 2000);
    src = cat3(PRE "def f() =\n", mid, "    return\n");
    cs = (Case){ "stress: 2000 prikazu v bloku", src, ERR_OK, NULL, false, check_2000_stmts };
    run_case(&cs);
    free(mid); free(src);

    /* 500 funkci */
    mid = repeat_str("def f() =\n    return\n", 500);
    src = cat3(PRE, mid, "");
    cs = (Case){ "stress: 500 funkci", src, ERR_OK, NULL, false, check_500_funcs };
    run_case(&cs);
    free(mid); free(src);

    /* volani s 1000 argumenty */
    mid = repeat_str("1,", 999);
    src = cat3(PRE "def f() =\n    foo(", mid, "1)\n    return\n");
    cs = (Case){ "stress: volani s 1000 argumenty", src, ERR_OK, NULL, false, check_call_1000_args };
    run_case(&cs);
    free(mid); free(src);

    /* 100 vnorenych while (odsazeni 4 mezery na uroven, lexer stack 512) */
    {
        size_t cap = 200000;
        char *buf = malloc(cap);
        size_t len = snprintf(buf, cap, PRE "def f() =\n");
        for (int d = 0; d < 100; d++) {
            for (int k = 0; k < (d + 1) * 4; k++) buf[len++] = ' ';
            len += snprintf(buf + len, cap - len, "while a do\n");
        }
        for (int k = 0; k < 101 * 4; k++) buf[len++] = ' ';
        len += snprintf(buf + len, cap - len, "a = 1\n");
        for (int k = 0; k < 4; k++) buf[len++] = ' ';
        snprintf(buf + len, cap - len, "return\n");
        cs = (Case){ "stress: 100 vnorenych while", buf, ERR_OK, NULL, false, NULL };
        run_case(&cs);
        free(buf);
    }

    /* opakovane spusteni parse() - stav parseru se musi resetovat */
    for (int i = 0; i < 50; i++) {
        AstNode *a = NULL;
        int rc = run_parse(PRE "def f() =\n    foo(1)\n    return\n", &a);
        if (rc != ERR_OK || !a) { g_fail++; printf("  FAIL  opakovane parse() #%d selhalo (rc=%d)\n", i, rc); break; }
        ast_free(a);
        a = NULL;
        rc = run_parse(PRE "def f() =\n    foo(1\n", &a);  /* chyba uprostred volani (po peeku) */
        if (rc == ERR_OK) { g_fail++; printf("  FAIL  opakovane parse() #%d: chyba nebyla nalezena\n", i); break; }
        if (i == 49) g_pass++;
    }
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "-v") == 0) g_verbose = true;

    printf("== prime testy parse_expression ==\n");
    for (size_t i = 0; i < sizeof(expr_cases) / sizeof(expr_cases[0]); i++)
        run_expr_case(&expr_cases[i]);

    printf("== testy celeho parseru ==\n");
    for (size_t i = 0; i < sizeof(static_cases) / sizeof(static_cases[0]); i++)
        run_case(&static_cases[i]);

    printf("== zatezove testy ==\n");
    run_stress();

    lex_reset();
    free(toks);
    free(owned);

    printf("\nVysledek: %d OK, %d FAIL, %d WARN (soft = nejasna specifikace)\n", g_pass, g_fail, g_warn);
    return g_fail ? 1 : 0;
}
