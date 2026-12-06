# ParallelCommunicator functionality

This file maps the sources in this repository. The public contract for new
work is the typed API under `include/parallel_communicator/`. A VTK-derived
controller stack remains only as the bridge under the optional MPI facade.

Sources live under `include/<module>/` and `src/<module>/`
(`parallel_communicator`, `core`, `system`, `mpi`, `mpi4py`). The
C++ namespace is `parallel_communicator`.

## Typed distribution API

`ParallelApi` is the surface new code should use. A `runtime` owns
initialization. Its `world()` returns a `communicator` with:

- `rank()`, `size()`, `get_backend()`, `get_capabilities()`, `buffer_space()`
- typed point-to-point: `send` / `receive` / `isend` / `ireceive`
- collectives: `broadcast`, `reduce`, `gather`, `all_gather`, `scatter`,
  `all_reduce`, `reduce_scatter`, `all_to_all`, each with an `i`-variant
- `barrier` / `ibarrier`, `split(color, key)`
- `request`: `test`, `wait`, `wait_for`, `cancel` (cancel may be unsupported)

`buffer_view<T>` is non-owning and carries a `memory_space`
(`HOST`, `PINNED_HOST`, `CUDA`, `HIP`). Each backend accepts one space:
HOST for local/MPI/Gloo, CUDA for NCCL, HIP for RCCL. Operations outside a
backend's `capabilities` return `status::UNSUPPORTED_OPERATION`.

| Backend | Runtime | Store / launch | Notes |
| --- | --- | --- | --- |
| Local | `local_runtime` | none | Single process |
| MPI | `mpi_runtime` | `mpiexec` | Facades the VTK-era `mpi_communicator` |
| Gloo | `gloo_runtime` | `local_store` or `tcp_store` | Fetched when enabled; macOS uses libuv transport |
| NCCL | `nccl_runtime` | store + CUDA device | No tagged p2p; SUM/PROD/MAX/MIN only |
| RCCL | `rccl_runtime` | store + HIP device | Same C API shape as NCCL |

`tcp_store` uses `ParallelSystem` sockets. Subgroups from Gloo/NCCL/RCCL
must be destroyed before the parent runtime.

`Examples/european_call.cxx` prices a European call on `local_runtime`,
and `european_call_mpi` does the same on `mpi_runtime`. Both are built
when `PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES` is ON. The pricing functions
live in `Examples/european_call.h`.

`traced_communicator` decorates any communicator and reports completed
operations to a sink. Optional adapters under
`include/parallel_communicator/adapters/` bridge sibling libraries
(Serialization, Memory, LinearAlgebra) when
`PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS` is ON.

## MPI bridge (VTK-era Core)

`ParallelCore` and `ParallelMPI` still ship so the typed MPI facade can
reuse native collectives and lifecycle. Prefer `mpi_runtime` for new code.

`parallel_multi_process_controller` is the process supervisor.
Subclasses implement `Initialize` / `Finalize`, `SingleMethodExecute`, and
`MultipleMethodExecute`. Remote method invocation (RMI) is a gRPC call
(`listen_rmi`, `connect_rmi`, `TriggerRMI`). `mpi_controller::Initialize`
exchanges host:port strings on the user communicator and does not duplicate
a communicator for RMI. The service is compiled when
`PARALLEL_COMMUNICATOR_ENABLE_GRPC` is ON. `CreateSubController` and
`PartitionController` split ranks. `Barrier` forwards to the communicator.

`parallel_communicator` (the legacy class) sends and receives arrays of the
scalar type tags and implements broadcast, gather, gatherv, scatter,
scatterv, all-gather, reduce, and all-reduce.

| Class | Role |
| --- | --- |
| `parallel_multi_process_controller` | Abstract process supervisor, RMI registry, sub-controllers |
| `parallel_communicator` | Abstract send/receive and collectives (void-array API) |
| `parallel_dummy_controller`, `parallel_dummy_communicator` | One-process stand-in for bridge code |
| `parallel_sub_communicator`, `parallel_process_group`, `parallel_sub_group` | Communication restricted to a subset of ranks |
| `parallel_process` | Object-oriented single method: the controller calls `Execute()` |
| `parallel_multi_process_stream` | Length-prefixed buffer for cross-rank values |

Removed from this tree (not required for distribution): DIY block
assignment and bounding boxes, the two-process socket controller pair,
`parallel_directory`, `parallel_system_tools`, `parallel_threaded_task_queue`,
`system_thread_messager`, and `system_socket_collection`.

### ParallelMPI

| Class | Role |
| --- | --- |
| `mpi_controller` | `MPI_Init` / `MPI_Finalize`, method launch, gRPC RMI endpoint exchange |
| `mpi_communicator` | Collectives and point-to-point on an `MPI_Comm` |
| `mpi_handles.h` | Opaque wrappers for `MPI_Comm` and requests |
| `mpi_utilities` | `print` / `synchronized_print` |
| `mpi_event_log` | MPI event timing (only when `mpe.h` is present) |

### ParallelMPI4Py

Optional. mpi4py converts an `mpi_communicator` to and from a Python
communicator. It stays off unless `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is ON.

### ParallelSystem

| Class | Role |
| --- | --- |
| `system_socket` | BSD socket: connect state, `Send`, blocking `Receive` |
| `system_client_socket` | Connect to `host:port` |
| `system_server_socket` | Listen and accept |
| `system_directory` | Open a directory, list entries, create, delete, rename |

The live in-tree client of the sockets is `tcp_store`.

## Name map (remaining VTK-derived types)

| ParallelCommunicator | VTK 9.7.2 | VTK location |
| --- | --- | --- |
| `parallel_communicator` | `vtkCommunicator` | `Parallel/Core` |
| `parallel_dummy_communicator` | `vtkDummyCommunicator` | `Parallel/Core` |
| `parallel_dummy_controller` | `vtkDummyController` | `Parallel/Core` |
| `parallel_multi_process_controller` | `vtkMultiProcessController` | `Parallel/Core` |
| `parallel_multi_process_stream` | `vtkMultiProcessStream` | `Parallel/Core` |
| `parallel_process` | `vtkProcess` | `Parallel/Core` |
| `parallel_process_group` | `vtkProcessGroup` | `Parallel/Core` |
| `parallel_sub_communicator` | `vtkSubCommunicator` | `Parallel/Core` |
| `parallel_sub_group` | `vtkSubGroup` | `Parallel/Core` |
| `mpi_communicator` | `vtkMPICommunicator` | `Parallel/MPI` |
| `mpi_controller` | `vtkMPIController` | `Parallel/MPI` |
| `mpi_event_log` | `vtkMPIEventLog` | `Parallel/MPI` |
| `mpi_utilities` | `vtkMPIUtilities` | `Parallel/MPI` |
| `mpi4py_communicator` | `vtkMPI4PyCommunicator` | `Parallel/MPI4Py` |
| `system_socket` | `vtkSocket` | `Common/System` |
| `system_client_socket` | `vtkClientSocket` | `Common/System` |
| `system_server_socket` | `vtkServerSocket` | `Common/System` |
| `system_directory` | `vtkDirectory` | `Common/System` |

## What the port dropped

These gaps relative to VTK 9.7.2 come from dropping the visualization data
model, not from a partial collective implementation.

- Dataset / image / multi-block traffic on the communicator is compiled out
  (commented signatures remain in `parallel_communicator.h`).
- DIY block assignment, bounding boxes, and ghost-cell exchange were not kept.
- Controller partition helpers added in later VTK
  (`PartitionControllerByCount`, and similar) are absent.
- `vtkPExecutableRunner` / `vtkExecutableRunner` have no counterpart.
- Stream serialization of VTK arrays is absent.
- The socket-pair controller, parallel directory helpers, in-process task
  queue, socket collection, and thread messager were removed from this tree.

## Tests that document intended behavior

| Location | What it exercises |
| --- | --- |
| `Testing/Cxx/TestCommunicatorConformance.cxx` | Typed local communicator |
| `Testing/Cxx/TestCommunicatorConformanceGloo.cxx` | Typed Gloo (CMake, Gloo ON) |
| `Testing/Cxx/TestCommunicatorConformanceMpi.cxx` | Typed MPI (CMake, MPI ON) |
| `Testing/Cxx/TestStore.cxx` | `local_store` and `tcp_store` |
| `Testing/Cxx/TestTracedCommunicator.cxx` | Trace decorator |
| `Testing/Cxx/TestDirectory.cxx` | Local directory API |
| `Testing/Cxx/TestUnsignedIntScalarTag.cxx` | Legacy void-array unsigned-int tag |
| `Testing/Cxx/MPIController.cxx`, `ExerciseMultiProcessController.cxx` | MPI bridge collectives |
| `Testing/Cxx/TestNonBlockingCommunication.cxx` | Non-blocking MPI bridge |
| `Testing/Cxx/TestProcess.cxx` | `parallel_process` |
| `Testing/Python/TestParallelNumpy.py` | mpi4py bridge; largely commented out |

## Reading the tree

Match new distributed code to the typed `communicator` and a concrete
`runtime`. Treat the VTK-era controller and void-array API as the MPI
bridge only. Commented `data_object` methods document the VTK original and
are not a live surface.

Upstream VTK references (tag `v9.7.2`):

- `Parallel/Core`, `Parallel/MPI`, `Parallel/MPI4Py` in
  [gitlab.kitware.com/vtk/vtk](https://gitlab.kitware.com/vtk/vtk/-/tree/v9.7.2/Parallel)
- `Common/System` for sockets and directories
