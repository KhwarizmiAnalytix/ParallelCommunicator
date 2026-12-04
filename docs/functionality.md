# ParallelCommunicator functionality

This file is the class-by-class map of the sources in this repository, and how they differ from VTK 9.7.2. The contract for pricing code is in the [README](../README.md): send pricing objects and numeric arrays, not images or meshes. Those sources now live under `include/<module>/` and `src/<module>/` (`core`, `system`, `mpi`, `diy`, `mpi4py`) instead of the old module directories.

`Library/` in PRETORIAN is the quantitative system: dates, market data, instruments, analytics, PDEs, random numbers, and the shared-memory runtime. `Parallel/` is the distributed-process runtime. It was ported from the Visualization Toolkit (VTK) and renamed into the XSIGMA module system. It does not price instruments. It moves bytes, ranks, and callbacks between processes, and it supplies the sockets and filesystem primitives those processes use.

Shared-memory parallelism is not in `Parallel/`. It lives in `Library/Core/SMP` (`tools`, with Sequential, TBB, OpenMP, and `std::thread` backends, plus `threaded_task_queue` and `threaded_callback_queue`). That split matches VTK: `vtkSMPTools` sits in `Common/Core`, while the process model sits in the `Parallel` kit.

Comparison baseline: **VTK 9.7.2** (tagged 5 November 2026, the current stable release on [vtk.org/download](https://vtk.org/download/)). The `Parallel/Core`, `Parallel/DIY`, `Parallel/MPI`, `Parallel/MPI4Py`, and `Common/System` file lists are the same as in VTK 9.6.2. VTK’s visualization filters (`Filters/Parallel`, `IO/Parallel*`, `Rendering/Parallel`, and similar) were not ported. PRETORIAN has no mesh, image, or rendering data model for them to operate on.

## How the two trees fit together

```text
Library/                         Parallel/
  Analytics/  pricing, calibration  Core/      controllers, communicators
  Core/       objects, memory, SMP  MPI/       MPI backend
  Date/       calendars             DIY/       DIY assigner and bounds helpers
  Engine/     curve calibration     MPI4Py/    mpi4py bridge (Python wraps only)
  Instrument/ trade representation  System/    sockets and directories
  Market/     curves and surfaces              (VTK keeps this in Common/System)
  Math/       numerics
  PDE/        grid schemes
  Random/     generators
  Serialization/
  Util/
  Vectorization/
```

`XSIGMA::ParallelCore` depends on `XSIGMA::Core` and, privately, on `XSIGMA::System`. `XSIGMA::ParallelMPI` depends on Core, System, ParallelCore, and the bundled MPI package. `XSIGMA::ParallelDIY` depends on Core, System, ParallelCore, and DIY2, and may use ParallelMPI. `XSIGMA::ParallelMPI4Py` is built only when `XSIGMA_WRAP_PYTHON` is on. The root `CMakeLists.txt` adds `Parallel/` as a source directory and links `XSIGMA::ParallelMPI` when that module is enabled.

CMake group flags follow VTK: `XSIGMA_MODULE_ENABLE_<Module>=WANT` or `DONT_WANT`. MPI support itself is `XSIGMA_USE_MPI` (default off). See `Documentation/dev/build.md`.

## What Parallel does

Every concrete backend implements the same two abstractions.

`parallel_multi_process_controller` is the process supervisor. Subclasses implement `Initialize` / `Finalize` (including the “already initialized outside XSIGMA” overloads), `SingleMethodExecute`, and `MultipleMethodExecute`. The base class tracks the process count and the local rank, keeps a global controller, and registers remote method invocations (RMIs). An RMI is a tagged callback on another rank: `AddRMI` / `TriggerRMI`, with a second, internal communicator so RMI traffic does not collide with user messages. Triggering can walk a binary tree with send/receive (the socket-friendly path) or broadcast (`BroadcastTriggerRMI`). Mixing the two modes inside one controller is invalid. `CreateSubController` builds a controller for a `parallel_process_group`. `PartitionController` splits ranks by a color and a key, the same idea as `MPI_Comm_split`. `Barrier` forwards to the communicator.

`parallel_communicator` is the message layer the controller exposes through `GetCommunicator()`. User code is expected to communicate through that object. It sends and receives arrays of the XSIGMA scalar types, and it implements the collectives those arrays need: broadcast, gather, gatherv, scatter, scatterv, all-gather, reduce, and all-reduce. Reductions cover min, max, sum, product, and the logical and bitwise and/or/xor operations, plus a user `Operation` whose `Function` writes `A op B` into `B` and whose `Commutative` reports whether the operator commutes. Collective tags are fixed (`BROADCAST_TAG` = 10 through `BARRIER_TAG` = 16). Ranks must share one `int64_t` width; mixed `xsigmaIdType` widths are unsupported.

`parallel_multi_process_stream` packs values whose size is not known by the receiver: scalars, strings, and arrays, then the communicator sends the packed buffer. Stream operators and `Push` / `Pop` on the same stream are not interchangeable.

### Parallel/Core — `XSIGMA::ParallelCore`

| Class | Role |
| --- | --- |
| `parallel_multi_process_controller` | Abstract process supervisor, RMI registry, sub-controllers |
| `parallel_communicator` | Abstract send/receive and collectives |
| `parallel_dummy_controller`, `parallel_dummy_communicator` | One-process stand-in so serial code can call the same API |
| `parallel_socket_controller`, `parallel_socket_communicator` | Two-process client/server over TCP. A hash of the communicator source is generated at build time and checked so both ends run the same protocol |
| `parallel_sub_communicator`, `parallel_process_group`, `parallel_sub_group` | Communication restricted to a subset of ranks. `parallel_sub_group` is the collective implementation used when the full communicator’s collectives are not available |
| `parallel_process` | Object-oriented single method: the controller calls `Execute()` |
| `parallel_directory`, `parallel_system_tools` | Directory listing and filesystem queries gathered across ranks |
| `parallel_multi_process_stream` | Length-prefixed buffer for cross-rank values |
| `parallel_threaded_task_queue` | In-process queue. `Push` returns immediately; `Pop` / `TryPop` collect results. `strict_ordering`, `buffer_size`, and `max_concurrent_tasks` control drop and concurrency behavior |
| `bounding_box` | Axis-aligned box used by the DIY helpers |

The socket controller is the non-MPI path: one process listens, the other connects, and RMI plus array traffic go through `XSIGMA::System` sockets.

### Parallel/MPI — `XSIGMA::ParallelMPI`

| Class | Role |
| --- | --- |
| `mpi_controller` | `MPI_Init` / `MPI_Finalize`, single- and multiple-method launch, duplicate communicator for RMIs so user tags and internal tags do not interfere |
| `mpi_communicator` | Collectives and point-to-point on an `MPI_Comm`, including non-blocking requests (`mpi_communicator_opaque_request`) |
| `mpi_handles.h` | Opaque wrappers for `MPI_Comm`, requests, receive bookkeeping, and file handles |
| `mpi_utilities` | `print` and `synchronized_print` so ranks do not interleave console output |
| `mpi_event_log` | MPI event timing log |

`Initialize` must be called once, by every rank, before any MPI traffic. Controllers created afterwards pick up the existing ranks. `Finalize` must run before the process exits if this controller performed the init. `CreateSubController` duplicates the user communicator and gives the duplicate a new MPI context.

### Parallel/DIY — `XSIGMA::ParallelDIY`

DIY2 is the block-decomposition library VTK uses for distributed filters. This module keeps a thin adapter, and the module is compiled with `DIY_NO_THREADS`.

`diy_utilities` initializes MPI when a DIY caller forgot to, converts a `parallel_multi_process_controller` into a `diy::mpi::communicator`, all-reduces a `bounding_box`, broadcasts a vector of boxes, and converts boxes to and from `diy::ContinuousBounds`. That conversion narrows `double` bounds to DIY’s `float` bounds. `Save` / `Load` for dataset pointers are empty templates. The dataset serialization that VTK fills in was not brought over.

`diy_explicit_assigner` is a `diy::StaticAssigner` for the case where each rank owns an arbitrary number of blocks, rather than a round-robin or equal split. It can pad the global block count to a power of two.

`diy_utilities_cleanup` finalizes an MPI controller that this module itself created.

### Parallel/MPI4Py — `XSIGMA::ParallelMPI4Py`

`mpi4py_communicator` converts an `mpi_communicator` to an mpi4py communicator (`convert_to_python`) and the other way (`convert_from_python`). It exists so wrapped Python and native MPI ranks can share one communicator. The module is excluded unless Python wrapping is on.

### Parallel/System — `XSIGMA::System`

VTK calls this module `VTK::CommonSystem` and stores it under `Common/System`. PRETORIAN keeps the same classes under `Parallel/System` because their only in-tree clients are the socket controller and the parallel directory helpers. The module description is still “Filesystem and networking support”. It links `Threads::Threads` and `wsock32` on Windows.

| Class | Role |
| --- | --- |
| `system_socket` | BSD socket: connect state, `Send`, blocking `Receive` |
| `system_client_socket` | Connect to `host:port` |
| `system_server_socket` | Listen and accept, producing a client socket |
| `system_directory` | Open a directory, list entries, create, delete, and rename |
| `system_thread_messager` | Block one thread until another calls `SendWakeMessage` (pthreads or Windows) |
| `system_socket_collection` | Present on disk, **not** added to the module. The class list in `Parallel/System/CMakeLists.txt` comments it out |

Socket feature tests (`XSIGMA_HAVE_GETSOCKNAME_WITH_SOCKLEN_T`, `XSIGMA_HAVE_SO_REUSEADDR`, `XSIGMA_SOCKET_FAKE_API`) mirror VTK’s `vtkTestSocketFeatures`.

## Name map

The port kept VTK’s types and renamed them. Core types mostly became `snake_case`. MPI types kept an `xsigma` prefix and the original VTK camel case.

| PRETORIAN | VTK 9.7.2 | VTK location |
| --- | --- | --- |
| `parallel_communicator` | `vtkCommunicator` | `Parallel/Core` |
| `parallel_dummy_communicator` | `vtkDummyCommunicator` | `Parallel/Core` |
| `parallel_dummy_controller` | `vtkDummyController` | `Parallel/Core` |
| `parallel_multi_process_controller` | `vtkMultiProcessController` | `Parallel/Core` |
| `parallel_multi_process_stream` | `vtkMultiProcessStream` | `Parallel/Core` |
| `parallel_directory` | `vtkPDirectory` | `Parallel/Core` |
| `parallel_process` | `vtkProcess` | `Parallel/Core` |
| `parallel_process_group` | `vtkProcessGroup` | `Parallel/Core` |
| `parallel_system_tools` | `vtkPSystemTools` | `Parallel/Core` |
| `parallel_socket_communicator` | `vtkSocketCommunicator` | `Parallel/Core` |
| `parallel_socket_controller` | `vtkSocketController` | `Parallel/Core` |
| `parallel_sub_communicator` | `vtkSubCommunicator` | `Parallel/Core` |
| `parallel_sub_group` | `vtkSubGroup` | `Parallel/Core` |
| `parallel_threaded_task_queue` | removed from `Parallel/Core`; shared-memory queues live with SMP | `Common/Core` (`vtkThreadedCallbackQueue`) |
| `bounding_box` | `vtkBoundingBox` | `Common/DataModel` |
| `mpi_communicator` | `vtkMPICommunicator` | `Parallel/MPI` |
| `mpi_controller` | `vtkMPIController` | `Parallel/MPI` |
| `mpi_event_log` | `vtkMPIEventLog` | `Parallel/MPI` |
| `mpi_utilities` | `vtkMPIUtilities` | `Parallel/MPI` |
| `diy_utilities` | `vtkDIYUtilities` | `Parallel/DIY` |
| `diy_explicit_assigner` | `vtkDIYExplicitAssigner` | `Parallel/DIY` |
| `mpi4py_communicator` | `vtkMPI4PyCommunicator` | `Parallel/MPI4Py` |
| `system_socket` | `vtkSocket` | `Common/System` |
| `system_client_socket` | `vtkClientSocket` | `Common/System` |
| `system_server_socket` | `vtkServerSocket` | `Common/System` |
| `system_directory` | `vtkDirectory` | `Common/System` |
| `system_thread_messager` | `vtkThreadMessager` (removed from current VTK `Common/System`) | historical `Common/System` |
| `Library/Core/SMP/tools` | `vtkSMPTools` | `Common/Core` |

## What the port dropped or froze

These are the functional gaps relative to VTK 9.7.2. They are consequences of dropping the visualization data model, not of a partial MPI implementation. Array collectives, non-blocking MPI, RMI, socket client/server, and sub-communicators are present.

**Dataset traffic on the communicator is compiled out.** `parallel_communicator.h` still contains the VTK method signatures, commented, for `xsigmaDataObject`, `xsigmaDataArray`, `xsigmaDataSet`, `xsigmaImageData`, and `xsigmaMultiBlockDataSet`: `Send`, `Receive`, `Broadcast`, `Gather`, `GatherV`, `Scatter`, `AllGather`, `Reduce`, `AllReduce`, and `MarshalDataObject`. Scalar and raw-array overloads are the live API. Anything that needs to move a curve, a surface, or a grid has to pack it into a `parallel_multi_process_stream` or a typed array first.

**`vtkFieldDataSerializer` was not added to the module.** `Parallel/Core/Testing/Cxx/TestFieldDataSerialization.cxx` still includes `field_data_serializer.h` and calls `field_data_serializer::Serialize`. That header is not in the tree, and the class is not in `Parallel/Core/CMakeLists.txt`. VTK 9.7.2 still builds `vtkFieldDataSerializer`.

**DIY dataset exchange and ghost cells are absent.** VTK’s `Parallel/DIY` also contains `vtkDIYDataExchanger`, `vtkDIYGhostUtilities` (`.h` / `.cxx` / `.txx`), and `vtkDIYUtilities.txx`. Those classes move `vtkDataSet` blocks and build ghost layers. The local `diy_utilities::Save` / `Load` templates are empty, and the DIY serialization specializations under them are commented out. `DIY_NO_THREADS` is forced. What remains is communicator conversion, explicit block assignment, and bounding-box reductions.

**Controller partitioning helpers added in later VTK are absent.** VTK’s `vtkMultiProcessController` adds `PartitionControllerByCount`, `ApportionGroupSlots`, `BlockDistribute`, and `PartitionNodesLPT`. None of those symbols exist under `Parallel/`. `PartitionController(color, key)` and `CreateSubController` are the split operations that were ported.

**Multi-process command execution is absent.** VTK 9.6 added `vtkPExecutableRunner` in `Parallel/Core` and `vtkExecutableRunner` in `Common/System`. Neither has a counterpart here. `vtkPExecutableRunner` chooses which rank runs a command; `vtkExecutableRunner` runs it on every rank.

**Stream serialization of VTK arrays is absent.** VTK 9.6 added `vtkMultiProcessStreamSerialization.h` and taught `vtkMultiProcessStream` to carry `vtkDataArray` and `vtkStringArray`. `parallel_multi_process_stream` still streams scalars, strings, and C arrays.

**Socket collection is not in the library.** `system_socket_collection` matches `vtkSocketCollection`, but the System module does not compile it. VTK 9.7.2 does.

**`system_thread_messager` is older than current VTK.** VTK 9.7.2’s `Common/System` no longer ships `vtkThreadMessager`. The local class still blocks a thread on pthreads or Windows until `SendWakeMessage`.

**`bounding_box` was filed under Parallel instead of a data-model module.** VTK’s `vtkBoundingBox` belongs to `Common/DataModel` and is used across filters. Here the only consumer in this tree is DIY bounds exchange, so the class was placed in `ParallelCore`.

**Threaded queues exist twice.** `parallel_threaded_task_queue` is still a `ParallelCore` template, which is where an older VTK kept `vtkThreadedTaskQueue`. Current VTK moved that work to `vtkThreadedCallbackQueue` in `Common/Core`. `Library/Core/SMP` already contains `threaded_task_queue` and `threaded_callback_queue` for the same in-process job. New shared-memory work belongs next to SMP. The Parallel copy is the distributed-tree leftover.

**MPI module dependencies that need the visualization stack are commented out.** `Parallel/MPI/xsigma.module` lists `CommonDataModel`, `FiltersParallel`, `IOParallel`, imaging, and rendering test dependencies, all commented. `Parallel/DIY/xsigma.module` likewise comments `CommonDataModel`, `FiltersGeneral`, and `IOXML`.

## What both sides still share

The control flow is the VTK one.

1. Build a controller: `parallel_dummy_controller` for one process, `parallel_socket_controller` for a TCP pair, or `mpi_controller` under `mpiexec`.
2. `Initialize(&argc, &argv)` on every process. Pass the real `argc`/`argv` addresses so an MPI implementation can strip its own arguments.
3. Either `SetSingleMethod` / `SetSingleProcessObject` and `SingleMethodExecute`, or `SetMultipleMethod(rank, fn, data)` and `MultipleMethodExecute`.
4. Inside the method, call `GetCommunicator()` and use `Send` / `Receive` or a collective. For variable-length payloads, fill a `parallel_multi_process_stream` and send that.
5. For a callback on another rank, `AddRMI` on the receiver and `TriggerRMI` on the sender. Use one RMI mode for the whole controller.
6. `Finalize` on every process that initialized MPI.

`GetGlobalController()` returns the controller for this process after launch. Sub-controllers are collective: every rank in the parent controller must call `CreateSubController` or `PartitionController`, and ranks that are not members receive null.

Scalar collectives are usable from quantitative code today: summing exposures, gathering per-rank samples, broadcasting a calibrated parameter vector. They are not a distributed pricing engine. Nothing in `Library/Analytics`, `Library/Engine`, or `Library/Market` is wired to a controller. `Library/Core/SMP/tools` is the parallelism those libraries can call without an MPI launch.

## Tests that document the intended behavior

| Location | What it exercises |
| --- | --- |
| `Parallel/Core/Testing/Cxx/TestThreadedTaskQueue.cxx` | In-process task queue |
| `Parallel/Core/Testing/Cxx/TestSocketCommunicator.cxx` | TCP controller, launched as two processes by CTest |
| `Parallel/MPI/Testing/Cxx/MPIController.cxx`, `ExerciseMultiProcessController.cxx` | MPI controller, collectives, custom reductions |
| `Parallel/MPI/Testing/Cxx/TestNonBlockingCommunication.cxx` | Non-blocking MPI |
| `Parallel/MPI/Testing/Cxx/TestProcess.cxx` | `parallel_process` |
| `Parallel/MPI/Testing/Cxx/PDirectory.cxx`, `PSystemTools.cxx` | Parallel directory and filesystem helpers |
| `Parallel/System/Testing/Cxx/TestDirectory.cxx` | Local directory API |
| `Parallel/MPI4Py/Testing/Python/TestParallelNumpy.py` | mpi4py bridge; the body is largely commented out |
| `Parallel/Core/Testing/Cxx/TestFieldDataSerialization.cxx` | Expects `field_data_serializer`, which is not part of the module |

Examples under `Examples/ParallelProcessing/Generic/Cxx` (`ParallelIso`, `TaskParallelism`) still follow the VTK pipeline-parallel samples and reference rendering types this tree does not build.

## Reading the port

Treat `parallel_multi_process_controller` and `parallel_communicator` as the stable surface, and treat commented `xsigmaDataObject` methods as documentation of the VTK original. Match new distributed code to the scalar and stream overloads. Match new threaded loops to `Library/Core/SMP`, which is the counterpart of VTK’s SMP tools, rather than to `parallel_threaded_task_queue`.

Upstream references, all at tag `v9.7.2`:

- `Parallel/Core`, `Parallel/MPI`, `Parallel/DIY`, `Parallel/MPI4Py` in [gitlab.kitware.com/vtk/vtk](https://gitlab.kitware.com/vtk/vtk/-/tree/v9.7.2/Parallel)
- `Common/System` for sockets and directories
- `Common/Core` for `vtkSMPTools` and `vtkThreadedCallbackQueue`
- Release notes: [VTK 9.7](https://docs.vtk.org/en/latest/release_details/9.7.html) and [VTK 9.6](https://docs.vtk.org/en/v9.6.2/release_details/9.6.html) (`vtkPExecutableRunner`, `vtkMultiProcessStream` array support, DIY ghost-array fixes)
