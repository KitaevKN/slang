# Repository Guidelines

## Project Structure & Module Organization

slang is a C++20 SystemVerilog compiler frontend and library. Public headers live in `include/slang/`; implementations in `source/` cover parsing, syntax, AST, analysis, and utilities. `tools/` contains the command-line driver and companion tools. Python bindings live in `bindings/`, with Python tests and examples in `pyslang/`. C++ tests reside in `tests/unittests/`, regression fixtures in `tests/regression/`, and benchmarks in `tests/benchmarks/`. See `docs/` and `examples/` for documentation and integration examples; `external/` holds third-party components.

## Build, Test, and Development Commands

Use CMake 3.28+, Python 3, and a C++20 compiler. Run from the repository root:

```sh
cmake -S . -B build -DSLANG_INCLUDE_TESTS=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/bin/slang path/to/design.sv
```

These configure an out-of-source build, compile targets, run tests, and analyze a SystemVerilog file. CMake may download dependencies during configuration. For CI-level warnings, inherit a suitable preset from `CMakePresets.json` in a local `CMakeUserPresets.json`, adjusting compiler paths as needed.

For Python changes, install and test in a virtual environment:

```sh
pip install '.[test]'
pytest pyslang/tests
```

## Coding Style & Naming Conventions

You must follow the project's existing coding style. Before implementing changes, inspect neighboring code and comparable implementations. Write code consistent with Mike Popoloski's established approach in this repository, matching naming, abstractions, control flow, error handling, and API design.

You must reuse existing modules, utilities, and abstractions whenever they provide the required functionality. Search for existing implementations before adding new ones; extend the appropriate module instead of duplicating logic or introducing a competing abstraction.

## Library Integration

New functionality must be a first-class part of the library, not an add-on layer. Integrate it into the appropriate existing subsystems and their normal execution paths, following established ownership, lifecycle, API, and diagnostic conventions. Extend core abstractions where needed instead of introducing wrappers, parallel infrastructure, or special-case entry points to bypass them. Include tests and documentation alongside the corresponding library features so the implementation is maintained as part of the library itself.

## Formatting & Generated Sources

Use four-space indentation, LF endings, and a final newline. C++ style follows LLVM conventions with a 100-column limit, lowerCamelCase functions and variables, and `#pragma once` headers. Follow neighboring code for type names and organization. Run `pre-commit run --all-files`; hooks apply clang-format, Ruff, and CMake formatting. Use `pre-commit install` to enable commit hooks.

Edit `scripts/syntax.txt` and `scripts/diagnostics.txt` for generated syntax and diagnostic definitions, then rebuild.

## Testing Guidelines

Add focused tests for behavior changes and bug fixes. C++ tests use Catch2 and descriptive cases in `*Tests.cpp`; Python tests use pytest with `test_*.py` files. Keep regression inputs and expected outputs under the relevant `tests/regression/` subdirectory. Run the relevant suite before submitting and update documentation when behavior changes.

## Commit & Pull Request Guidelines

Recent commits use concise imperative subjects, such as “Reject let instances as assignment targets.” Keep changes focused. PR descriptions should explain the problem, resulting behavior, linked issues, and validation performed. Discuss substantial changes before implementation. Follow `CONTRIBUTING.md`: disclose generative AI use in PR descriptions and personally review all generated code and text before requesting maintainer review.
