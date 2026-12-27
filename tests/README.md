# Local tests

These tests run on the development machine; they do **not** use a Zigbee device.
Host cases compile, link, and execute. Cross cases only compile/link and inspect
artifacts, so they can check reflection code, symbols, linker maps, and assembly.
Reflection-based cases require GCC 16 with `-freflection`; set `ZBM_HOST_CXX` to
a GCC 16 host compiler if the default compiler is older.

From the library root:

```sh
python3 tests/run_tests.py
```

Useful options:

```sh
python3 tests/run_tests.py --list
python3 tests/run_tests.py --filter formatter -v
python3 tests/run_tests.py -j 24
```

Cases run concurrently by default with up to four workers. Use `-j <n>` to choose
the worker count (`-j 1` is sequential; use `-j 24` on a 24-core machine).
Verbose output is buffered and printed as complete per-case blocks.

## Environment

Committed scripts contain no local paths. Set tools with environment variables,
or put `KEY=VALUE` lines in the ignored `tests/local.env` file. Real environment
variables take precedence over `local.env`.

| Variable | Purpose |
| --- | --- |
| `ZBM_HOST_CXX` | Host C++ compiler (default: `$CXX`, then `c++`) |
| `ZBM_CROSS_CXX` | GCC 16 cross-compiler; enables cross cases |
| `ZBM_NM`, `ZBM_CROSS_NM` | Symbol tools (usually inferred from the compiler) |
| `ZBM_OBJDUMP`, `ZBM_CROSS_OBJDUMP` | Disassemblers (usually inferred) |
| `ZBM_TEST_BUILD_DIR` | Build output directory (default: `tests/.build`) |

Cross cases are reported as `SKIP` when `ZBM_CROSS_CXX` is not set. An explicitly
set but invalid compiler path is an error. Use `--require-cross` to make an
unset cross-compiler an error.

## Add a test

Create `tests/cases/<name>/test.cpp` and, optionally, `test.toml`.
The runner discovers every directory containing `test.cpp` automatically.
The default is a host compile/link/run case. See [AGENTS.md](AGENTS.md) for the
configuration fields and artifact-check examples.

Build products and logs stay under `tests/.build/` (or the configured build
directory). No changes are committed by the runner.
