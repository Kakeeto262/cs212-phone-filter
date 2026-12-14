# CS212 phone-number filter

A POSIX C program uses one thread per input file (`phone1.txt` and `phone2.txt`) and a mutex around each complete write to `valid_phones.txt`.

## Build and run

On macOS or Linux with a C compiler and POSIX threads, run in this directory:

```sh
cc -std=c11 -Wall -Wextra -pedantic -pthread phone_filter.c -o phone_filter
./phone_filter
cat valid_phones.txt
```

The included input files contain fictional examples. The program overwrites `valid_phones.txt` on each run after successfully opening both inputs. An error produces a nonzero exit status; any output may be incomplete.

## Format rules

A line is valid if it contains exactly nine ASCII digits, or matches `XXX-XXX-XXXX` with a digit for each X. Spaces, additional characters, ten undashed digits, and other punctuation are invalid. Valid duplicates are retained. The relative output order from the two inputs can vary because the threads run concurrently.

## Tests

With Python 3 and a C compiler installed, run:

```sh
python3 tests/test_filter.py
```

The test uses temporary files and fictional data; it checks accepted and rejected formats, line endings, long lines, missing input, and concurrent writes.
