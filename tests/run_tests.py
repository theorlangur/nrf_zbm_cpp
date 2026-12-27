#!/usr/bin/env python3
"""Run the library's local, device-free tests.

Test cases are directories below cases/ containing test.cpp and an optional
test.toml.  This file deliberately contains no machine-specific paths.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import threading
import tomllib
from concurrent.futures import ThreadPoolExecutor, as_completed


TESTS_DIR = Path(__file__).resolve().parent
LIBRARY_DIR = TESTS_DIR.parent
CASES_DIR = TESTS_DIR / "cases"
DEFAULT_BUILD_DIR = TESTS_DIR / ".build"


class CaseError(Exception):
    """A test case or its environment is invalid."""


class Result:
    def __init__(self, name: str, status: str, detail: str = ""):
        self.name = name
        self.status = status
        self.detail = detail
        self.verbose_output = ""


# Verbose output is buffered per worker thread and emitted as one case block by
# the main thread. This keeps parallel compiler diagnostics readable.
_output_state = threading.local()


def emit_output(text: str) -> None:
    buffer = getattr(_output_state, "buffer", None)
    if buffer is None:
        print(text, end="", flush=True)
    else:
        buffer.append(text)


def read_local_environment() -> dict[str, str]:
    """Read simple KEY=VALUE lines without executing the file as shell code."""
    values: dict[str, str] = {}
    path = TESTS_DIR / "local.env"
    if not path.exists():
        return values
    for number, raw_line in enumerate(path.read_text().splitlines(), 1):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("export "):
            line = line[7:].lstrip()
        if "=" not in line:
            raise CaseError(f"{path}:{number}: expected KEY=VALUE")
        key, value = line.split("=", 1)
        key = key.strip()
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", key):
            raise CaseError(f"{path}:{number}: invalid variable name")
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in "'\"":
            value = value[1:-1]
        values[key] = value
    return values


def environment() -> dict[str, str]:
    # Real environment variables take precedence over the ignored local file.
    values = read_local_environment()
    values.update(os.environ)
    return values


def executable(value: str) -> str | None:
    """Resolve a compiler/tool name, returning None when it is unavailable."""
    if not value:
        return None
    if os.path.sep in value:
        path = Path(value).expanduser()
        if not path.is_absolute():
            # Commands run with case_dir as cwd, so make the path absolute
            # relative to the invocation directory before executing it. Do not
            # follow symlinks: clang++ must remain clang++ (not clang).
            path = Path(os.path.abspath(path))
        return str(path) if path.is_file() and os.access(path, os.X_OK) else None
    resolved = shutil.which(value)
    return str(Path(resolved).absolute()) if resolved else None


def sibling_tool(
    compiler: str,
    suffix: str,
    explicit: str | None,
    allow_fallback: bool = True,
) -> str | None:
    if explicit:
        return executable(explicit)
    name = Path(compiler).name
    # Check clang++ before g++: "clang++".endswith("g++") is true.
    # arm-zephyr-eabi-g++ -> arm-zephyr-eabi-nm, etc.
    for compiler_name in ("clang++", "g++", "c++", "gcc"):
        if name.endswith(compiler_name):
            prefix = name[: -len(compiler_name)]
            candidate = prefix + suffix
            # A cross-compiler is often outside PATH; its binutils live next to it.
            if os.path.sep in compiler:
                adjacent = executable(str(Path(compiler).parent / candidate))
                if adjacent:
                    return adjacent
            # Do not accidentally use host binutils for a cross Clang or a
            # cross compiler whose basename has no target prefix.
            if prefix or allow_fallback:
                resolved = executable(candidate)
                if resolved:
                    return resolved
            break
    return executable(suffix) if allow_fallback else None


def load_case(case_dir: Path) -> dict:
    source = case_dir / "test.cpp"
    config_path = case_dir / "test.toml"
    config: dict = {}
    if config_path.exists():
        with config_path.open("rb") as stream:
            config = tomllib.load(stream)
    config.setdefault("action", "run")
    config.setdefault("toolchain", "host")
    config.setdefault("flags", [])
    config.setdefault("link_flags", [])
    config.setdefault("include_dirs", [])
    config.setdefault("sources", ["test.cpp"])
    config.setdefault("symbols", [])
    config.setdefault("symbols_absent", [])
    config.setdefault("map_patterns", [])
    config.setdefault("disassembly_patterns", [])
    config.setdefault("map", False)
    config.setdefault("timeout", 30)
    if config["action"] not in {"run", "compile", "link", "compile_fail"}:
        raise CaseError(f"{case_dir.name}: unsupported action {config['action']!r}")
    if config["toolchain"] not in {"host", "cross"}:
        raise CaseError(f"{case_dir.name}: unsupported toolchain {config['toolchain']!r}")
    if not source.is_file():
        raise CaseError(f"{case_dir.name}: missing {source}")
    for key in ("flags", "link_flags", "include_dirs", "sources", "symbols", "symbols_absent", "map_patterns", "disassembly_patterns"):
        if not isinstance(config[key], list) or not all(isinstance(item, str) for item in config[key]):
            raise CaseError(f"{case_dir.name}: {key} must be an array of strings")
    if not config["sources"]:
        raise CaseError(f"{case_dir.name}: sources must not be empty")
    if not isinstance(config["map"], bool):
        raise CaseError(f"{case_dir.name}: map must be a boolean")
    if not isinstance(config["timeout"], int) or config["timeout"] <= 0:
        raise CaseError(f"{case_dir.name}: timeout must be a positive integer")
    if "error_pattern" in config and not isinstance(config["error_pattern"], str):
        raise CaseError(f"{case_dir.name}: error_pattern must be a string")
    return config


def discover_cases() -> list[tuple[str, Path, dict]]:
    cases = []
    for case_dir in sorted(path for path in CASES_DIR.iterdir() if path.is_dir()):
        if (case_dir / "test.cpp").exists():
            cases.append((case_dir.name, case_dir, load_case(case_dir)))
    if not cases:
        raise CaseError(f"no test cases found below {CASES_DIR}")
    return cases


def run_command(command: list[str], cwd: Path, timeout: int, verbose: bool) -> subprocess.CompletedProcess:
    if verbose:
        emit_output("  " + shlex.join(command) + "\n")
    try:
        completed = subprocess.run(
            command,
            cwd=cwd,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=timeout,
            check=False,
        )
        return completed
    except subprocess.TimeoutExpired as error:
        output = error.stdout or ""
        if isinstance(output, bytes):
            output = output.decode(errors="replace")
        raise CaseError(f"command timed out after {timeout}s: {shlex.join(command)}\n{output}") from error
    except OSError as error:
        raise CaseError(f"could not execute {command[0]}: {error}") from error


def print_verbose_output(output: str, verbose: bool) -> None:
    """Print output only after the associated checks have succeeded."""
    if verbose and output:
        emit_output(output if output.endswith("\n") else output + "\n")


def write_log(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def check_patterns(label: str, text: str, patterns: list[str], should_match: bool = True) -> None:
    for pattern in patterns:
        try:
            matches = re.search(pattern, text, re.MULTILINE) is not None
        except re.error as error:
            raise CaseError(f"{label}: invalid regular expression {pattern!r}: {error}") from error
        if matches != should_match:
            expectation = "present" if should_match else "absent"
            raise CaseError(f"{label}: expected pattern {pattern!r} to be {expectation}\n{text}")


def execute_case(
    name: str,
    case_dir: Path,
    config: dict,
    env: dict[str, str],
    build_root: Path,
    verbose: bool,
    require_cross: bool,
) -> Result:
    toolchain = config["toolchain"]
    if toolchain == "host":
        compiler_value = env.get("ZBM_HOST_CXX") or env.get("CXX") or "c++"
    else:
        compiler_value = env.get("ZBM_CROSS_CXX", "")
    compiler = executable(compiler_value)
    if not compiler:
        if toolchain == "cross" and not compiler_value and not require_cross:
            return Result(name, "SKIP", "set ZBM_CROSS_CXX to enable cross tests")
        raise CaseError(f"{toolchain} compiler not found: {compiler_value or 'ZBM_CROSS_CXX is unset'}")

    action = config["action"]
    case_build = build_root / name
    case_build.mkdir(parents=True, exist_ok=True)
    sources = [str((case_dir / source).resolve()) for source in config["sources"]]
    for source in sources:
        if not Path(source).is_file():
            raise CaseError(f"{name}: missing source {source}")
    includes = [str(LIBRARY_DIR / "include")]
    includes.extend(str((case_dir / directory).resolve()) for directory in config["include_dirs"])
    include_args = [argument for directory in includes for argument in ("-I", directory)]
    flags = list(config["flags"])
    timeout = config["timeout"]
    log_path = case_build / "compiler.log"
    map_path = case_build / "test.map"

    # A compile-only case with several sources needs one -c/-o pair per
    # source. Link and run cases can compile and link all sources in one command.
    commands: list[tuple[Path, list[str]]] = []
    if action in {"compile", "compile_fail"}:
        for index, source in enumerate(sources):
            artifact = case_build / ("test.o" if len(sources) == 1 else f"test_{index}.o")
            command = [compiler, *flags, *include_args, "-c", source, "-o", str(artifact)]
            commands.append((artifact, command))
    else:
        artifact = case_build / ("test.elf" if toolchain == "cross" else "test")
        command = [compiler, *flags, *include_args, *sources]
        command.extend(config["link_flags"])
        if config["map"] or config["map_patterns"]:
            command.append(f"-Wl,-Map,{map_path}")
        command.extend(("-o", str(artifact)))
        commands.append((artifact, command))
    artifacts = [artifact for artifact, _ in commands]

    compiler_output = ""
    if action == "compile_fail":
        for _, command in commands:
            completed = run_command(command, case_dir, timeout, verbose)
            compiler_output += (completed.stdout or "") + "\n"
            write_log(log_path, compiler_output)
            if completed.returncode == 0:
                print_verbose_output(completed.stdout or "", verbose)
                continue
            if config.get("error_pattern"):
                check_patterns("compiler output", completed.stdout or "", [config["error_pattern"]])
            print_verbose_output(completed.stdout or "", verbose)
            return Result(name, "PASS", "expected compile failure")
        raise CaseError(f"{name}: compilation unexpectedly succeeded for all sources")

    for _, command in commands:
        completed = run_command(command, case_dir, timeout, verbose)
        compiler_output += (completed.stdout or "") + "\n"
        write_log(log_path, compiler_output)
        if completed.returncode != 0:
            raise CaseError(f"{name}: compilation/linking failed (see {log_path})\n{completed.stdout or ''}")
        print_verbose_output(completed.stdout or "", verbose)

    if action == "run":
        completed = run_command([str(artifacts[0])], case_dir, timeout, verbose)
        write_log(case_build / "run.log", completed.stdout or "")
        if completed.returncode != 0:
            raise CaseError(f"{name}: executable exited with {completed.returncode}\n{completed.stdout or ''}")
        print_verbose_output(completed.stdout or "", verbose)

    artifact_args = [str(artifact) for artifact in artifacts]
    if config["symbols"] or config["symbols_absent"]:
        nm_value = env.get("ZBM_NM") if toolchain == "host" else env.get("ZBM_CROSS_NM")
        nm = sibling_tool(compiler, "nm", nm_value, allow_fallback=toolchain == "host")
        if not nm:
            raise CaseError(f"{name}: nm not found; set ZBM_NM or ZBM_CROSS_NM")
        symbols = run_command([nm, "-C", *artifact_args], case_dir, timeout, verbose)
        write_log(case_build / "nm.log", symbols.stdout or "")
        if symbols.returncode != 0:
            raise CaseError(f"{name}: nm failed\n{symbols.stdout or ''}")
        check_patterns("symbols", symbols.stdout or "", config["symbols"])
        check_patterns("symbols", symbols.stdout or "", config["symbols_absent"], should_match=False)
        print_verbose_output(symbols.stdout or "", verbose)

    if config["map_patterns"]:
        if not map_path.is_file():
            raise CaseError(f"{name}: linker map was not produced: {map_path}")
        check_patterns("linker map", map_path.read_text(errors="replace"), config["map_patterns"])

    if config["disassembly_patterns"]:
        objdump_value = env.get("ZBM_OBJDUMP") if toolchain == "host" else env.get("ZBM_CROSS_OBJDUMP")
        objdump = sibling_tool(compiler, "objdump", objdump_value, allow_fallback=toolchain == "host")
        if not objdump:
            raise CaseError(f"{name}: objdump not found; set ZBM_OBJDUMP or ZBM_CROSS_OBJDUMP")
        disassembly = run_command([objdump, "-d", "-C", *artifact_args], case_dir, timeout, verbose)
        write_log(case_build / "objdump.log", disassembly.stdout or "")
        if disassembly.returncode != 0:
            raise CaseError(f"{name}: objdump failed\n{disassembly.stdout or ''}")
        check_patterns("disassembly", disassembly.stdout or "", config["disassembly_patterns"])
        print_verbose_output(disassembly.stdout or "", verbose)

    return Result(name, "PASS", action)


def execute_case_worker(
    name: str,
    case_dir: Path,
    config: dict,
    env: dict[str, str],
    build_root: Path,
    verbose: bool,
    require_cross: bool,
) -> Result:
    """Execute one case and capture its verbose output for the main thread."""
    _output_state.buffer = []
    try:
        result = execute_case(name, case_dir, config, env, build_root, verbose, require_cross)
    except CaseError as error:
        result = Result(name, "FAIL", str(error))
    result.verbose_output = "".join(_output_state.buffer)
    return result


def print_result(result: Result) -> None:
    if result.verbose_output:
        print(
            result.verbose_output,
            end="" if result.verbose_output.endswith("\n") else "\n",
            flush=True,
        )
    print(f"{result.status:4} {result.name}" + (f": {result.detail}" if result.detail else ""), flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--filter", help="only run case names matching this regular expression")
    parser.add_argument("--list", action="store_true", help="list discovered cases without running them")
    parser.add_argument("--verbose", "-v", action="store_true", help="print commands and captured output")
    parser.add_argument("--require-cross", action="store_true", help="fail instead of skipping when no cross compiler is configured")
    parser.add_argument(
        "--jobs", "-j",
        type=int,
        default=min(4, os.cpu_count() or 1),
        help="number of cases to run concurrently (default: %(default)s)",
    )
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be at least 1")

    try:
        env = environment()
        build_root = Path(env.get("ZBM_TEST_BUILD_DIR", str(DEFAULT_BUILD_DIR))).expanduser().resolve()
        cases = discover_cases()
        if args.filter:
            try:
                pattern = re.compile(args.filter)
            except re.error as error:
                parser.error(f"invalid --filter: {error}")
            cases = [case for case in cases if pattern.search(case[0])]
        if args.list:
            for name, _, config in cases:
                print(f"{name}: {config['toolchain']}/{config['action']}")
            return 0
        if not cases:
            print("No matching test cases.", file=sys.stderr)
            return 1

        results: list[Result] = []
        if args.jobs == 1:
            for name, case_dir, config in cases:
                result = execute_case_worker(name, case_dir, config, env, build_root, args.verbose, args.require_cross)
                results.append(result)
                print_result(result)
        else:
            with ThreadPoolExecutor(max_workers=args.jobs) as pool:
                futures = [
                    pool.submit(execute_case_worker, name, case_dir, config, env, build_root, args.verbose, args.require_cross)
                    for name, case_dir, config in cases
                ]
                for future in as_completed(futures):
                    result = future.result()
                    results.append(result)
                    print_result(result)

        passed = sum(result.status == "PASS" for result in results)
        skipped = sum(result.status == "SKIP" for result in results)
        failed = sum(result.status == "FAIL" for result in results)
        print(f"\n{passed} passed, {skipped} skipped, {failed} failed")
        return 1 if failed else 0
    except (CaseError, OSError, tomllib.TOMLDecodeError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
