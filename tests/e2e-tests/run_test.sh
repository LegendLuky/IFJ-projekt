#!/bin/bash

COMPILER="../../ifj26"
INTERPRETER="../../ic26int-linux-x86_64"
INPUT_DIR="input"
EXPECTED_DIR="expected"
TEMP_CODE="temp.ifjcode"
TEMP_OUT="temp.out"

# Inicializace počítadel
PASSED=0
FAILED=0

echo "Spouštění E2E testů..."
echo "----------------------------------------"

# Změna z "find | while" na "while < <(find)" kvůli zachování hodnot proměnných
while read -r test_file; do

    rel_path="${test_file#$INPUT_DIR/}"
    base_name="${rel_path%.ifj}"

    expected_rc_file="$EXPECTED_DIR/${base_name}.rc"
    expected_out_file="$EXPECTED_DIR/${base_name}.out"

    expected_rc=0
    if [ -f "$expected_rc_file" ]; then
        expected_rc=$(cat "$expected_rc_file")
    fi

    $COMPILER < "$test_file" > "$TEMP_CODE" 2>/dev/null
    compiler_rc=$?

    if [ "$compiler_rc" -ne "$expected_rc" ]; then
        echo -e "[FAIL] $base_name: očekávaný kód: $expected_rc, vrácený překladačem: $compiler_rc"
        ((FAILED++))
        continue
    fi

    if [ "$expected_rc" -ne 0 ]; then
        echo -e "[OK]   $base_name zachycená očekávaná chyba: $expected_rc"
        ((PASSED++))
        continue
    fi

    $INTERPRETER "$TEMP_CODE" > "$TEMP_OUT" 2>/dev/null
    interpreter_rc=$?

    if [ "$interpreter_rc" -ne 0 ]; then
        echo -e "[FAIL] $base_name: chybový kód interpretu: $interpreter_rc"
        ((FAILED++))
        continue
    fi

    if diff -q "$TEMP_OUT" "$expected_out_file" > /dev/null; then
        echo -e "[OK]   $base_name"
        ((PASSED++))
    else 
        echo -e "[FAIL] $base_name: výstup je rozdílný od očekávaného:"
        diff -u "$expected_out_file" "$TEMP_OUT"
        ((FAILED++))
    fi

done < <(find "$INPUT_DIR" -type f -name "*.ifj")

rm -f "$TEMP_CODE" "$TEMP_OUT"

# Závěrečné shrnutí
echo "----------------------------------------"
echo "CELKOVÉ VÝSLEDKY:"
echo "Úspěšné testy:   $PASSED"
echo "Neúspěšné testy: $FAILED"
echo "----------------------------------------"

# Pokud nějaký test selže, vrátí skript chybový kód (hodí se např. pro CI/CD pipeline)
if [ "$FAILED" -gt 0 ]; then
    exit 1
else
    exit 0
fi