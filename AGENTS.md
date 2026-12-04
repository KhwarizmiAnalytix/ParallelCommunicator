# ParallelCommunicator

Follow this file and `.augment/rules/` before editing. C++ rules apply only when working on C++.

Public headers live in `include/`, implementations in `src/`, and tests in `Testing/Cxx/`. Preserve the `xsigma` namespace. The only export macro is `PARALLEL_COMMUNICATOR_API`, from `include/common/parallel_communicator_export.h`. A header sets `PARALLEL_COMMUNICATOR_LIBRARY_<module>` around that include so a shared Windows build can export one library and import the others.

## Naming

- Use `snake_case` for new classes, functions, namespaces, and files.
- Use `snake_case_` for data members. Do not introduce an `m_` prefix.
- Prefer `kConstantName` for new constants unless the surrounding API already uses another form.
- Preserve public API names that are already snake_case. Do not rename `parallel_communicator` or `GetLocalProcessId`. MPI types are `mpi_controller`, `mpi_communicator`, `mpi_event_log`, `mpi_utilities`, and `mpi4py_communicator`.
- Enum type names stay in the existing style. New enumerators use `UPPER_SNAKE_CASE`.

## Build and test

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test
```

CMake and Bazel discover sources separately. Register a new test under `Testing/Cxx/` in both `Testing/Cxx/CMakeLists.txt` and `Testing/Cxx/BUILD.bazel`.

`Core/memory` and `Core/util` headers are not in this repository. Set `PARALLEL_COMMUNICATOR_XSIGMA_DIR` to the include root that provides them before expecting the libraries or the legacy tests to compile.

## CMake summary alignment

`message("  LABEL : value")` lines in `CMakeLists.txt` put the colon at character 24, counting the opening quote.

## Verification

For source or build changes, run the affected setup tests and configure both generators when they are installed. Report the commands, failures, and missing tools. Do not claim the C++ suite passed while `PARALLEL_COMMUNICATOR_XSIGMA_DIR` is unset.
