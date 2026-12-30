# Contributing

Thank you for your interest in contributing to CMermaid.

## Guidelines

- Keep the core library zero-dependency C99 compatible with `-std=c99 -Wall -Wextra -Wpedantic`.
- Keep `include/cmermaid.h` plain C99 and ASCII-only with a flat POD ABI.
- Add unit tests for every bug fix, parser edge case, or layout invariant in
  `tests/cmermaid_test.c` (and `tests/CMermaidSwiftTests/` when changing ABI
  surface).
- Run both CMake/CTest (ideally including ASan/UBSan) and SwiftPM tests before
  opening a pull request.
- Avoid regressions in the 120-node and 600-node benchmarks (`cmermaid_bench`).

## Building and Testing

### CMake

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMERMAID_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build --output-on-failure
./build/cmermaid_bench
```

### SwiftPM

```bash
swift test
```

## Licensing

By submitting a contribution, you agree that your contribution will be licensed
under the Mozilla Public License Version 2.0 (see [LICENSE](LICENSE)).
