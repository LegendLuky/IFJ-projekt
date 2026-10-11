#!/bin/bash

COMPILER="../../src/compiler"
INTERPRETER="./ic26int-windows-x86_64.exe"
INPUT_DIR="input"
EXPECTED_DIR="expected"
TEMP_CODE="temp.ifjcode"
TEMP_OUT="temp.out"

echo "Spouštění E2E testů..."

for test_file in "$INPUT_DIR"/*.ifj; do
    base_name=$(basename "$test_file" .ifj)

    expected_rc_file="$EXPECTED_DIR/${base_name}.rc"
    expected_out_file="$EXPECTED_DIR/${base_name}.out"

    expected_rc=0
    if [ -f "$expected_rc_file" ]; then
        expected_rc=$(cat "$expected_rc_file")
    fi

    $COMPILER < "$test_file" > "$TEMP_CODE" 2>/dev/null
    compiler_rc=$?

    if [ "$compiler_rc" -ne "$expected_rc" ]; then
        echo -e "$base_name: očekávaný chybový kód: $expected_rc, kód vrácený překladače: $compiler_rc"
        continue
    fi

    if [ "$expected_rc" -ne 0 ]; then
        echo -e "$base_name zachycená očekávaná chyba: $expected_rc"
        continue
    fi

    $INTERPRETER "$TEMP_CODE" > "$TEMP_OUT" 2>/dev/null
    interpreter_rc=$?

    if [ $interpreter_rc -ne 0 ]; then
        echo -e "$base_name: chybový kód interpretu: $interpreter_rc"
        continue
    fi

    if diff -q "$TEMP_OUT" "$expected_out_file" > /dev/null; then
        echo -e "OK: $base_name"
    else 
        echo -e "$base_name: výstup je rozdílný od očekávaného:"
        diff -u "$expected_out_file" "$TEMP_OUT"
    fi

done

rm -f "$TEMP_CODE" "$TEMP_OUT"