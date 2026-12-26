#!/usr/bin/env bash
# Builds the program, runs every case and records what was actually observed.
cd "$(dirname "$0")" || exit 1
gcc -std=c99 -Wall -Wextra -Werror -pedantic -o inventory inventory.c || exit 1
mkdir -p output evidence
results=evidence/validation-results.csv
log=evidence/test-log.txt
echo "test_id,test_case,expected,observed,pass_fail,evidence" > "$results"
: > "$log"
failures=0

# id, name, expected exit code, expected text, input, output
run() {
    observed=$(./inventory "$5" "$6" 2>&1); code=$?
    status=PASS
    [ "$code" -eq "$3" ] && [[ "$observed" == *"$4"* ]] || status=FAIL
    if [ "$1" = T01 ]; then cmp -s "$5" "$6" || status=FAIL; fi
    if [ "$3" -ne 0 ] && [ -e "$6" ]; then status=FAIL; fi
    [ "$status" = PASS ] || failures=$((failures + 1))
    printf '== %s %s [%s]\n$ ./inventory %s %s\n%s\nexit code: %s\n\n' \
        "$1" "$2" "$status" "$5" "$6" "$observed" "$code" >> "$log"
    one_line=$(printf '%s' "$observed" | tr '\n' ';' | tr ',"' '  ')
    echo "$1,$2,exit $3 and '$4',exit $code: $one_line,$status,evidence/test-log.txt" >> "$results"
}

rm -f output/*
: > tests/synthetic-empty.csv   # synthetic empty input
run T01 "Normal input (output identical to input)" 0 "Reloaded 24 records" data/practice-data.csv output/inventory-saved.csv
run T02 "Empty input"           1 "file is empty"     tests/synthetic-empty.csv         output/t02.csv
run T03 "Negative quantity"     1 "quantity must be"  tests/synthetic-negative.csv      output/t03.csv
run T04 "Missing input file"    1 "cannot open"       tests/does-not-exist.csv          output/t04.csv
run T05 "Missing value"         1 "quantity must be"  tests/synthetic-missing-value.csv output/t05.csv
run T06 "Duplicate item_id"     1 "duplicate item_id" tests/synthetic-duplicate.csv     output/t06.csv
run T07 "Line exceeds buffer"   1 "line too long"     tests/synthetic-long-line.csv     output/t07.csv
run T08 "Output cannot be made" 1 "cannot create"     data/practice-data.csv            no-such-dir/out.csv

cat "$log"
echo "Failures: $failures"
[ "$failures" -eq 0 ]
