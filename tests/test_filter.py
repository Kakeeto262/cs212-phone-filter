#!/usr/bin/env python3
"""Build and test the filter in temporary directories; no real numbers used."""
from collections import Counter
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run_case(exe, first, second, expected, name):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory)
        (path / 'phone1.txt').write_bytes(first)
        (path / 'phone2.txt').write_bytes(second)
        result = subprocess.run([str(exe)], cwd=path, capture_output=True)
        assert result.returncode == 0, (name, result.stderr)
        actual = (path / 'valid_phones.txt').read_bytes().splitlines()
        assert Counter(actual) == Counter(expected), (name, actual, expected)
        print('PASS:', name)


def main():
    with tempfile.TemporaryDirectory() as build:
        exe = Path(build) / 'phone_filter'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra',
                        '-Werror', '-pedantic', '-pthread',
                        str(ROOT / 'phone_filter.c'), '-o', str(exe)], check=True)
        run_case(exe,
                 b'212-555-0101\n555010123\n2125550101\n212-555-01x1\n',
                 b'415-555-0103\n555010456\n415 555 0103\n',
                 [b'212-555-0101', b'555010123', b'415-555-0103', b'555010456'],
                 'exact formats and invalid characters')
        run_case(exe,
                 b'555010123\r\n212-555-0101\r\n555010123 \n 555010123\n'
                 b'55501012\n5550101234\n212-555-0101\r',
                 b'\n555010123\x00\n555010456',
                 [b'555010123', b'212-555-0101', b'555010456'],
                 'CRLF, whitespace, embedded NUL, EOF without newline')
        run_case(exe, b'1' * 100000 + b'\n555010123\n', b'', [b'555010123'],
                 'long invalid line and empty input')
        run_case(exe, b'bad\n', b'123-456-789\n', [], 'no valid entries')
        # Repeated identical valid records expose dropped, duplicated or mixed writes.
        first = b'212-555-0101\n' * 2000
        second = b'415-555-0103\n' * 2000
        for i in range(5):
            run_case(exe, first, second,
                     [b'212-555-0101'] * 2000 + [b'415-555-0103'] * 2000,
                     f'concurrent writes, round {i + 1}')
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            (path / 'phone1.txt').write_bytes(b'555010123\n')
            (path / 'valid_phones.txt').write_bytes(b'previous output\n')
            result = subprocess.run([str(exe)], cwd=path, capture_output=True)
            assert result.returncode != 0 and b'phone2.txt' in result.stderr
            assert (path / 'valid_phones.txt').read_bytes() == b'previous output\n'
            print('PASS: missing input reports error without truncating output')


if __name__ == '__main__':
    main()
