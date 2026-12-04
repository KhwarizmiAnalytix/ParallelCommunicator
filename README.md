# ParallelCommunicator

ParallelCommunicator is a C++ library for exchanging values between separate processes. One process holds data; the others receive it, send a reply, or combine arrays. The payload is a scalar, a typed array, or a length-prefixed stream. It is not a shared-memory thread pool, and it does not move images, meshes, or volumes.

The same controller API runs on three backends:

| Backend | Class | When to use it |
| --- | --- | --- |
| MPI | `mpi_controller` | Any number of ranks, launched with `mpiexec` |
| TCP | `parallel_socket_controller` | Exactly two processes, no MPI |
| Dummy | `parallel_dummy_controller` | One process, so the same call sites work with no launch |

User code talks to a `parallel_multi_process_controller`. That object starts the ranks, runs a function on every rank or a different function per rank, and exposes a `parallel_communicator` for the actual messages. Remote callbacks go through a second, internal communicator so they do not collide with user tags.

## What it is for

Use it when work is already split across processes and those processes need to:

- send or receive an array whose length both sides know
- pack scalars, strings, and arrays whose size the receiver does not know, then send that buffer once
- broadcast one rank's buffer to every other rank
- gather per-rank arrays onto one rank, or all-gather them onto every rank
- scatter one rank's buffer out to the others, including variable lengths (`GatherV`, `ScatterV`)
- reduce arrays with min, max, sum, product, logical or bitwise and/or/xor, or a user operation
- wait until every rank in the group has reached the same point (`Barrier`)
- invoke a registered callback on another rank and pass it a byte argument (remote method invocation)
- split the ranks into a subset and keep talking only inside that subset
- run the same source with one process during development and with MPI or a socket pair in production

In-process queues and shared-memory loops are a different problem. `parallel_threaded_task_queue` is an in-process leftover in this tree. New threaded work does not belong on the controller.

## Layout

Headers live in `include/`, implementations in `src/`, and tests in `Testing/`. The CMake package name is `ParallelCommunicator`.

| Directory | Target | What it provides |
| --- | --- | --- |
| `include/core/`, `src/core/` | `ParallelCommunicator::ParallelCore` | Controller, communicator, stream, subgroups, socket pair, dummy backend, bounding box |
| `include/mpi/`, `src/mpi/` | `ParallelCommunicator::ParallelMPI` | MPI controller and communicator, non-blocking requests, synchronized printing, event log. Built when `PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON |
| `include/system/`, `src/system/` | `ParallelCommunicator::ParallelSystem` | BSD sockets and directories used by the TCP backend |
| `include/mpi4py/`, `src/mpi4py/` | `ParallelCommunicator::ParallelMPI4Py` | Convert an MPI communicator to and from mpi4py. Built when `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is ON |
| `include/diy/`, `src/diy/` | `ParallelCommunicator::ParallelDIY` | Block-assignment and bounding-box helpers. Not a data-exchange path. Built when `PARALLEL_COMMUNICATOR_ENABLE_DIY` is ON |
| `include/common/` | all of the libraries | Export macro, `base_object`, scalar type tags, and byte swapping |

## Build

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test
```

### CMake options

| Cache variable | Default | Role |
| --- | --- | --- |
| `PARALLEL_COMMUNICATOR_CXX_STANDARD` | `20` | `17`, `20`, or `23` |
| `PARALLEL_COMMUNICATOR_ENABLE_TESTING` | `ON` | Register `Testing/Cxx` |
| `PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES` | `OFF` | Build `examples/monte_carlo` |
| `PARALLEL_COMMUNICATOR_ENABLE_MPI` | `OFF` | Build `ParallelMPI` |
| `PARALLEL_COMMUNICATOR_ENABLE_DIY` | `OFF` | Build `ParallelDIY` |
| `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` | `OFF` | Build `ParallelMPI4Py` |
| `PARALLEL_COMMUNICATOR_ENABLE_SANITIZER` | `OFF` | Address, undefined, thread, memory, or leak |
| `PARALLEL_COMMUNICATOR_ENABLE_COVERAGE` | `OFF` | Coverage instrumentation |
| `PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY` | `OFF` | clang-tidy during the build |
| `PARALLEL_COMMUNICATOR_ENABLE_IWYU` | `OFF` | include-what-you-use |
| `PARALLEL_COMMUNICATOR_LTO_MODE` | compiler default | `off`, `thin`, `full`, `ipo`, or `auto` |

### Bazel flags

| Define | Default | Role |
| --- | --- | --- |
| `parallel_communicator_cxx_standard` | `20` | `17`, `20`, or `23` |
| `build_shared_libs` | false | Shared library output |
| `parallel_communicator_enable_mpi` | false | Reserved for the MPI target |

Everything lives in namespace `parallel_communicator`. Controllers and communicators are reference-counted `base_object`s created with `New()`.

## Control flow

Every rank runs the same program. The controller decides which function body runs where.

1. Construct the concrete controller and call `Initialize` on every rank. For MPI, pass the addresses of `argc` and `argv` so the MPI library can strip its own arguments. `Initialize` runs once per process. Controllers created afterwards pick up the existing ranks.
2. Either set one function for every rank, or set one function per rank.
3. Call `SingleMethodExecute` or `MultipleMethodExecute`. These return when every rank has finished its function. The socket controller does not launch functions; the two processes are already running. See [TCP pair](#tcp-pair).
4. Inside the function, call `GetCommunicator()` and send, receive, or run a collective. `GetLocalProcessId()` is this rank. `GetNumberOfProcesses()` is the size of the group.
5. `GetGlobalController()` returns the controller for this process after launch. Prefer the pointer passed into the process function.
6. Call `Finalize` on every rank that initialized MPI. Pass the external-finalization overload when this process did not call `MPI_Init`. The dummy and socket controllers' `Finalize` does nothing.

```cpp
#include "mpi_controller.h"

#include <memory>

static void Run(parallel_communicator::parallel_multi_process_controller* controller, void*)
{
    const int rank = controller->GetLocalProcessId();
    const int size = controller->GetNumberOfProcesses();
    parallel_communicator::parallel_communicator* comm = controller->GetCommunicator();

    double value = static_cast<double>(rank);
    double sum = 0.0;
    comm->AllReduce(&value, &sum, 1, parallel_communicator::parallel_communicator::SUM_OP);
    // every rank now holds the sum of the ranks
    (void)size;
}

int main(int argc, char** argv)
{
    auto controller = std::shared_ptr<parallel_communicator::mpi_controller>(
        parallel_communicator::mpi_controller::New(),
        parallel_communicator::detail::release<parallel_communicator::mpi_controller>);
    controller->Initialize(&argc, &argv);
    controller->SetSingleMethod(Run, nullptr);
    controller->SingleMethodExecute();
    controller->Finalize();
    return 0;
}
```

Launch that program with `mpiexec -n N`.

`SetMultipleMethod(index, function, data)` registers a different function for rank `index`. Every rank must be given a method before `MultipleMethodExecute`. On the dummy controller only method 0 runs, because there is only one process.

`parallel_process` is the object form of the single method. Subclass it, implement `Execute()`, and pass the instance to `SetSingleProcessObject`. The controller sets `GetController()` before calling `Execute()`. Read `GetReturnValue()` after `SingleMethodExecute` returns.

## Messages

Call the communicator. The controller also forwards `Send`, `Receive`, `Broadcast`, and the other collectives, but the communicator is the supported surface.

`Send` and `Receive` are blocking and matched by `(remote rank, tag)`. A send on rank A with tag T is received on rank B by a receive that names A and T. Use `parallel_multi_process_controller::ANY_SOURCE` (`-1`) when the receiver does not know which rank will send.

User tags must be greater than 100. Tags 1 through 4 belong to remote method invocation (`RMI_TAG`, `RMI_ARG_TAG`, `BREAK_RMI_TAG`, `XML_WRITER_DATA_INFO`). Tags 10 through 16 belong to the collectives (`BROADCAST_TAG` through `BARRIER_TAG`). Reusing those tags for application traffic corrupts the controller's own messages.

`Receive` takes the maximum number of values the buffer can hold. If the incoming message is longer, the receive fails. After a successful receive, `GetCount()` is the number of values actually stored.

Scalar overloads exist for `int`, `unsigned int`, `short`, `unsigned short`, `long`, `unsigned long`, `char`, `unsigned char`, `signed char`, `float`, `double`, `long long`, and `unsigned long long`. Lengths are counts of values, not bytes. The return value is `1` when the transfer completes and `0` when it does not.

```cpp
constexpr int kTag = 200;
parallel_communicator::parallel_communicator* comm = controller->GetCommunicator();

if (controller->GetLocalProcessId() == 0)
{
    double values[3] = {1.0, 2.0, 3.0};
    comm->Send(values, 3, /*remote*/ 1, kTag);
}
else if (controller->GetLocalProcessId() == 1)
{
    double values[3] = {};
    comm->Receive(values, 3, /*remote*/ 0, kTag);
}
```

Every rank that participates in a collective must call that collective. A rank that skips a `Broadcast`, `Gather`, `Reduce`, or `Barrier` while the others enter it will block them.

All ranks must use the same `int64_t` width. Mixed `id_type` widths are not supported. The socket backend also cannot transfer a type whose size differs between the two machines, so a 32-bit process and a 64-bit process cannot exchange `long` when those sizes differ. The socket backend does swap endianness.

### Variable-length streams

`parallel_multi_process_stream` packs values whose size the receiver does not know: scalars, strings, and C arrays. Send the stream as one message. The receiver unpacks in the same order.

```cpp
constexpr int kTag = 201;

if (rank == 0)
{
    parallel_communicator::parallel_multi_process_stream stream;
    stream << std::string("sample") << 4;
    double samples[] = {0.5, 1.5, 2.5, 3.5};
    stream.Push(samples, 4);
    comm->Send(stream, /*remote*/ 1, kTag);
}
else if (rank == 1)
{
    parallel_communicator::parallel_multi_process_stream stream;
    comm->Receive(stream, /*remote*/ 0, kTag);

    std::string name;
    int count = 0;
    stream >> name >> count;
    double* samples = nullptr;
    unsigned int size = 0;
    stream.Pop(samples, size);  // allocates; the caller deletes[]
    delete[] samples;
}
```

`operator<<` / `operator>>` and `Push` / `Pop` are not interchangeable on the same stream. Pick one style for a given buffer. `Pop` with a null pointer allocates the array and the caller frees it. `Pop` with a non-null pointer requires that pointer's size to match the size stored in the stream; it only fills the memory. `Reset()` clears the stream. The first byte of `GetRawData()` is the endianness tag, so `RawSize()` is `Size() + 1`.

`Broadcast` has a stream overload. Only the source rank needs to have filled the stream. The other ranks pass an empty stream and receive the packed buffer.

### Collectives

| Call | Who supplies data | Who receives the result |
| --- | --- | --- |
| `Broadcast(data, length, src)` | `src` | every rank, in place |
| `Gather(send, recv, length, dest)` | every rank sends `length` values | `dest` receives `size * length` values, in rank order |
| `GatherV(...)` | each rank sends its own length | `dest`, using the supplied lengths and offsets |
| `AllGather(send, recv, length)` | every rank sends `length` values | every rank receives `size * length` values |
| `Scatter(send, recv, length, src)` | `src` holds `size * length` values | every rank receives `length` values |
| `ScatterV(...)` | `src`, with per-rank lengths and offsets | each rank receives its own length |
| `Reduce(send, recv, length, op, dest)` | every rank | `dest` only |
| `AllReduce(send, recv, length, op)` | every rank | every rank |
| `Barrier()` | none | none; every rank waits |

`op` is one of `MAX_OP`, `MIN_OP`, `SUM_OP`, `PRODUCT_OP`, `LOGICAL_AND_OP`, `BITWISE_AND_OP`, `LOGICAL_OR_OP`, `BITWISE_OR_OP`, `LOGICAL_XOR_OP`, `BITWISE_XOR_OP`.

A custom reduction subclasses `parallel_communicator::Operation`. `Function` reads `A` and `B` as arrays of `length` values of the given scalar type and writes `A op B` into `B`. The operation must be associative. `Commutative` returns `1` when order does not matter and `0` when it does. Pass the operation object to the `Reduce` / `AllReduce` overloads that take `Operation*`.

On a gather, every rank passes a send buffer of `length` values. Only the destination rank reads its receive pointer, which must hold `size * length` values. On a scatter, only the source rank reads its send pointer, which must hold `size * length` values, and every rank needs a receive buffer of `length` values. Give every rank the same `length`. For the variable-length forms, every rank must pass the same length and offset tables. Only the gathering or scattering rank dereferences the large buffer.

## Remote method invocation

An RMI is a tagged callback on another rank. The receiver registers it. The sender triggers it. The argument is an untyped buffer; the callback interprets it.

```cpp
constexpr int kWorkTag = 300;

void OnWork(void* localArg, void* remoteArg, int remoteArgLength, int remoteProcessId)
{
    auto* state = static_cast<int*>(localArg);
    *state += 1;
    (void)remoteArg;
    (void)remoteArgLength;
    (void)remoteProcessId;
}

// receiver
int state = 0;
unsigned long id = controller->AddRMI(OnWork, &state, kWorkTag);
controller->ProcessRMIs();  // blocks until TriggerBreakRMIs

// sender, on another rank
controller->TriggerRMI(/*remote*/ 1, kWorkTag);
controller->TriggerBreakRMIs();  // from rank 0, ends ProcessRMIs on the others
```

`AddRMI` keeps one callback per tag and replaces any previous one. It returns an id. `RemoveRMI(id)` drops that registration. `RemoveFirstRMI(tag)` drops the first match. `AddRMICallback` registers an additional callback for the same tag, and a trigger calls all of them. `RemoveRMICallback` and `RemoveAllRMICallbacks` undo that.

`ProcessRMIs()` loops until a break arrives. `ProcessRMIs(reportErrors, dont_loop)` handles a single message when `dont_loop` is 1. Return values are `RMI_NO_ERROR`, `RMI_TAG_ERROR`, and `RMI_ARG_ERROR`. Errors are thrown only when `reportErrors` is true. `SetBreakFlag(1)` also makes the loop return.

`TriggerRMIOnAllChildren` walks a binary tree rooted at rank 0 and is the path that works over both TCP and MPI. `BroadcastTriggerRMI` (the flag, and `BroadcastTriggerRMIOnAllChildren`) uses a broadcast instead. Every rank on one controller must use the same mode. Mixing send/receive triggers with broadcast triggers is invalid. The broadcast mode is the one to use for a large MPI job. The tree mode is the one the socket pair can run.

RMI traffic uses the internal communicator. Application `Send` / `Receive` tags and RMI tags do not share a matching space, but application code still must stay out of tags 1–4 and 10–16.

## Groups

`PartitionController(localColor, localKey)` splits the controller the way `MPI_Comm_split` does. Ranks that pass the same color land in the same new controller, ordered by `localKey`, with ties broken by the current rank. Each rank receives its own sub-controller and deletes it when finished.

`parallel_process_group` is the explicit form. `Initialize` it from the parent controller, remove or reorder process ids, then pass it to `CreateSubController`. Every rank in the parent must call `CreateSubController` or `PartitionController`. Ranks that are not in the group receive null. The group must use the same communicator as the parent. The resulting controller is already initialized. On MPI, the sub-controller duplicates the user communicator and gives the duplicate a new context, so its RMI traffic cannot match the parent's.

## Backends

### MPI

```cpp
auto controller = std::shared_ptr<parallel_communicator::mpi_controller>(
    parallel_communicator::mpi_controller::New(),
    parallel_communicator::detail::release<parallel_communicator::mpi_controller>);
controller->Initialize(&argc, &argv);          // this process calls MPI_Init
// controller->Initialize(&argc, &argv, 1);    // MPI_Init already happened
controller->Finalize();                        // this process calls MPI_Finalize
// controller->Finalize(1);                    // someone else will call MPI_Finalize
```

`SetCommunicator` replaces `MPI_COMM_WORLD`. Call it only on ranks that belong to that communicator.

Non-blocking sends and receives are MPI-only. They return a `mpi_communicator::Request`. `Test()` polls it. `Wait()` blocks on it. `Iprobe` asks whether a matching message is already waiting without receiving it. `NoBlockSend` and `NoBlockReceive` take an `int` length, unlike the blocking overloads, which take `int64_t`.

```cpp
parallel_communicator::mpi_communicator::Request request;
int payload = controller->GetLocalProcessId();
if (controller->GetLocalProcessId() + 1 < controller->GetNumberOfProcesses())
{
    controller->NoBlockSend(
        &payload, 1, controller->GetLocalProcessId() + 1, /*tag*/ 400, request);
    request.Wait();
}
```

`mpi_utilities::print` prints from rank 0. `synchronized_print` prints from each rank in order. Both are collective: every rank in the controller must call them. `mpi_event_log` records MPI event timing. `mpi_controller::ErrorString` turns an MPI error code into a string that the caller frees.

### TCP pair

The socket controller connects exactly two processes. It does not start them, and `SingleMethodExecute`, `MultipleMethodExecute`, and `Finalize` are empty. Each process constructs its own controller, then one listens and the other connects.

```cpp
auto controller = std::shared_ptr<parallel_communicator::parallel_socket_controller>(
    parallel_communicator::parallel_socket_controller::New(),
    parallel_communicator::detail::release<parallel_communicator::parallel_socket_controller>);
controller->Initialize();

if (isServer)
{
    if (controller->WaitForConnection(/*port*/ 11111) != 1)
    {
        return 1;
    }
}
else if (controller->ConnectTo("127.0.0.1", 11111) != 1)
{
    return 1;
}

// Send, Receive, collectives, and RMIs are usable here.

controller->CloseConnection();
```

On both sides, `GetLocalProcessId()` returns 0 and the remote peer is process 1. Point-to-point calls name that peer as rank 1. Collectives and any code that treats rank 0 as the unique root will deadlock, because both sides believe they are the root. `CreateCompliantController()` returns a controller with one rank per process: the connecting process is rank 0 and the listening process is rank 1. Use that controller for collectives. The caller deletes it.

While connecting, the two sides exchange endianness, the size of the id type, a version tag, and a hash of the communicator source. Both ends must be the same build. `GetSwapBytesInReceivedData()` reports whether later numeric receives are byte-swapped.

### One process

`parallel_dummy_controller` is the stand-in for a program that always accepts a controller but is running alone. `GetLocalProcessId()` is 0 and `GetNumberOfProcesses()` is 1. `SingleMethodExecute` calls the registered function directly. `MultipleMethodExecute` runs method 0. `Send` and `Receive` have no peer: they log a warning and return 0. A collective that only forwards to other ranks does nothing and returns success. `Reduce` and `AllReduce` on this single rank copy the send buffer into the receive buffer, so a reduction written for many ranks still produces a result when the program runs alone.

## Python

`ParallelMPI4Py` is compiled only when `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is on. `mpi4py_communicator::convert_to_python` takes an `mpi_communicator` and returns an mpi4py communicator. `convert_from_python` does the reverse. Native ranks and wrapped Python then share one communicator.

## DIY helpers

`ParallelDIY` is a thin adapter over DIY2, compiled with `DIY_NO_THREADS`. It is not required for send, receive, or collectives.

`diy_utilities::GetCommunicator` turns a controller into a `diy::mpi::communicator` (`MPI_COMM_NULL` when the controller is null or is not an MPI controller). `InitializeEnvironmentForDIY` makes sure MPI is initialized. `AllReduce` reduces a `bounding_box`. `Convert` maps that box to and from `diy::ContinuousBounds`, narrowing `double` bounds to DIY's `float` bounds. `Broadcast` sends a vector of boxes; only the source vector needs a valid size. `Save` and `Load` are empty templates.

`diy_explicit_assigner` assigns an arbitrary number of blocks to each rank instead of a round-robin or equal split. The constructor takes a DIY communicator, the local block count, and an optional flag that pads the global block count to a power of two.

## Sockets and directories

`ParallelSystem` is the filesystem and networking layer under the socket controller.

| Class | Role |
| --- | --- |
| `system_socket` | BSD socket with connect state, `Send`, and a blocking `Receive` |
| `system_client_socket` | Connect to `host:port` |
| `system_server_socket` | Listen and accept, returning a client socket |
| `system_directory` | Open, list, create, delete, and rename directory entries |
| `system_thread_messager` | Block one thread until another calls `SendWakeMessage` |

`parallel_directory` and `parallel_system_tools` run the same filesystem queries and gather the results across ranks. `system_socket_collection` is present as a header and is not compiled into the module.

## What the API does not carry

This tree was ported from VTK's process layer (`vtkMultiProcessController`, `vtkCommunicator`, `vtkMPIController`). VTK sends datasets, images, and field data. Those entry points are not part of this library.

- `Send`, `Receive`, and `Gather` of dataset and image types are commented out in `include/core/parallel_communicator.h`. The live API is scalars, raw arrays, and `parallel_multi_process_stream`.
- Dataset serialization and DIY ghost-cell exchange were not ported. Do not call the empty `diy_utilities::Save` / `Load` templates and expect a buffer.
- There is no parallel image filter, parallel reader, or parallel rendering.
- `PartitionController(color, key)` and `CreateSubController` are the split operations that exist. Count-based partition helpers from later VTK are not in this tree.
- The stream carries scalars, strings, and C arrays. It does not carry VTK data arrays.

Pack application data into a stream or a typed array.

## Dependencies

`ParallelCore` links `ParallelSystem`. `ParallelMPI` also needs MPI and is off unless `PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON. `ParallelDIY` needs the DIY2 headers and is off unless `PARALLEL_COMMUNICATOR_ENABLE_DIY` is ON. `ParallelMPI4Py` needs Python and MPI and is off unless `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is ON.

`base_object`, the scalar type tags (`SCALAR_DOUBLE` and the rest), and the object macros live in `include/common/`. Installed consumers use `find_package(ParallelCommunicator)`. The C++ namespace is `parallel_communicator`.

## Monte Carlo

`examples/monte_carlo.cxx` prices a European call. Rank 0 broadcasts the spot, strike, rate, volatility, maturity, and the number of paths. Every rank draws its own normal samples, discounts the call payoff, and keeps a sum and a sum of squares. `AllReduce` with `SUM_OP` adds those moments across ranks, and every rank divides by the total path count. Rank 0 prints the price next to the Black-Scholes closed form.

With the default build the program uses `parallel_dummy_controller`, so one process runs every path. Turn on MPI and the same function runs under `mpi_controller`: launch it with `mpiexec` and each rank prices its own block of paths.

```sh
python3 Scripts/setup.py config.build.test.examples
./build_ninja_examples/bin/monte_carlo
```

```sh
python3 Scripts/setup.py config.build.examples.mpi
mpiexec -n 4 ./build_ninja_examples_mpi/bin/monte_carlo
```

## Tests

| Test | What it checks |
| --- | --- |
| `Testing/Cxx/TestThreadedTaskQueue.cxx` | In-process task queue |
| `Testing/Cxx/TestSocketCommunicator.cxx` | TCP controller, launched as two processes |
| `Testing/Cxx/MPIController.cxx` | MPI controller, non-blocking send and receive |
| `Testing/Cxx/ExerciseMultiProcessController.cxx` | Collectives and a custom reduction |
| `Testing/Cxx/TestNonBlockingCommunication.cxx` | Non-blocking MPI |
| `Testing/Cxx/TestProcess.cxx` | `parallel_process` |
| `Testing/Cxx/PDirectory.cxx`, `PSystemTools.cxx` | Directory and filesystem helpers across ranks |
| `Testing/Cxx/TestDirectory.cxx` | Local directory API |
| `Testing/Python/TestParallelNumpy.py` | mpi4py bridge, currently commented out |

## License

VTK-derived sources in this tree are under the BSD-3-Clause terms in `LICENSE`. Keep that notice with any redistribution.
