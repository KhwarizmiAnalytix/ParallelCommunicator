# ParallelCommunicator

Follow this file and `.augment/rules/` before editing. C++ rules apply only when working on C++.

Public headers live in `include/`, implementations in `src/`, and tests in `Testing/Cxx/`. The namespace is `parallel_communicator`. The only export macro is `PARALLEL_COMMUNICATOR_API`, from `include/common/parallel_communicator_export.h`. A header sets `PARALLEL_COMMUNICATOR_LIBRARY_<module>` around that include so a shared Windows build can export one library and import the others.

## Naming

- Class names, file names, and function names must be `snake_case`. A class `local_communicator` lives in `local_communicator.h` and `local_communicator.cxx`, and its functions are `get_local_process_id`, not `GetLocalProcessId`.
- Use `snake_case` for namespaces as well.
- Use `snake_case_` for data members. Do not introduce an `m_` prefix.
- Prefer `kConstantName` for new constants unless the surrounding API already uses another form.
- Keep an existing `snake_case` public name. Do not rename `parallel_communicator`. MPI types stay `mpi_controller`, `mpi_communicator`, `mpi_event_log`, `mpi_utilities`, and `mpi4py_communicator`. Do not rename an existing public function in an unrelated edit.
- An enum type is `snake_case`. Its enumerators are `UPPER_SNAKE_CASE`, such as `SUCCESS` and `UNSUPPORTED_OPERATION`, not `Success` or `unsupported_operation`.

## Build and test

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test
```

CMake and Bazel discover sources separately. Register a new test under `Testing/Cxx/` in both `Testing/Cxx/CMakeLists.txt` and `Testing/Cxx/BUILD.bazel`.

Object lifetime, scalar type tags, and byte swapping live in `include/common/`. Do not add includes of an external `Core/` tree.

## CMake summary alignment

`message("  LABEL : value")` lines in `CMakeLists.txt` put the colon at character 24, counting the opening quote.

## Verification

For source or build changes, run the affected setup tests and configure both generators when they are installed. Report the commands, failures, and missing tools. Optional MPI and mpi4py backends still need those external headers and stay off unless the matching option is on.
