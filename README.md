# Persist Inventory Records (C)

C Programming Internship, Task 02. A command-line program that loads inventory records from CSV,
validates them, saves them, reloads the saved file and checks that every field matches.
This is a fictional practice case; all data is synthetic.

## Build and run
Needs GCC and Bash (Linux, macOS, or Windows with WSL).

    gcc -std=c99 -Wall -Wextra -Werror -pedantic -o inventory inventory.c
    ./inventory data/practice-data.csv output/inventory-saved.csv

Run all tests (rebuilds, then rewrites `evidence/`):

    bash run_tests.sh

## Workflow: original to output
1. Original input: `data/practice-data.csv` (24 records, never modified).
2. Load line by line into a fixed array and validate each field.
3. Save to `<output>.tmp`, checking every write and the close, then rename it to the output.
4. Reload the output and compare all records with the original in memory.
5. Working output: `output/inventory-saved.csv`, byte-identical to the input (no values changed).

## Fields and constraints (details in `data/data-dictionary.csv`)
| Field | Rule |
|---|---|
| item_id | `ITEM-` plus 4 digits, unique, kept as text |
| name | 1 to 31 characters, no commas |
| quantity | whole number, 0 to 1,000,000 |
| unit_price | whole number, 0 to 1,000,000 (currency not specified) |
| stock | whole number, 0 to 1,000,000 |

## Bounded buffers and checked I/O
- Lines are read with a length check (maximum 127 characters); longer lines are rejected, not truncated.
- At most 100 records. String lengths are checked before copying.
- `fopen`, reading, writing, `fflush`, `fclose` and `rename` are checked.
- Any invalid row rejects the whole file. Missing values are never filled in.

## Validation
Eight cases with expected and observed results: `evidence/validation-results.csv`.
Full console output: `evidence/test-log.txt`. Files in `tests/` are synthetic.

## Assumptions
- The Task 01 output was not used; the baseline was rebuilt from the supplied practice data,
  as the learning guide allows.
- `quantity` may exceed `stock`: the task defines no rule linking them, and the practice data has such rows.
- Output uses CRLF line endings, matching the supplied file. LF input is accepted and saved as CRLF.

## Limitations
- No quoted CSV fields, commas in names, decimals or UTF-8 byte-order mark.
- On Windows the old output is removed before renaming, so replacement is not atomic there.
- The temporary file name is fixed, so do not run two copies on the same output.
- Data is not forced to disk (`fsync`), so power loss is not covered.
- Write, close and rename failures are handled in code but not simulated in the tests.

## Tools
C99, GCC 13.3, Bash. Developed with help from Claude (AI assistant).
