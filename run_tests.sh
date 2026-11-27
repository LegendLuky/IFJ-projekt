#Tyto testy jsou 100% AI generated, zde jsou dva prompty, které tomuto předcházely, než se skript dostal do své finální formy.

#PROMPT 1:
#Zdravím, udělej hodně komplexních E2E testů celého tohoto překladače i s návodem jak je spustit, 
#testuj mnoho případů i hodne edge cases a dej si na tom opravdu hodně záležet. Testuj verzi bež ŽÁDNÝCH rozšíření, 
#pouze absolutně základní, takže rozšíření ignoruj. Musí to být spustitelné na WSL. Udělej to velmi snadno spustitelné. 
#Musí to vyjít na jeden zadarmo limit tokenů. Takže ať to zvládneš za tento jeden prompt s basic plánem claude. 
#Výstup (chybový kód) 0 považujeme interně za ERR_OK, tedy vše proběhlo v pořádku.

#PROMPT 2:
#Doplň tyto testy o testování rozšíření FUNEXP, stávající testy které jsou v nesouladu s rozšířením FUNEXP odstraň nebo pozměň, 
#aby ho podporovaly, a doplň dodatečné testy, které ho budou testovat. Krom toho tak testy kompletně zachovej.

#!/usr/bin/env bash
# =============================================================================
# IFJ26 -> IFJcode26  E2E testy (základní zadání + rozšíření FUNEXP)
#
# Použití:   ./run_tests.sh [filtr]          (filtr = podřetězec názvu testu)
# Proměnné:  COMPILER=cesta  IC26INT=cesta  TIMEOUT=10  VERBOSE=1  KEEP=1
#
# Překladač čte IFJ26 ze stdin a IFJcode26 píše na stdout (standardní zadání).
# Test = zdroják + očekávaný návratový kód překladače (0 = ERR_OK)
#        + (u kódu 0) vstup, očekávaný výstup a návratový kód ic26int.
# Prefixy: lex_ syn_ sem3_ sem4_ sem5_ sem6_ sem7_ ok_ io_ rt_ stress_ ovf_ funexp_ ...
# Testy rozšíření FUNEXP mají prefix "funexp_" (příp. stress_funexp_, ovf_funexp_):
#   ./run_tests.sh funexp
# Testy označené "ovf_" ověřují přetečení Int jako ve Scale (32 bit).
# =============================================================================
FILTER="${1:-}"; TIMEOUT="${TIMEOUT:-10}"; WORK="${WORK:-$PWD/test_out}"
if [[ -t 1 ]]; then R=$'\e[31m'; G=$'\e[32m'; Y=$'\e[33m'; N=$'\e[0m'; else R=; G=; Y=; N=; fi

find_exe() { local c p; for c in "$@"; do [[ -z $c ]] && continue
  p=$(command -v "$c" 2>/dev/null) && [[ -x $p ]] && { realpath "$p"; return 0; }; done; return 1; }
COMPILER=$(find_exe "$COMPILER" ./ifj26 ./ifj26_compiler ./compiler ./build/ifj26 ./bin/ifj26 ./out/ifj26)
IC26INT=$(find_exe "$IC26INT" ic26int ./ic26int ../ic26int ./tests/ic26int ~/ic26int)
[[ -x $COMPILER ]] || { echo "${R}Nenalezen překladač.${N} Spusť: COMPILER=./cesta/k/prekladaci ./run_tests.sh"; exit 99; }
[[ -x $IC26INT ]]  || { echo "${R}Nenalezen ic26int.${N} Spusť: IC26INT=./cesta/k/ic26int ./run_tests.sh"; exit 99; }
echo "překladač: $COMPILER"; echo "interpret: $IC26INT"

PASS=0; FAIL=0; FAILED=(); rm -rf "$WORK"; mkdir -p "$WORK"

# _run NAME CRC [EXPECTED_STDOUT|__ANY__] [STDIN] [INTERP_RC]   (zdroják na stdin)
_run() {
  local name=$1 crc=${2:-0} want=${3-} inp=${4-} irc=${5:-0} src full why="" rc ir
  src=$(cat)
  [[ -n $FILTER && $name != *"$FILTER"* ]] && return
  local d="$WORK/$name"; mkdir -p "$d"
  src=$(sed $'s/^~~/\t/' <<<"$src")            # "~~" na začátku řádku = TAB
  case $MODE in
    t) full=$(printf 'import ifj26.*\n\n%s' "$src");;
    m) full=$(printf 'import ifj26.*\n\n@main def main(): Unit =\n%s' "$(sed 's/^/  /' <<<"$src")");;
    *) full=$src;;
  esac
  if [[ -n $NONL ]]; then printf '%s' "$full" >"$d/src.ifj"; else printf '%s\n' "$full" >"$d/src.ifj"; fi

  timeout "$TIMEOUT" "$COMPILER" <"$d/src.ifj" >"$d/out.code" 2>"$d/compiler.err"; rc=$?
  if [[ $rc -ne $crc ]]; then
    why="překladač vrátil $rc, čekáno $crc"; [[ $rc -eq 124 ]] && why="TIMEOUT překladače"
  elif [[ $crc -eq 0 ]]; then
    if [[ $(head -n1 "$d/out.code" | tr -d '\r') != ".IFJcode26" ]]; then why="výstup nezačíná řádkem .IFJcode26"
    else
      printf '%s' "$inp" >"$d/in.txt"
      timeout "$TIMEOUT" "$IC26INT" "$d/out.code" <"$d/in.txt" >"$d/actual.txt" 2>"$d/interp.err"; ir=$?
      if [[ $ir -ne $irc ]]; then why="interpret vrátil $ir, čekáno $irc"; [[ $ir -eq 124 ]] && why="TIMEOUT interpretu"
      elif [[ $irc -eq 0 && $want != "__ANY__" ]]; then
        printf '%s' "$want" >"$d/expected.txt"
        cmp -s "$d/expected.txt" "$d/actual.txt" || why="špatný výstup"
      fi
    fi
  fi
  if [[ -z $why ]]; then PASS=$((PASS+1)); if [[ -n $VERBOSE ]]; then echo "${G}PASS${N} $name"; else printf '.'; fi
  else
    FAIL=$((FAIL+1)); FAILED+=("$name"); echo; echo "${R}FAIL${N} $name: $why"
    if [[ $why == "špatný výstup" ]]; then
      echo "   čekáno: $(head -c 300 "$d/expected.txt" | cat -A)"; echo "   dostal: $(head -c 300 "$d/actual.txt" | cat -A)"; fi
    echo "   zdroj : $d/src.ifj"
  fi
}
t()  { MODE=t _run "$@"; }   # přidá prolog "import ifj26.*"
tm() { MODE=m _run "$@"; }   # přidá prolog + "@main def main(): Unit =" a odsadí tělo
tw() { MODE=w _run "$@"; }   # zdroják doslova
many() { local code=$1 pre=$2 n=0 s; shift 2; for s in "$@"; do tm "${pre}_$((++n))" "$code" <<<"$s"; done; }
wm() { printf '%s\n\n@main def main(): Unit = ()\n' "$1"; }   # snippet + prázdný main

# ============================ LEXIKÁLNÍ (1) ==================================
tw lex_tab_indent 1 <<'EOF'
import ifj26.*
@main def main(): Unit =
~~print("x")
EOF
many 1 lex_err \
  'val x = 5 # 3' \
  'print("abc)' \
  'val s = "a\qb"' \
  'val s = "\x41"' \
  $'/* never closed\nprint("x")' \
  '/* a /* b */ c' \
  'val x = 007' \
  $'val s = "abc\ndef"'

tw lex_comments 0 $'ok\n' <<'EOF'
// leading comment
/* block /* nested */ still comment */
import ifj26.*   // prolog

/* multi
   line
*/
@main def main(): Unit =   // main
  val x /* inline */ = 5 /* another */ + 1
  // comment-only line inside block
      // weird indented comment line
  print("ok\n") // trailing
  /* block comment line */
// comment at col 0 inside function
EOF
tm lex_comment_chars_in_string 0 'a//b/*c*/d# e' <<'EOF'
print("a//b/*c*/d# e")
EOF
tm lex_numbers 0 $'1000000\n1.50 0.50 2000.00 0.25 1.50 300.00 100.00 0' <<'EOF'
val a = 1_000_000
print(a)
print("\n")
val s1 = toStr(1.5)
val s2 = toStr(.5)
val s3 = toStr(2e3)
val s4 = toStr(2.5E-1)
val s5 = toStr(1.5D)
val s6 = toStr(3e+2)
val s7 = toStr(1E2)
val z = 0
print(s1); print(" "); print(s2); print(" "); print(s3); print(" "); print(s4); print(" ")
print(s5); print(" "); print(s6); print(" "); print(s7); print(" "); print(z)
EOF
tm lex_string_escapes 0 $'a\tb\\c"d\n\r' <<'EOF'
print("a\tb\\c\"d\n\r")
EOF
t lex_multiline_string 0 $'A\nhoj s\\nvete\n' <<'EOF'
@main def main(): Unit =
  val x = """A
hoj s\nvete
"""
  print(x)
EOF
tm lex_multiline_single_line 0 $'say "hi" ok|a\\qb' <<'EOF'
print("""say "hi" ok""")
print("|")
print("""a\qb""")
EOF
tm lex_identifiers 0 28 <<'EOF'
val _x = 1
val a_b1 = 2
val X = 3
val x = 4
val valx = 5
val iff = 6
val doIt = 7
val s = _x + a_b1 + X + x + valx + iff + doIt
print(s)
EOF
tm lex_case_sensitive 0 '12' <<'EOF'
val abc = 1
val ABC = 2
print(abc)
print(ABC)
EOF

# ============================ SYNTAKTICKÉ (2) ================================
tw syn_no_prolog 2 <<'EOF'
@main def main(): Unit = ()
EOF
tw syn_empty_file 2 <<'EOF'
EOF
tw syn_double_prolog 2 <<'EOF'
import ifj26.*
import ifj26.*
@main def main(): Unit = ()
EOF
tw syn_wrong_prolog_version 2 <<'EOF'
import ifj27.*
@main def main(): Unit = ()
EOF
tw syn_wrong_prolog_underscore 2 <<'EOF'
import ifj26.x
@main def main(): Unit = ()
EOF
tw syn_code_before_prolog 2 <<'EOF'
def f(): Unit = ()
import ifj26.*
@main def main(): Unit = ()
EOF
t syn_toplevel_statement 2 <<'EOF'
val x = 1

@main def main(): Unit = ()
EOF
t syn_def_no_equals 2 <<'EOF'
def f(): Int 5

@main def main(): Unit = ()
EOF
t syn_def_no_parens 2 <<'EOF'
def f: Int = 5

@main def main(): Unit = ()
EOF
t syn_def_trailing_comma_same_line 2 <<'EOF'
def f(a: Int,): Int = a

@main def main(): Unit = ()
EOF
t syn_empty_function_body 2 <<'EOF'
def f(): Unit =
@main def main(): Unit = ()
EOF
many 2 syn_err \
  'val x = (1 + 2' \
  'val = 5' \
  'val x: Int' \
  '5 = 3' \
  'val while = 1' \
  'val Int = 1' \
  'print("a"' \
  'val x = 5 +' \
  'print "a"' \
  $'val x = 1\n* 2' \
  $'if 1 < 2 < 3 then\n  print("a")\nelse\n  print("b")' \
  $'if 1 == 1 == 1 then\n  print("a")\nelse\n  print("b")' \
  'val x = if 1 < 2 then 1 else 2' \
  $'if 1 < 2 then\n  print("a")' \
  $'if 1 < 2\n  print("a")\nelse\n  print("b")' \
  $'while 1 < 2\n  print("a")' \
  $'while 1 < 2 do\nprint("a")' \
  $'if 1 < 2 then\n  print("a")\n  else\n  print("b")' \
  'if 1 < 2 then print("a") else print("b")'

tm syn_semicolons 0 '12' <<'EOF'
val a = 1; val b = 2; print(a); print(b)
EOF
tm syn_unit_branch 0 'done' <<'EOF'
val x = 10
if x < 5 then
  print("small")
else
  ()
print("done")
EOF
tm syn_multiline_parens 0 7 <<'EOF'
val r = (1 +
    2 *
    3)
print(r)
EOF
t syn_trailing_comma_multiline 0 6 <<'EOF'
def add3(
    a: Int,
    b: Int,
    c: Int,
  ): Int = a + b + c

@main def main(): Unit =
  val r = add3(
      1,
      2,
      3,
    )
  print(r)
EOF
t syn_main_first_annotation_own_line 0 $'12\n' <<'EOF'
@main
def runFoo(): Unit =
  val a = helper()
  print(a)
  print("\n")

def helper(): Int = 12
EOF
tm syn_blank_and_space_lines 0 'ab' <<'EOF'
print("a")

   
print("b")
EOF
NONL=1 t syn_no_newline_at_eof 0 'x' <<'EOF'
@main def main(): Unit = print("x")
EOF
NONL=1 t syn_eof_in_line_comment 0 'x' <<'EOF'
@main def main(): Unit = print("x") // no newline at EOF
EOF
t ok_empty_main 0 '' <<'EOF'
@main def main(): Unit =
  ()
EOF
t ok_main_inferred_unit 0 'x' <<'EOF'
@main def main() =
  print("x")
EOF

# ============================ SÉMANTIKA 3 / 4 / 5 / 6 / 7 =====================
tw sem3_prolog_only 3 <<'EOF'
import ifj26.*
EOF
t sem3_no_main 3 <<'EOF'
def f(): Unit = ()
EOF
t sem3_main_not_annotated 3 <<'EOF'
def main(): Unit =
  ()
EOF
t sem3_param_out_of_scope 3 <<'EOF'
def f(a: Int): Int = a

@main def main(): Unit =
  print(a)
EOF
many 3 sem3 \
  'print(x)' \
  'foo(1)' \
  $'print(x)\nval x = 1' \
  'val x = x + 1' \
  $'if 1 < 2 then\n  val y = 1\nelse\n  ()\nprint(y)' \
  'val x: Foo = 1' \
  $'var i = 0\nwhile i < 1 do\n  val k = 1\n  i = i + 1\nprint(k)'

t sem4_two_main 4 <<'EOF'
@main def a(): Unit = ()

@main def b(): Unit = ()
EOF
t sem4_redef_func 4 <<'EOF'
def f(): Int = 1
def f(): Int = 2

@main def main(): Unit = ()
EOF
t sem4_overload 4 <<'EOF'
def f(a: Int): Int = a
def f(a: String): String = a

@main def main(): Unit = ()
EOF
t sem4_dup_param 4 <<'EOF'
def f(a: Int, a: Int): Int = a

@main def main(): Unit = ()
EOF
many 4 sem4_var $'val x = 1\nval x = 2' $'var x = 1\nval x = 2' $'val x = 1\nvar x = 2'

tm sem4_shadow_in_subblock_ok 0 '51' <<'EOF'
val x = 1
if x < 2 then
  val x = 5
  print(x)
else
  ()
print(x)
EOF
tm sem4_redef_in_loop_body_ok 0 '014' <<'EOF'
var i = 0
while i < 3 do
  val sq = i * i
  print(sq)
  i = i + 1
EOF

t sem5_main_with_param 5 <<'EOF'
@main def main(x: Int): Unit = ()
EOF
many 5 sem5_builtin \
  'val x = strLength(5)' 'val x = subStr("a", 1)' 'print()' 'print(1, 2)' 'val x = readInt(1)' \
  'val x = ord(1, 2)' 'val x = chr("a")' 'val x = toInt("1.5")' 'val x = toStr()' 'val x = readLine(5)' \
  'val x = strLength("a", "b")'
ufn() { printf 'def f(a: Int, b: String): Int = a\n\n@main def main(): Unit =\n  %s\n' "$1"; }
n=0; for s in 'f(1)' 'f(1, "a", 2)' 'f()' 'f("a", "b")' 'f(1, 2)' 'f(1.5, "b")' 'f("b", 1)'; do
  t "sem5_user_$((++n))" 5 <<<"$(ufn "$s")"; done

many 6 sem6 \
  'val x: Int = "a"' 'val x: String = 5' 'val x: Int = 1.5' 'val x: Double = "1.5"' 'val x: Int = ()' \
  $'var x = 1\nx = "s"' $'var x = 1\nx = 2.5' \
  'val s = "a" + 1' 'val s = 1 + "a"' 'val s = "a" - "b"' 'val x = 1 / "a"' \
  $'val s = "a"\nval t = -s' $'val s = "a"\nval y = s * 2' \
  $'if 1 < "a" then\n  ()\nelse\n  ()' $'if "a" == 1 then\n  ()\nelse\n  ()' \
  $'val u = ()\nval y = 1 + u'
n=0; for s in \
  'def f(): Int = "s"' 'def f(): String = 1.5' 'def f(): Int = 1.5' \
  'def f(n: Int) = f(n)' $'def a() = b()\ndef b(): Int = a()' \
  $'def f(x: Int) =\n  return x' \
  $'def f(x: Int): Int =\n  if x > 0 then\n    1\n  else\n    2' \
  $'def f(x: Int): Int =\n  if x > 0 then\n    return "a"\n  else\n    return 1' \
  $'def f(): Int =\n  var x = 1' $'def f(): Int =\n  while 1 < 2 do\n    ()' \
  $'def g(): String = "a"\ndef f(): Int = g()' $'def g(): Unit = ()\ndef f(): Int = g()'; do
  t "sem6_func_$((++n))" 6 <<<"$(wm "$s")"; done
t sem6_main_returns_int 6 <<'EOF'
@main def main(): Int =
  5
EOF
many 7 sem7 $'val x = 1\nx = 2'
t sem7_assign_param 7 <<'EOF'
def f(a: Int): Int =
  a = 2
  a

@main def main(): Unit = ()
EOF

# ============================ TYPY A VÝRAZY ===================================
tm ok_arith_int 0 '14 20 5 10 -3 -5 10 7 -6' <<'EOF'
val a = 2 + 3 * 4
val b = (2 + 3) * 4
val c = 10 - 3 - 2
val d = 100 / 5 / 2
val x = -7
val e = x / 2
val f = -(2 + 3)
val g = 7 - -3
val h = 0 - x
val i = 2 * -3
print(a); print(" "); print(b); print(" "); print(c); print(" "); print(d); print(" ")
print(e); print(" "); print(f); print(" "); print(g); print(" "); print(h); print(" "); print(i)
EOF
tm ok_int_division_truncates 0 '-3 -3 3 0' <<'EOF'
val x = -7
val y = 2
val z = -2
val a = x / y
val b = 7 / z
val c = x / z
val d = 1 / 2
print(a); print(" "); print(b); print(" "); print(c); print(" "); print(d)
EOF
tm ok_arith_double 0 '3.75 2.50 0.33 0.30 -2.50 6.00 3.50' <<'EOF'
val a = 1.5 + 2.25
val b = 10.0 / 4
val c = 1.0 / 3.0
val d = 0.1 + 0.2
val e = -2.5
val f = 2.0 * 3
val g = 7 / 2.0
val s1 = toStr(a)
val s2 = toStr(b)
val s3 = toStr(c)
val s4 = toStr(d)
val s5 = toStr(e)
val s6 = toStr(f)
val s7 = toStr(g)
print(s1); print(" "); print(s2); print(" "); print(s3); print(" "); print(s4); print(" ")
print(s5); print(" "); print(s6); print(" "); print(s7)
EOF
tm ok_widening 0 '5.00 6.00 3 3.50 3.00' <<'EOF'
val d: Double = 5
val e = d + 1
val f = 7 / 2
val g = 7 / 2.0
val h = 2 * 1.5
val s1 = toStr(d)
val s2 = toStr(e)
val s3 = toStr(g)
val s4 = toStr(h)
print(s1); print(" "); print(s2); print(" "); print(f); print(" "); print(s3); print(" "); print(s4)
EOF
tm ok_double_var_assign_int 0 '2.00' <<'EOF'
var d = 1.5
d = 2
val s = toStr(d)
print(s)
EOF
tm ok_double_accumulate 0 '1.00' <<'EOF'
var s = 0.0
var i = 0
while i < 10 do
  s = s + 0.1
  i = i + 1
val t = toStr(s)
print(t)
EOF
tm ok_precedence_conditions 0 'TFT' <<'EOF'
if 1 + 2 * 3 == 7 then
  print("T")
else
  print("F")
if (1 + 2) * 3 != 9 then
  print("T")
else
  print("F")
if 10 - 2 - 3 > 4 then
  print("T")
else
  print("F")
EOF
tm ok_unary_in_condition 0 'T' <<'EOF'
val a = 5
if -a < 0 then
  print("T")
else
  print("F")
EOF
tm ok_unit_values 0 '()()()' <<'EOF'
val u = ()
print(u)
print(())
val s = toStr(u)
print(s)
EOF
tm ok_print_double_any 0 __ANY__ <<'EOF'
val d = 1.5
print(d)
EOF
tm ok_string_concat 0 'abcdef 12x' <<'EOF'
val a = "ab" + "cd"
val b = a + "" + "ef"
val c = toStr(12)
val d = c + "x"
print(b); print(" "); print(d)
EOF
tm ok_string_equality 0 'eqne' <<'EOF'
val a = "ab"
val b = "a" + "b"
if a == b then
  print("eq")
else
  print("ne")
if a != "abc" then
  print("ne")
else
  print("eq")
EOF
tm ok_string_lengths 0 '3 3 1 1 0|' <<'EOF'
val a = strLength("a\nb")
val b = strLength("a\\b")
val c = strLength("\"")
val d = strLength("\t")
val e = strLength("")
print(a); print(" "); print(b); print(" "); print(c); print(" "); print(d); print(" "); print(e)
print("|")
EOF
tm ok_string_codegen_special 0 $'a b#c\\d\ne' <<'EOF'
print("a b#c\\d\ne")
EOF
tm ok_string_backslash_digits 0 '\032' <<'EOF'
print("\\032")
EOF
tm ok_string_newline_digit 0 $'a\n1' <<'EOF'
print("a\n1")
EOF

relfn() { cat <<RELEOF
def rel$1(a: $1, b: $1): Unit =
  if a < b then
    print("L")
  else
    print("-")
  if a <= b then
    print("l")
  else
    print("-")
  if a > b then
    print("G")
  else
    print("-")
  if a >= b then
    print("g")
  else
    print("-")
  if a == b then
    print("E")
  else
    print("-")
  if a != b then
    print("N")
  else
    print("-")
  print("\n")

RELEOF
}
t ok_relational_all_types 0 $'Ll---N\n--Gg-N\n-l-gE-\nLl---N\n-l-gE-\n--Gg-N\nLl---N\n--Gg-N\n-l-gE-\nLl---N\nLl---N\n-l-gE-\nE-\nNL\n' <<EOF
$(relfn Int)
$(relfn Double)
$(relfn String)
def mix(a: Int, b: Double): Unit =
  if a == b then
    print("E")
  else
    print("N")
  if a < b then
    print("L")
  else
    print("-")
  print("\n")

@main def main(): Unit =
  relInt(3, 5)
  relInt(5, 3)
  relInt(4, 4)
  relDouble(1.5, 2.5)
  relDouble(2.5, 2.5)
  relDouble(3, 2.5)
  relString("abc", "abd")
  relString("b", "a")
  relString("a", "a")
  relString("a", "ab")
  relString("B", "a")
  relString("", "")
  mix(2, 2.0)
  mix(2, 2.5)
EOF

# ============================ ŘÍZENÍ TOKU A FUNKCE ============================
tm ok_while_sum 0 5050 <<'EOF'
var i = 1
var s = 0
while i <= 100 do
  s = s + i
  i = i + 1
print(s)
EOF
tm ok_while_zero_iterations 0 'end' <<'EOF'
while 1 > 2 do
  print("never")
print("end")
EOF
tm ok_nested_loops 0 $'1 2 3 \n2 4 6 \n3 6 9 \n' <<'EOF'
var i = 1
while i <= 3 do
  var j = 1
  while j <= 3 do
    val p = i * j
    print(p)
    print(" ")
    j = j + 1
  print("\n")
  i = i + 1
EOF
tm ok_fizzbuzz 0 '1 2 Fizz 4 Buzz Fizz 7 8 Fizz Buzz 11 Fizz 13 14 FizzBuzz ' <<'EOF'
var i = 1
while i <= 15 do
  val m3 = i - (i / 3) * 3
  val m5 = i - (i / 5) * 5
  if m3 == 0 then
    if m5 == 0 then
      print("FizzBuzz")
    else
      print("Fizz")
  else
    if m5 == 0 then
      print("Buzz")
    else
      print(i)
  print(" ")
  i = i + 1
EOF
tm ok_primes_below_50 0 15 <<'EOF'
var count = 0
var n = 2
while n < 50 do
  var isP = 1
  var d = 2
  while d * d <= n do
    val q = n / d
    val rem = n - q * d
    if rem == 0 then
      isP = 0
    else
      ()
    d = d + 1
  if isP == 1 then
    count = count + 1
  else
    ()
  n = n + 1
print(count)
EOF
tm ok_collatz_27 0 111 <<'EOF'
var n = 27
var steps = 0
while n != 1 do
  val q = n / 2
  val rem = n - q * 2
  if rem == 0 then
    n = q
  else
    n = n * 3 + 1
  steps = steps + 1
print(steps)
EOF
tm ok_digit_sum 0 15 <<'EOF'
var n = 12345
var s = 0
while n > 0 do
  val q = n / 10
  s = s + (n - q * 10)
  n = q
print(s)
EOF
tm ok_reverse_string 0 olleh <<'EOF'
val s = "hello"
var i = strLength(s)
var r = ""
while i > 0 do
  val j = i - 1
  val c = subStr(s, j, i)
  r = r + c
  i = j
print(r)
EOF
tm ok_caesar_ord_chr 0 bcd <<'EOF'
val s = "abc"
val n = strLength(s)
var out = ""
var i = 0
while i < n do
  val code = ord(s, i)
  val shifted = code + 1
  val c = chr(shifted)
  out = out + c
  i = i + 1
print(out)
EOF

t func_gcd_fib_ack 0 $'6 610 0 1 9\n' <<'EOF'
def gcd(a: Int, b: Int): Int =
  if b == 0 then
    return a
  else
    val r = a - (a / b) * b
    return gcd(b, r)

def fib(n: Int): Int =
  if n < 2 then
    return n
  else
    val a = n - 1
    val b = n - 2
    val x = fib(a)
    val y = fib(b)
    return x + y

def ack(m: Int, n: Int): Int =
  if m == 0 then
    return n + 1
  else
    if n == 0 then
      val m1 = m - 1
      return ack(m1, 1)
    else
      val n1 = n - 1
      val inner = ack(m, n1)
      val m1 = m - 1
      return ack(m1, inner)

@main def main(): Unit =
  val g = gcd(48, 18)
  val f15 = fib(15)
  val f0 = fib(0)
  val f1 = fib(1)
  val a = ack(2, 3)
  print(g); print(" "); print(f15); print(" "); print(f0); print(" "); print(f1); print(" "); print(a)
  print("\n")
EOF
t func_mutual_recursion_forward_ref 0 '110' <<'EOF'
@main def main(): Unit =
  val a = isEven(10)
  val b = isOdd(7)
  val c = isEven(7)
  print(a); print(b); print(c)

def isEven(n: Int): Int =
  if n == 0 then
    return 1
  else
    val m = n - 1
    return isOdd(m)

def isOdd(n: Int): Int =
  if n == 0 then
    return 0
  else
    val m = n - 1
    return isEven(m)
EOF
t func_return_in_loop 0 8 <<'EOF'
def firstSquareOver(limit: Int): Int =
  var i = 1
  while i < 1000 do
    val sq = i * i
    if sq > limit then
      return i
    else
      ()
    i = i + 1
  return 0

@main def main(): Unit =
  val r = firstSquareOver(50)
  print(r)
EOF
t func_infer_return_types 0 '1 2.50 hi () () ()' <<'EOF'
def one() = 1
def half(x: Int) = x / 2.0
def greet() = "hi"
def noop() = print("")
def lastVar() =
  val z = 5
def loopy() =
  var i = 0
  while i < 3 do
    i = i + 1

@main def main(): Unit =
  val a = one()
  val b = half(5)
  val c = greet()
  val d = noop()
  val e = lastVar()
  val f = loopy()
  val bs = toStr(b)
  print(a); print(" "); print(bs); print(" "); print(c); print(" ")
  print(d); print(" "); print(e); print(" "); print(f)
EOF
t func_unit_discards_value 0 ok <<'EOF'
def d1(x: Int): Unit =
  x + 1

def d2(): Unit =
  return 5

def d3(): Unit = 42

@main def main(): Unit =
  d1(3)
  d2()
  d3()
  print("ok")
EOF
t func_widening_return_and_arg 0 '3.00 7.00 2.50' <<'EOF'
def f(): Double = 3
def g(x: Int): Double =
  return x
def half(d: Double): Double = d / 2.0

@main def main(): Unit =
  val a = f()
  val b = g(7)
  val c = half(5)
  val s1 = toStr(a)
  val s2 = toStr(b)
  val s3 = toStr(c)
  print(s1); print(" "); print(s2); print(" "); print(s3)
EOF
t func_early_return_unit 0 negnonneg <<'EOF'
def check(x: Int): Unit =
  if x < 0 then
    print("neg")
    return
  else
    ()
  print("nonneg")

@main def main(): Unit =
  val a = -1
  check(a)
  check(1)
EOF
t func_inferred_unit_if 0 '-+' <<'EOF'
def sign(x: Int) =
  if x < 0 then
    print("-")
  else
    print("+")

@main def main(): Unit =
  val a = -3
  sign(a)
  sign(3)
EOF
t func_call_by_value_and_block_result 0 '1 2 30' <<'EOF'
def inc(x: Int): Int = x + 1
def calc(a: Int, b: Int): Int =
  val s = a + b
  val p = a * b
  s * p

@main def main(): Unit =
  var a = 1
  val b = inc(a)
  val c = calc(2, 3)
  print(a); print(" "); print(b); print(" "); print(c)
EOF

# ============================ VESTAVĚNÉ FUNKCE A VSTUP ========================
tm io_readline_two_lines 0 $'hello\nworld\n' $'hello\nworld\n' <<'EOF'
val a = readLine()
val b = readLine()
print(a)
print(b)
EOF
tm io_readline_length_no_newline 0 3 'abc' <<'EOF'
val l = readLine()
val n = strLength(l)
print(n)
EOF
tm io_readline_length_with_newline 0 4 $'abc\n' <<'EOF'
val l = readLine()
val n = strLength(l)
print(n)
EOF
tm io_readline_eof_empty 0 0 '' <<'EOF'
val l = readLine()
val n = strLength(l)
print(n)
EOF
tm io_readline_after_eof 0 '20' $'a\n' <<'EOF'
val l = readLine()
val m = readLine()
val a = strLength(l)
val b = strLength(m)
print(a)
print(b)
EOF
tm io_readline_empty_line 0 1 $'\n' <<'EOF'
val l = readLine()
val n = strLength(l)
print(n)
EOF
tm io_count_lines_until_eof 0 4 $'a\nb\n\nc\n' <<'EOF'
var cnt = 0
var line = readLine()
while line != "" do
  cnt = cnt + 1
  line = readLine()
print(cnt)
EOF
tm io_sum_until_zero 0 12 $'3\n4\n5\n0\n7\n' <<'EOF'
var s = 0
var n = readInt()
while n != 0 do
  s = s + n
  n = readInt()
print(s)
EOF
tm io_sum_until_eof 0 3 $'1\n2\n' <<'EOF'
var s = 0
var n = readInt()
while n != 0 do
  s = s + n
  n = readInt()
print(s)
EOF
ri=( $'42\n' 42  $'-7\n' -7  $'0\n' 0  $'abc\n' 0  $' 5\n' 0  $'5 \n' 0  $'12abc\n' 0  $'3.5\n' 0
     $'\n' 0  '' 0  $'1_000\n' 0  $'2147483647\n' 2147483647  $'-2147483648\n' -2147483648  '42' 42 )
for ((k=0;k<${#ri[@]};k+=2)); do
  tm "io_readInt_$((k/2))" 0 "${ri[k+1]}" "${ri[k]}" <<'EOF'
val n = readInt()
print(n)
EOF
done
rd=( $'2.5\n' 2.50  $'abc\n' 0.00  $'1e3\n' 1000.00  $'-0.25\n' -0.25  $'7\n' 7.00  '' 0.00  $' 1.5\n' 0.00  $'1,5\n' 0.00  $'.5\n' 0.50 )
for ((k=0;k<${#rd[@]};k+=2)); do
  tm "io_readDouble_$((k/2))" 0 "${rd[k+1]}" "${rd[k]}" <<'EOF'
val d = readDouble()
val s = toStr(d)
print(s)
EOF
done
for c in "0:3:abc" "1:2:b" "2:3:c" "0:1:a" "0:0:" "1:1:" "3:3:E" "0:4:E" "2:1:E" "-1:2:E" "0:-1:E" "4:5:E" "-1:-1:E"; do
  IFS=: read -r st en ex <<<"$c"; w=$ex; ir=0; [[ $ex == E ]] && { w=''; ir=40; }
  tm "rt_subStr_${st}_${en}" 0 "$w" '' "$ir" <<EOF
val s = "abc"
val a = $st
val b = $en
val r = subStr(s, a, b)
print(r)
EOF
done
tm rt_subStr_empty_string 0 '' '' 40 <<'EOF'
val s = ""
val r = subStr(s, 0, 0)
print(r)
EOF
for c in "0:97" "1:98" "2:99" "3:-1" "-1:-1" "100:-1"; do
  tm "io_ord_${c%%:*}" 0 "${c#*:}" <<EOF
val s = "abc"
val i = ${c%%:*}
val c = ord(s, i)
print(c)
EOF
done
tm io_ord_empty_string 0 -1 <<'EOF'
val i = 0
val c = ord("", i)
print(c)
EOF
for c in "65:A:0" "97:a:0" "126:~:0" "128::58" "-1::58" "1000::58"; do
  IFS=: read -r v w ir <<<"$c"
  tm "io_chr_$v" 0 "$w" '' "$ir" <<EOF
val c = $v
val s = chr(c)
print(s)
EOF
done
for c in "3.99:3" "-3.99:-3" "0.5:0" "-0.5:0" "1e3:1000" "7.0:7"; do
  tm "io_toInt_${c%%:*}" 0 "${c#*:}" <<EOF
val d = ${c%%:*}
val n = toInt(d)
print(n)
EOF
done
for c in "2.5:2.50" "3.14159:3.14" "0.0:0.00" "-0.5:-0.50" "100.0:100.00" "1e2:100.00" "0.1:0.10" "123456.789:123456.79"; do
  tm "io_toStr_${c%%:*}" 0 "${c#*:}" <<EOF
val d = ${c%%:*}
val s = toStr(d)
print(s)
EOF
done
tm io_toStr_int_string_unit 0 '42 -1 hi' <<'EOF'
val a = 42
val b = -1
val s1 = toStr(a)
val s2 = toStr(b)
val s3 = toStr("hi")
print(s1); print(" "); print(s2); print(" "); print(s3)
EOF

# ============================ BĚHOVÉ CHYBY ===================================
tm rt_int_div_zero 0 '' $'0\n' 57 <<'EOF'
val z = readInt()
val x = 10 / z
print(x)
EOF
tm rt_chr_out_of_range_after_output 0 '' '' 58 <<'EOF'
print("before")
val c = 300
val s = chr(c)
print(s)
EOF

# ============================ PŘETEČENÍ INT (Scala 32 bit) ====================
tm ovf_add 0 '-2147483648' <<'EOF'
val a = 2147483647
val b = a + 1
print(b)
EOF
tm ovf_sub 0 '2147483647' <<'EOF'
val a = -2147483647
val b = a - 2
print(b)
EOF
tm ovf_mul 0 0 <<'EOF'
val a = 65536
val b = a * a
print(b)
EOF
FACT=$(cat <<'EOF'
def factorial(n: Int): Int =
  var result = 1
  var i: Int = n // uvedení typu je nepovinné
  while i > 1 do
    result = result * i
    i = i - 1
  result // poslední výraz v těle funkce určí návratovou hodnotu

@main def runFoo(): Unit =
  val n = readInt()
  val result = factorial(n)
  print(result)
  print("\n")
EOF
)
for c in "5:120" "0:1" "1:1" "10:3628800" "12:479001600" "-3:1"; do
  t "fact_${c%%:*}" 0 "${c#*:}"$'\n' "${c%%:*}"$'\n' <<<"$FACT"; done
t ovf_fact_13 0 $'1932053504\n' $'13\n' <<<"$FACT"

# ============================ ROZŠÍŘENÍ FUNEXP ===============================
# Volání funkcí ve výrazech, libovolné výrazy jako argumenty, vnořená volání,
# vyhodnocování zleva doprava. Původní syn_err testy 'val x = 1 + readInt()',
# 'print(1 + 2)' a 'print(toStr(5))' jsou nyní platné a jsou níže jako funexp_ok_*.
#
# fx NAME CRC [WANT] [STDIN] [INTERP_RC]  -- tělo (stdin) se odsadí do @main,
# před @main se vloží pomocné funkce FH (bez prologu; ten doplní t).
FH='def inc(x: Int): Int = x + 1
def dbl(x: Int): Int = x * 2
def add3(a: Int, b: Int, c: Int): Int = a + b + c
def half(d: Double): Double = d / 2.0
def greet(): String = "hi"
def noop(): Unit = ()
def work(n: Int): Int = n * 100 + 7
def p(s: String, v: Int): Int =
  print(s)
  v
def tick(): Int =
  print("t")
  3'
fx() { local n=$1 b; shift; b=$(sed 's/^/  /'); t "$n" "$@" <<<"$FH"$'\n\n@main def main(): Unit =\n'"$b"; }

# --- původní testy převedené z chyb 2 na platné programy ---
tm funexp_ok_builtin_in_binary 0 '42' $'41\n' <<'EOF'
val x = 1 + readInt()
print(x)
EOF
tm funexp_ok_expr_as_print_arg 0 '3' <<'EOF'
print(1 + 2)
EOF
tm funexp_ok_nested_builtin_arg 0 '5' <<'EOF'
print(toStr(5))
EOF

# --- příklad ze specifikace ---
t funexp_ok_spec_example 0 '242' $'4\n' <<'EOF'
def factorial(n: Int): Int =
  var result = 1
  var i: Int = n
  while i > 1 do
    result = result * i
    i = i - 1
  result

@main def main(): Unit =
  val result = 2 * factorial(readInt() + 1)
  print(toStr(result + strLength(subStr("abcd", 1, 3))))
EOF

# --- vnořená volání, priorita, argumenty jako výrazy ---
fx funexp_ok_nested_user_calls 0 '4 14 10' <<'EOF'
val a = inc(inc(inc(1)))
val b = dbl(inc(2) + inc(3))
val c = inc((1 + 2) * 3)
print(a); print(" "); print(b); print(" "); print(c)
EOF
fx funexp_ok_call_precedence 0 '34 -4 12 5 17' <<'EOF'
val x = 3
val a = 2 + inc(3) * dbl(4)
val b = -inc(x)
val c = (inc(1) + 2) * 3
val d = 10 - dbl(2) - inc(0)
val e = dbl(x) * 2 + inc(x) / 2 + 3
print(a); print(" "); print(b); print(" "); print(c); print(" "); print(d); print(" "); print(e)
EOF
fx funexp_ok_args_are_expressions 0 '8 6 19' <<'EOF'
val x = 3
val a = inc(x * 2 + 1)
val b = add3(x - 1, 2, dbl(x) - 4)
val c = add3(inc(x), dbl(x + 1), work(0))
print(a); print(" "); print(b); print(" "); print(c)
EOF
fx funexp_ok_int_division_calls 0 '-3 4' <<'EOF'
val a = inc(-8) / dbl(1)
val b = dbl(-4) / inc(-3)
print(a); print(" "); print(b)
EOF
fx funexp_ok_nested_builtins 0 '101 b 7 4 5 3.50' <<'EOF'
print(ord(subStr("hello", 1, 3), 0)); print(" ")
print(chr(ord("a", 0) + 1)); print(" ")
print(toInt(2.5 * 3.0)); print(" ")
print(toStr(toInt(3.99) + 1)); print(" ")
print(strLength(toStr(12345))); print(" ")
print(toStr(1.5 + 2))
EOF
fx funexp_ok_string_concat_calls 0 'n=42! 12' $'21\n' <<'EOF'
print("n=" + toStr(readInt() * 2) + "!")
print(" ")
print(toStr(1) + toStr(2))
EOF
fx funexp_ok_unit_call_as_arg 0 '()()' <<'EOF'
print(noop())
print(toStr(noop()))
EOF

# --- vstupní funkce ve výrazech (pořadí čtení zleva doprava) ---
fx funexp_ok_readint_order 0 '4' $'10\n3\n2\n' <<'EOF'
val r = readInt() - readInt() * readInt()
print(r)
EOF
fx funexp_ok_readline_calls 0 '7' $'abc\nde\n' <<'EOF'
print(strLength(readLine()) + strLength(readLine()))
EOF
fx funexp_ok_readdouble_in_expr 0 '2.50' $'1.25\n' <<'EOF'
print(toStr(readDouble() * 2))
EOF

# --- pořadí vyhodnocení (vedlejší efekty přes print) ---
fx funexp_ok_eval_order_args 0 'abc6' <<'EOF'
val r = add3(p("a", 1), p("b", 2), p("c", 3))
print(r)
EOF
fx funexp_ok_eval_order_operands 0 'xyz7' <<'EOF'
val r = p("x", 1) + p("y", 2) * p("z", 3)
print(r)
EOF
fx funexp_ok_eval_order_sub 0 'ab7' <<'EOF'
val r = p("a", 10) - p("b", 3)
print(r)
EOF
fx funexp_ok_eval_order_nested 0 'abcde15' <<'EOF'
val r = add3(p("a", 1), add3(p("b", 2), p("c", 3), p("d", 4)), p("e", 5))
print(r)
EOF
fx funexp_ok_eval_order_relational 0 'lrY' <<'EOF'
if p("l", 1) < p("r", 2) then
  print("Y")
else
  print("N")
EOF
fx funexp_ok_call_evaluated_once 0 'w1.50|tY|tt6' <<'EOF'
val s = toStr(half(p("w", 3)))
print(s); print("|")
if tick() == 3 then
  print("Y")
else
  print("N")
print("|")
val t2 = tick() + tick()
print(t2)
EOF

# --- volání v podmínkách ---
fx funexp_ok_call_in_condition 0 'ABCDEF' <<'EOF'
if inc(1) == 2 then
  print("A")
else
  print("a")
if strLength("abc") < inc(3) then
  print("B")
else
  print("b")
if greet() == "hi" then
  print("C")
else
  print("c")
if toStr(5) != "6" then
  print("D")
else
  print("d")
if half(3) > 1.4 then
  print("E")
else
  print("e")
if inc(1) == half(4) then
  print("F")
else
  print("f")
EOF
fx funexp_ok_call_in_while_condition 0 'tttt3' <<'EOF'
var i = 0
while i < tick() do
  i = i + 1
print(i)
EOF
fx funexp_ok_call_in_while_strlen 0 '5' <<'EOF'
val s = "hello"
var i = 0
while i < strLength(s) do
  i = i + 1
print(i)
EOF

# --- levý operand musí přežít volání funkce na pravé straně ---
fx funexp_ok_left_operand_survives_call 0 '1547 [107|207] 55.00' <<'EOF'
val a = 5
val b = a + work(a) + a * work(2)
val s = "[" + toStr(work(1)) + "|" + toStr(work(2)) + "]"
val d = 1.5 + half(work(1))
val ds = toStr(d)
print(b); print(" "); print(s); print(" "); print(ds)
EOF

# --- Double a implicitní konverze Int -> Double s voláními ---
fx funexp_ok_double_calls 0 '3.00 2.50 3.00 2.50' <<'EOF'
val a = toStr(half(3) * 2)
val b = toStr(half(4) + 0.5)
val c = toStr(half(dbl(3)))
val d = toStr(half(1 + 4))
print(a); print(" "); print(b); print(" "); print(c); print(" "); print(d)
EOF
fx funexp_ok_widening_with_calls 0 '2.50 3.00 4.00' <<'EOF'
val x: Double = half(3) + 1
val y: Double = inc(2)
var d = 1.5
d = inc(1) * 2
val s1 = toStr(x)
val s2 = toStr(y)
val s3 = toStr(d)
print(s1); print(" "); print(s2); print(" "); print(s3)
EOF

# --- volání v přiřazení, return, jednořádkovém těle; rekurze ve výrazu ---
t funexp_ok_call_in_assign_return_oneliner 0 '5 10 8' <<'EOF'
def inc(x: Int): Int = x + 1
def twice(x: Int): Int = inc(x) + inc(x)
def viaReturn(n: Int): Int =
  return inc(n) * 2

@main def main(): Unit =
  var x = 1
  x = inc(x) + 3
  print(x); print(" "); print(viaReturn(4)); print(" "); print(twice(3))
EOF
t funexp_ok_recursion_in_expr 0 $'610 3628800 9\n' <<'EOF'
def fib(n: Int): Int =
  if n < 2 then
    return n
  else
    return fib(n - 1) + fib(n - 2)

def fact(n: Int): Int =
  if n <= 1 then
    return 1
  else
    return n * fact(n - 1)

def ack(m: Int, n: Int): Int =
  if m == 0 then
    return n + 1
  else
    if n == 0 then
      return ack(m - 1, 1)
    else
      return ack(m - 1, ack(m, n - 1))

@main def main(): Unit =
  print(fib(15)); print(" "); print(fact(10)); print(" "); print(ack(2, 3))
  print("\n")
EOF

# --- víceřádkové argumenty, koncová čárka s výrazy ---
fx funexp_ok_multiline_call_args 0 '10 9 5' <<'EOF'
val r = add3(
    inc(1),
    inc(2) * 2,
    3 - inc(0)
  )
val q = add3(
    inc(1),
    inc(2),
    inc(3),
  )
val m = (inc(1) +
    inc(2))
print(r); print(" "); print(q); print(" "); print(m)
EOF

# --- běhové chyby uvnitř vnořených volání ---
fx funexp_rt_div_zero_call 0 '' '' 57 <<'EOF'
val r = 10 / (inc(0) - 1)
print(r)
EOF
fx funexp_rt_substr_nested 0 '' '' 40 <<'EOF'
print(strLength(subStr("abc", inc(1), 5)))
EOF
fx funexp_rt_chr_call 0 '' '' 58 <<'EOF'
print(chr(inc(127)))
EOF

# --- přetečení Int uvnitř volaných funkcí ---
fx ovf_funexp_calls 0 '-2147483648 -2147483648 0' <<'EOF'
print(inc(2147483647)); print(" ")
print(dbl(1073741824)); print(" ")
print(inc(2147483647) * 2)
EOF

# --- syntaktické chyby (2) ---
many 2 funexp_syn \
  'val x = 1 + readInt(' \
  'val x = strLength(("a")' \
  'val x = subStr("abc", 0, 1,)' \
  'val x = toStr(,1)' \
  'val x = toStr(1 +)' \
  'print(1 +)' \
  'val x = readInt() readInt()' \
  'val x = strLength("a") +' \
  'print(strLength("abc") 1)' \
  $'if strLength("a") < 2 < 3 then\n  print("a")\nelse\n  print("b")' \
  $'if strLength("a") == 1 == 1 then\n  print("a")\nelse\n  print("b")' \
  'val x = if strLength("a") < 2 then 1 else 2'

# --- sémantické chyby 3: nedefinovaná funkce / proměnná ve výrazu či argumentu ---
many 3 funexp_sem3 \
  'val x = 1 + foo(2)' \
  'print(foo(1))' \
  'val x = strLength(foo("a"))' \
  'val x = strLength(y)' \
  'val x = toStr(1 + y)' \
  'val x = strLength(toStr(1) + z)' \
  'val x = x + strLength("a")' \
  $'if 1 < 2 then\n  val k = 1\nelse\n  ()\nprint(toStr(k))'

# --- sémantické chyby 5: špatný počet / typ argumentů (vestavěné funkce) ---
many 5 funexp_sem5 \
  'val x = 1 + strLength(5)' \
  'print(strLength("a", "b") + 1)' \
  'val x = toStr(strLength(1 + 2))' \
  'val x = subStr("abc", 1.5 + 1, 2)' \
  'val x = chr(toStr(1))' \
  'val x = ord("a", "b" + "c")' \
  'print(toStr())' \
  'val x = strLength(readInt())' \
  'val x = toInt(readLine())' \
  'print(readInt(1) + 1)'
# ... a uživatelské funkce: def f(a: Int, b: String): Int
n=0; for s in \
  'val x = 1 + f(1)' \
  'print(f(1, "a", 2))' \
  'val x = f(1, "a") + f()' \
  'val x = f("a" + "b", "c")' \
  'val x = f(1 + 2, 3)' \
  'print(f(1, 2 + 3))' \
  'val x = f(f(1, "a"), 5)' \
  'val x = f(f("a", "b"), "c")' \
  'val x = f(1.5 * 2, "a")'; do
  t "funexp_sem5_user_$((++n))" 5 <<<"$(ufn "$s")"; done

# --- sémantické chyby 6: typová nekompatibilita výrazů s voláními ---
many 6 funexp_sem6 \
  'val x: Int = strLength("a") + 1.5' \
  'val s = "a" + strLength("b")' \
  'val x: String = strLength("a")' \
  'val s = toStr(1) - toStr(2)' \
  'val x = -toStr(1)' \
  'val s = toStr(1) * 2' \
  'val y = 1 + print("a")' \
  'val x: Int = toInt(2.5) / 1.0' \
  $'if strLength("a") == "a" then\n  ()\nelse\n  ()' \
  $'var x = 1\nx = toStr(x)'
n=0; for s in \
  'def f(): Int = toStr(1)' \
  'def f(): String = strLength("a")' \
  'def f(): Int = 1 + toInt(2.5) + "a"' \
  'def f(n: Int) = 1 + f(n)' \
  $'def g(): String = "a"\ndef f(): Int = strLength(g()) + g()' \
  $'def f(): Int =\n  return toStr(1)' \
  'def f(): Int = print("a")'; do
  t "funexp_sem6_func_$((++n))" 6 <<<"$(wm "$s")"; done

# ============================ STRESS =========================================
tm stress_loop_200k 0 200000 <<'EOF'
var i = 0
while i < 200000 do
  i = i + 1
print(i)
EOF
t stress_deep_recursion 0 200010000 <<'EOF'
def sumTo(n: Int): Int =
  if n == 0 then
    return 0
  else
    val m = n - 1
    val r = sumTo(m)
    return n + r

@main def main(): Unit =
  val r = sumTo(20000)
  print(r)
EOF
g=""; for i in $(seq 1 100); do g+="def f$i(x: Int): Int =
  x + $i
"; done
g+="@main def main(): Unit =
  val r = f100(1)
  print(r)"
t stress_many_functions 0 101 <<<"$g"
g=""; for i in $(seq 1 300); do g+="val v$i = $i"$'\n'; done; g+="print(v300)"
tm stress_many_variables 0 300 <<<"$g"
e="1"; for i in $(seq 199); do e+=" + 1"; done
tm stress_long_expression 0 200 <<<"val x = $e"$'\nprint(x)'
o=$(printf '(%.0s' $(seq 100)); c=$(printf ')%.0s' $(seq 100))
tm stress_deep_parens 0 1 <<<"val x = ${o}1${c}"$'\nprint(x)'
big=$(head -c 5000 /dev/zero | tr '\0' a)
tm stress_long_string 0 5000 <<<"val s = \"$big\""$'\nval n = strLength(s)\nprint(n)'
g=""; for i in $(seq 1 40); do ind=$(printf '%*s' $((i*2-2)) ''); g+="${ind}if 1 < 2 then"$'\n'; done
ind=$(printf '%*s' 80 ''); g+="${ind}print(\"x\")"$'\n'
for i in $(seq 40 -1 1); do ind=$(printf '%*s' $((i*2-2)) ''); g+="${ind}else"$'\n'"${ind}  ()"$'\n'; done
tm stress_nested_if_40 0 x <<<"$g"

d="0"; for i in $(seq 100); do d="inc($d)"; done
fx stress_funexp_nested_calls_100 0 100 <<<"print($d)"
e="inc(0)"; for i in $(seq 199); do e+=" + inc(0)"; done
fx stress_funexp_long_call_chain 0 200 <<<"print($e)"
t stress_funexp_deep_recursion 0 200010000 <<'EOF'
def sumTo(n: Int): Int =
  if n == 0 then
    return 0
  else
    return n + sumTo(n - 1)

@main def main(): Unit =
  print(sumTo(20000))
EOF
fx stress_funexp_loop_calls 0 99999 <<'EOF'
var i = 0
while inc(i) < 100000 do
  i = i + 1
print(i)
EOF

# ============================ VÝSLEDEK =======================================
echo; echo "----------------------------------------------"
echo "Celkem: $((PASS+FAIL))   ${G}OK: $PASS${N}   ${R}FAIL: $FAIL${N}"
if (( FAIL )); then printf '  - %s\n' "${FAILED[@]}"; echo "Detaily (zdroj, kód, výstupy): $WORK/<název>/"; exit 1; fi
[[ -z $KEEP ]] && rm -rf "$WORK"
exit 0
