# Agent guide: local test harness

## Scope and layout

`tests/` is the library's device-free test foundation. It is for local host
execution and for cross-compilation followed by inspection of objects, ELF files,
linker maps, symbols, and disassembly. It is not an on-device or ZBOSS runtime
test suite.

- `tests/run_tests.py`: portable Python 3.11+ runner; no third-party packages.
- `tests/cases/<case>/test.cpp`: test source, discovered automatically.
- `tests/cases/<case>/test.toml`: optional case configuration.
- `tests/README.md`: short human instructions.
- `tests/local.env` and `tests/.build/`: ignored local environment/artifacts.

The library `include/` directory is automatically added to every compile. Case
paths are relative to the case directory. The runner uses the library root
relative to its own location, never a machine-specific absolute path.

## Run and verify

From the library root:

```sh
python3 tests/run_tests.py --list
python3 tests/run_tests.py
python3 tests/run_tests.py --filter <regex> -v
python3 tests/run_tests.py -j 24
```

The exit status is nonzero if any executed case fails. `SKIP` means the case did
not run; do not describe it as a passing test. `--require-cross` turns a missing
cross-compiler into an error. Compiler, runtime, `nm`, and `objdump` output is
saved below the build directory. Use `-v` to print commands and captured output.
Use `-j <n>`/`--jobs <n>` to select the number of concurrent cases (default: at
most four; `-j 1` is sequential). Verbose output is buffered per case.

## Environment separation

The runner reads `tests/local.env` as simple `KEY=VALUE` lines (blank lines and
`#` comments are allowed; it does not execute the file). It then overlays the
real process environment, so environment variables win. Keep local absolute
paths out of committed files. Supported variables are:

- `ZBM_HOST_CXX`: host compiler; fallback is `$CXX`, then `c++`.
- `ZBM_CROSS_CXX`: cross-compiler. Cross cases skip if it is absent unless
  `--require-cross` is used. An explicitly set but invalid path is an error.
- `ZBM_NM` / `ZBM_CROSS_NM` and `ZBM_OBJDUMP` / `ZBM_CROSS_OBJDUMP`: optional
  tool overrides. The runner first tries names derived from the compiler.
- `ZBM_TEST_BUILD_DIR`: output root; default `tests/.build`.

For example, a local invocation may set `ZBM_HOST_CXX=clang++` and
`ZBM_CROSS_CXX=/path/to/arm-zephyr-eabi-g++`, but that path belongs in the
ignored local environment, not in `test.toml` or Python code.

## Case configuration

`test.toml` uses these fields (all lists contain strings unless noted):

| Field | Default | Meaning |
| --- | --- | --- |
| `action` | `"run"` | `run`, `compile`, `link`, or `compile_fail` |
| `toolchain` | `"host"` | `host` or `cross` |
| `flags` | `[]` | compiler flags used in every action |
| `link_flags` | `[]` | additional link flags for `run`/`link` |
| `sources` | `["test.cpp"]` | source paths relative to the case |
| `include_dirs` | `[]` | extra include paths relative to the case |
| `map` | `false` | request a linker map for `run`/`link` |
| `symbols` | `[]` | regexes required in `nm -C` output |
| `symbols_absent` | `[]` | regexes forbidden in `nm -C` output |
| `map_patterns` | `[]` | regexes required in the linker map; implies a map |
| `disassembly_patterns` | `[]` | regexes required in `objdump -d -C` output |
| `error_pattern` | unset | regex required in a `compile_fail` diagnostic |
| `timeout` | `30` | seconds for each compile/link/run/inspection command |

`action = "run"` compiles, links, and executes the resulting binary. `compile`
and `link` stop after their respective steps. For `compile`/`compile_fail`, each
entry in `sources` gets its own `-c`/`-o` command (`test.o` for one source, or
`test_0.o`, `test_1.o`, ... for several); symbol and disassembly checks inspect
all resulting objects together. `compile_fail` expects a nonzero compile result;
`error_pattern` should identify the intended assertion or diagnostic rather than
accepting an unrelated compiler failure.

### Host runtime example

```toml
action = "run"
toolchain = "host"
flags = ["-std=c++23", "-Wall", "-Wextra"]
```

### Cross link and artifact inspection example

```toml
action = "link"
toolchain = "cross"
flags = ["-std=c++26", "-freflection", "-fno-exceptions", "-fno-rtti"]
link_flags = ["-nostdlib", "-Wl,-e,my_exported_symbol"]
map = true
symbols = ["my_exported_symbol"]
map_patterns = ["my_exported_symbol"]
disassembly_patterns = ["my_exported_symbol"]
```

The exported symbol must actually be present in the source and retained by the
link. Use `-nostdlib` only for a deliberately freestanding probe; normal
embedded link cases should supply their own runtime/linker flags.

### Expected compile failure example

```toml
action = "compile_fail"
toolchain = "cross"
flags = ["-std=c++26", "-freflection"]
error_pattern = "my_intentional_static_assert"
```

A compile failure without the requested diagnostic is a failed test.

## Adding regression tests

1. Create a new directory below `tests/cases/` with a descriptive name.
2. Add `test.cpp`; use `test.toml` only when the defaults are insufficient.
3. For a runtime regression, use `action = "run"` and return nonzero on failure.
4. For a compile-time/reflection regression, use `compile`, `link`, or
   `compile_fail` as appropriate. Add symbol/map/disassembly regexes when the
   generated artifact is the behavior under test.
5. Run the focused case with `--filter`, then run the whole suite. Report skips
   and unavailable tools explicitly.

Do not weaken an assertion or change library code merely to make a newly added
regression test pass. Hardware-only behavior remains outside this suite.
