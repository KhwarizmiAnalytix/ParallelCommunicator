# Contributing to ParallelCommunicator

## Building

```bash
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py build.test
```

The default libraries do not need an external Core tree. MPI, Gloo, NCCL,
RCCL, and mpi4py stay off unless their options are on. Those backends
still need their own headers or SDKs.

```bash
python3 Scripts/setup.py config.build.test.gloo --build-dir build_ninja_gloo
```

## Before opening a PR

- Run `python3 -m unittest discover -s Testing/CMake -p 'test_*.py'` and the
  matching command under `Testing/Bazel`.
- For changes touching memory or object lifetime, build with a sanitizer:
  ```bash
  cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DPARALLEL_COMMUNICATOR_ENABLE_SANITIZER=ON -DPARALLEL_COMMUNICATOR_SANITIZER_TYPE=address
  cmake --build build-asan && ctest --test-dir build-asan --output-on-failure
  ```
- Add or update a test under `Testing/Cxx/` for behavior changes. Register
  CMake and Bazel when both apply.
- Keep public CMake/Bazel option changes documented in `README.md`.

## Coverage locally

```bash
python3 Scripts/setup.py config.build.test.coverage --build-dir build_ninja_cov
```

Or with CMake directly:

```bash
cmake -S . -B build-cov -G Ninja -DCMAKE_BUILD_TYPE=Debug -DPARALLEL_COMMUNICATOR_ENABLE_COVERAGE=ON
cmake --build build-cov
ctest --test-dir build-cov --output-on-failure
lcov --capture --directory build-cov --output-file coverage.info --ignore-errors mismatch,negative,gcov,source
lcov --remove coverage.info '*/ThirdParty/*' '*/Testing/*' '/usr/*' --ignore-errors unused --output-file coverage.info
genhtml coverage.info --output-directory coverage_html
```

Coverage is a local check. CI does not upload reports to Codecov yet;
`codecov.yml` is reserved for that wiring.

## CI

Every PR runs `.github/workflows/ci.yml`:

- Setup-helper unit tests on Ubuntu, macOS, and Windows
- Default CMake `config.build.test` (`--mpi=OFF`) on Ubuntu and macOS
- Gloo CMake `config.build.test.gloo` on Ubuntu
- gRPC and MPI CMake `config.build.test.grpc.mpi` on Ubuntu, including
  `TestGrpcRmi` and `TestGrpcRmiMpi`

NCCL, RCCL, sanitizers, Bazel, and Codecov upload are not in CI yet;
run those locally when the change needs them. NCCL and RCCL need a GPU.

```bash
pip install lintrunner lint-tool
lintrunner init
lintrunner -a
lintrunner
```
