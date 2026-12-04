# Contributing to ParallelCommunicator

## Building

```bash
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py build.test
```

C++ sources include XSigma headers that are not in this tree. Configure succeeds
without them. Pass `--xsigma-dir=<include-root>` (or
`-DPARALLEL_COMMUNICATOR_XSIGMA_DIR=`) before expecting the libraries to compile.
MPI is off unless you pass `--mpi=ON`.

## Before opening a PR

- Run `python3 -m unittest discover -s Testing/CMake -p 'test_*.py'` and the
  matching command under `Testing/Bazel`.
- For changes touching memory or object lifetime, build with a sanitizer:
  ```bash
  cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DPARALLEL_COMMUNICATOR_ENABLE_SANITIZER=ON -DPARALLEL_COMMUNICATOR_SANITIZER_TYPE=address
  cmake --build build-asan && ctest --test-dir build-asan --output-on-failure
  ```
- Add or update a test under `Testing/Cxx/` for behavior changes.
- Keep public CMake/Bazel option changes documented in `README.md`.

## Coverage locally

```bash
cmake -S . -B build-cov -G Ninja -DCMAKE_BUILD_TYPE=Debug -DPARALLEL_COMMUNICATOR_ENABLE_COVERAGE=ON
cmake --build build-cov
ctest --test-dir build-cov --output-on-failure
lcov --capture --directory build-cov --output-file coverage.info --ignore-errors mismatch,negative,gcov,source
lcov --remove coverage.info '*/ThirdParty/*' '*/Testing/*' '/usr/*' --ignore-errors unused --output-file coverage.info
genhtml coverage.info --output-directory coverage_html
```

CI runs the same steps (`.github/workflows/ci.yml`, `coverage` job) and uploads to Codecov.

## CI

Every PR runs: CMake build+test on Linux (gcc/clang × all backends), macOS, and Windows;
Bazel build+test and installed-package checks for every backend with static/shared
linkage; Linux/macOS Bazel Clang coverage; Clang ASan/UBSan; the coverage job above; and lintrunner
(`.github/workflows/lint.yml`: CLANGFORMAT, CMAKE, CMAKEFORMAT, EDITORCONFIG,
NEWLINE, CODESPELL on files changed against `main`). See
`.github/workflows/ci.yml`.

```bash
pip install lintrunner lint-tool
lintrunner init
lintrunner -a
lintrunner
```
