# Fuzzing

libFuzzer drivers for the two untrusted-input surfaces (see
[`../../docs/05-testing.md`](../../docs/05-testing.md) §4). They need `clang`.

- `fuzz_parser.c` — fuzzes `elz_script_parse` (arbitrary `.eliza` bytes).
- `fuzz_respond.c` — fuzzes `elz_session_respond` (arbitrary user input over the
  embedded DOCTOR script).

Both are compiled with `-fsanitize=fuzzer,address,undefined`, so any crash,
leak, or undefined behaviour aborts with a reproducer.

```sh
make fuzz                                                   # build both drivers
build/bin/fuzz_parser  -max_total_time=30 tests/fuzz/corpus-parser
build/bin/fuzz_respond -max_total_time=30 tests/fuzz/corpus-respond
```

Any input that triggers a finding is minimised and committed under the matching
`corpus-*/` directory as a regression seed.
