# ParallelCommunicator

[![CI](https://github.com/KhwarizmiAnalytix/ParallelCommunicator/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/KhwarizmiAnalytix/ParallelCommunicator/actions/workflows/ci.yml)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](CMakeLists.txt)
[![Platforms: Linux, macOS, Windows](https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg)](https://github.com/KhwarizmiAnalytix/ParallelCommunicator/actions/workflows/ci.yml)
[![License: noncommercial or commercial](https://img.shields.io/badge/license-noncommercial%20%2F%20commercial-blue.svg)](LICENSE)

[Quick start](#how-to-use-it) · [Documentation](docs) · [Examples](Examples) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [Issues](https://github.com/KhwarizmiAnalytix/ParallelCommunicator/issues)

ParallelCommunicator is a C++ library for distributed computation. Processes exchange scalars and typed arrays through one `communicator` interface. Backends cover a single process, MPI, Gloo TCP, NCCL (CUDA), and RCCL (HIP). It is not a shared-memory thread pool, and it does not move images, meshes, or volumes.

| Backend | Runtime | When to use it |
| --- | --- | --- |
| Local | `local_runtime` | One process; same call sites as a multi-rank run |
| MPI | `mpi_runtime` | Any number of ranks under `mpiexec` |
| Gloo | `gloo_runtime` | Multi-process CPU mesh via a `store` (no mpiexec) |
| NCCL | `nccl_runtime` | CUDA device buffers; needs CUDA and NCCL 2.18+ |
| RCCL | `rccl_runtime` | HIP device buffers; needs HIP and RCCL |

New code should use the typed API under `include/parallel_communicator/`. A VTK-era controller stack remains only as the bridge under the MPI facade.

## How it works

Each process owns one `runtime`. Construction initializes that backend, and destruction finalizes it. `world()` is the communicator for the whole group and stays valid while the runtime is alive. Every rank that joins an operation passes `buffer_view`s of the same count, and the backend carries those bytes. An operation outside that backend's `capabilities` returns `status::UNSUPPORTED_OPERATION`. An `i`-prefixed call returns a `request`; the views must still be alive when `wait()` or `wait_for()` returns.

![How a call moves from each process through world to a backend](docs/images/how-it-works.png)

`split(color, key)` returns another communicator for the ranks that chose that color. Gloo, NCCL, and RCCL learn each other's addresses through a `store`. MPI learns them from `mpiexec`. The gRPC channel is only the legacy controller's remote method invocation. Application `Send` and `Receive` stay on the MPI communicator.

## How to use it

Build the libraries, enable the backend the program will construct, then keep one call site. The snippet in [Typed API](#typed-api) is the local form. MPI, Gloo, NCCL, and RCCL expose the same `communicator` methods.

![Six steps from picking a runtime to launching it](docs/images/how-to-use-it.png)

Launch with the runtime you constructed. `local_runtime` is one process. `mpi_runtime::create` belongs under `mpiexec`, and `create_external` is the form to use when another library already called `MPI_Init`. `gloo_runtime::create`, `nccl_runtime::create`, and `rccl_runtime::create` each take a store, a rank, a size, and the address or device for that process. NCCL accepts `memory_space::CUDA` buffers. RCCL accepts `memory_space::HIP` buffers.

## What it is for

Use it when work is already split across processes and those processes need to:

- send or receive a typed buffer both sides size the same way
- broadcast, reduce, gather, all-gather, scatter, reduce-scatter, or all-to-all
- run non-blocking collectives through a `request` (`test`, `wait`, `wait_for`, `cancel` where supported)
- split ranks with `split(color, key)` and keep talking inside the subgroup
- rendezvous without mpiexec through a `store` (`local_store`, `tcp_store`)
- develop on one process with `local_runtime` and switch backends without rewriting call sites

## Layout

Headers live in `include/`, implementations in `src/`, and tests in `Testing/`. The CMake package name is `ParallelCommunicator`.

| Directory | Target | What it provides |
| --- | --- | --- |
| `include/parallel_communicator/`, `src/parallel_communicator/` | `ParallelCommunicator::ParallelApi` | Typed API: `runtime`, `communicator`, `request`, `buffer_view`, `capabilities`, stores, local backend, traced decorator |
| `include/parallel_communicator/mpi/`, `src/parallel_communicator/mpi/` | `ParallelCommunicator::ParallelApiMPI` | Typed adapter over the MPI bridge. Built when `PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON |
| `include/parallel_communicator/gloo/` | `ParallelCommunicator::ParallelApiGloo` | Gloo TCP backend. Built when `PARALLEL_COMMUNICATOR_ENABLE_GLOO` is ON |
| `include/parallel_communicator/nccl/` | `ParallelCommunicator::ParallelApiNCCL` | NCCL backend for CUDA buffers. Built when `PARALLEL_COMMUNICATOR_ENABLE_NCCL` is ON |
| `include/parallel_communicator/rccl/` | `ParallelCommunicator::ParallelApiRCCL` | RCCL backend for HIP buffers. Built when `PARALLEL_COMMUNICATOR_ENABLE_RCCL` is ON |
| `include/system/`, `src/system/` | `ParallelCommunicator::ParallelSystem` | BSD sockets and directories used by `tcp_store` |
| `include/core/`, `src/core/` | `ParallelCommunicator::ParallelCore` | VTK-era controllers kept for the MPI facade (dummy, streams, subgroups, bounding box) |
| `include/mpi/`, `src/mpi/` | `ParallelCommunicator::ParallelMPI` | MPI controller and communicator. Built when `PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON |
| `include/mpi4py/`, `src/mpi4py/` | `ParallelCommunicator::ParallelMPI4Py` | mpi4py bridge. Built when `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is ON |
| `include/common/` | all of the libraries | Export macro, scalar type tags, and byte swapping |

## Typed API

A `runtime` owns backend initialization (RAII). Its `world()` communicator
exposes `rank()`, `size()`, typed `send` / `receive` / `isend` / `ireceive`,
the collectives `broadcast`, `reduce`, `gather`, `all_gather`, `scatter`,
`all_reduce`, `reduce_scatter`, `all_to_all` (each with a non-blocking
`i`-variant returning a `request`), plus `barrier()` / `ibarrier()` and
`split(color, key)`. Element types resolve at compile time. Operations
outside a backend's `capabilities` fail with
`status::UNSUPPORTED_OPERATION` instead of being emulated. On the MPI
backend, counts above `INT_MAX` are rejected explicitly. A `store`
(`local_store`, `tcp_store`) provides key-value rendezvous for backends
that launch without mpiexec.

```cpp
#include "local_runtime.h"

parallel_communicator::local_runtime runtime;
parallel_communicator::communicator& comm = runtime.world();

const double input  = 1.0;
double       output = 0.0;
comm.all_reduce(
    parallel_communicator::buffer_view<const double>{&input, 1},
    parallel_communicator::buffer_view<double>{&output, 1},
    parallel_communicator::reduction::SUM);
```

With MPI enabled, `mpi_runtime::create(&argc, &argv)` (or `create_external`
when another library owns `MPI_Init` / `MPI_Finalize`) yields the same
communicator interface over the native MPI backend. Non-blocking operations
return a `request` with `test()`, `wait()`, `wait_for(timeout)`, and
`cancel()`.

`gloo_runtime::create(store, rank, size, hostname)` builds a Gloo TCP mesh.
`nccl_runtime::create(store, rank, size, device_id)` and
`rccl_runtime::create` do the same for NCCL and RCCL. Those two accept
only `memory_space::CUDA` and `memory_space::HIP` buffers. NCCL has no
user-tag point-to-point, so `send` / `receive` on that backend return
`status::UNSUPPORTED_OPERATION`. Logical and bitwise reductions are
rejected there as well; sum, product, min, and max are native. Both need
NCCL/RCCL 2.18 or newer for `split`. Gloo is fetched at configure time
when it is not already installed. NCCL and RCCL stay off unless the CUDA
or HIP SDK is on the machine.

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
| `PARALLEL_COMMUNICATOR_CXX_STANDARD` | `20` | `20` or `23` |
| `PARALLEL_COMMUNICATOR_ENABLE_TESTING` | `ON` | Register `Testing/Cxx` |
| `PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES` | `OFF` | Build `Examples/european_call` |
| `PARALLEL_COMMUNICATOR_ENABLE_MPI` | `OFF` | Build `ParallelMPI` |
| `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` | `OFF` | Build `ParallelMPI4Py` |
| `PARALLEL_COMMUNICATOR_ENABLE_GLOO` | `OFF` | Build the Gloo TCP backend. CMake 3.21+ fetches Gloo if it is not installed |
| `PARALLEL_COMMUNICATOR_ENABLE_GRPC` | `OFF` | Carry legacy controller RMI as gRPC calls. Requires an installed Protobuf and gRPC CMake package (`protoc`, `grpc_cpp_plugin`) |
| `PARALLEL_COMMUNICATOR_ENABLE_NCCL` | `OFF` | Build the NCCL backend. Requires CUDA and NCCL 2.18+ |
| `PARALLEL_COMMUNICATOR_ENABLE_RCCL` | `OFF` | Build the RCCL backend. Requires HIP and RCCL |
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

Everything lives in namespace `parallel_communicator`. Typed runtimes are RAII. The MPI bridge still creates controllers with `New()` and releases them with `Delete()`.

## Legacy MPI bridge

The typed MPI backend wraps the older controller stack. Prefer `mpi_runtime`
for new code. The notes below describe the bridge that still ships when
`PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON.

Every rank runs the same program. The controller decides which function body runs where.

1. Construct `mpi_controller` (or `parallel_dummy_controller` for one process) and call `Initialize` on every rank. For MPI, pass the addresses of `argc` and `argv` so the MPI library can strip its own arguments.
2. Either set one function for every rank, or set one function per rank.
3. Call `SingleMethodExecute` or `MultipleMethodExecute`. These return when every rank has finished its function.
4. Inside the function, call `GetCommunicator()` and send, receive, or run a collective. `GetLocalProcessId()` is this rank. `GetNumberOfProcesses()` is the size of the group.
5. Call `Finalize` on every rank that initialized MPI. Pass the external-finalization overload when this process did not call `MPI_Init`.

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

User tags must be greater than 100. Tags 10 through 16 belong to the collectives (`BROADCAST_TAG` through `BARRIER_TAG`). Reusing those tags for application traffic corrupts the controller's own messages. Remote method invocation does not use communicator tags. Callback id 3 (`BREAK_RMI_TAG`) is the built-in break handler.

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

All ranks must use the same `int64_t` width. Mixed `id_type` widths are not supported.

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

`TriggerRMIOnAllChildren` walks a binary tree rooted at rank 0. `BroadcastTriggerRMI` (the flag, and `BroadcastTriggerRMIOnAllChildren`) sends the same gRPC call to every other rank. Every rank on one controller must use the same mode. Mixing the two shapes is invalid.

The call itself is gRPC, on a channel that does not carry application `Send` / `Receive`. `listen_rmi` binds `0.0.0.0` and returns a numeric IPv4 `host:port`. `connect_rmi` takes one endpoint per rank. `TriggerRMI` to another rank returns after that rank's `ProcessRMIs` has run the callback. A trigger to the local rank runs the callback on the caller and does not enter gRPC. `mpi_controller::Initialize` exchanges the endpoints with one `MPI_Allgather` on the user communicator and connects the group. The build needs `PARALLEL_COMMUNICATOR_ENABLE_GRPC=ON` and an installed Protobuf and gRPC. Without that option, a remote trigger throws. The channel has no TLS.

## Groups

`PartitionController(localColor, localKey)` splits the controller the way `MPI_Comm_split` does. Ranks that pass the same color land in the same new controller, ordered by `localKey`, with ties broken by the current rank. Each rank receives its own sub-controller and deletes it when finished.

`parallel_process_group` is the explicit form. `Initialize` it from the parent controller, remove or reorder process ids, then pass it to `CreateSubController`. Every rank in the parent must call `CreateSubController` or `PartitionController`. Ranks that are not in the group receive null. The group must use the same communicator as the parent. The resulting controller is already initialized. RMI stays on the gRPC service created for the parent ranks. A sub-controller does not open a second service, and it does not remap callback ranks onto the subgroup.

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

### One process (bridge)

`parallel_dummy_controller` is the stand-in for bridge code that always accepts a controller but is running alone. Prefer `local_runtime` for new typed call sites. On the dummy controller, `GetLocalProcessId()` is 0 and `GetNumberOfProcesses()` is 1. `SingleMethodExecute` calls the registered function directly. `Send` and `Receive` have no peer: they log a warning and return 0.

## Python

`ParallelMPI4Py` is compiled only when `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is on. `mpi4py_communicator::convert_to_python` takes an `mpi_communicator` and returns an mpi4py communicator. `convert_from_python` does the reverse. Native ranks and wrapped Python then share one communicator.

## Sockets and directories

`ParallelSystem` provides the BSD sockets used by `tcp_store` and a small directory helper.

| Class | Role |
| --- | --- |
| `system_socket` | BSD socket with connect state, `Send`, and a blocking `Receive` |
| `system_client_socket` | Connect to `host:port` |
| `system_server_socket` | Listen and accept, returning a client socket |
| `system_directory` | Open, list, create, delete, and rename directory entries |

## What the API does not carry

This tree was ported from VTK's process layer (`vtkMultiProcessController`, `vtkCommunicator`, `vtkMPIController`). VTK sends datasets, images, and field data. Those entry points are not part of this library.

- `Send`, `Receive`, and `Gather` of dataset and image types are commented out in `include/core/parallel_communicator.h`. The live API is scalars, raw arrays, and `parallel_multi_process_stream`.
- Dataset serialization and mesh block exchange were not ported.
- There is no parallel image filter, parallel reader, or parallel rendering.
- `PartitionController(color, key)` and `CreateSubController` are the split operations that exist. Count-based partition helpers from later VTK are not in this tree.
- The stream carries scalars, strings, and C arrays. It does not carry VTK data arrays.

Pack application data into a stream or a typed array.

## Dependencies

`ParallelCore` links `ParallelSystem`. `ParallelMPI` also needs MPI and is off unless `PARALLEL_COMMUNICATOR_ENABLE_MPI` is ON. `ParallelMPI4Py` needs Python and MPI and is off unless `PARALLEL_COMMUNICATOR_ENABLE_MPI4PY` is ON.

The scalar type tags (`SCALAR_DOUBLE` and the rest) and the object macros live in `include/common/`. Installed consumers use `find_package(ParallelCommunicator)`. The C++ namespace is `parallel_communicator`.

## Monte Carlo

`Examples/european_call.cxx` prices a European call. Rank 0 broadcasts the spot, strike, rate, volatility, maturity, and the number of paths. Every rank draws its own normal samples and keeps Welford's statistics (count, mean, M2). The triples are gathered on rank 0 and merged with Chan's parallel-variance update. Rank 0 prints the Monte Carlo price next to the Black-Scholes closed form and the standard error.

The default contract is spot 100, strike 100, rate 0.05, volatility 0.2, and one year. Build it with the examples token. One process uses `local_runtime`. The MPI binary is `european_call_mpi`, and each rank prices its own block of paths.

```sh
python3 Scripts/setup.py config.build.examples
./build_ninja/bin/european_call 200000

python3 Scripts/setup.py config.build.examples.mpi
mpiexec -n 4 ./build_ninja/bin/european_call_mpi 200000
```

## Adapters (sibling libraries)

`PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS` (default OFF) builds the adapter
headers under `include/parallel_communicator/adapters/` and their tests.
One direction only: the adapters include sibling headers, never the other
way around, and nothing in the core depends on a sibling.

| Adapter | Provides | How to point at the sibling |
| --- | --- | --- |
| `adapters/serialization_adapter.h` | `send_object` / `receive_object`: encode with the Serialization binary adapter, send an 8-byte length prefix then the payload via `send_bytes` | `-DPARALLEL_COMMUNICATOR_SERIALIZATION_ROOT=<Serialization repo>` (header-only) |
| `adapters/memory_adapter.h` | `buffer_view_from(data_ptr)`: non-owning views of Memory allocations | install Memory and pass `-DCMAKE_PREFIX_PATH=<prefix>`; when Logging cannot be packaged, also set `-DPARALLEL_COMMUNICATOR_LOGGING_ROOT=<Logging repo>` and `-DPARALLEL_COMMUNICATOR_LOGGING_LIBRARY=<built libLogging>` |
| LinearAlgebra distributed compute | `Testing/Cxx/TestLinearAlgebraAdapter.cxx`: per-shard `linalg::norm` + `all_reduce` = full-matrix Frobenius norm without assembling it | install LinearAlgebra (and resolvable Logging) and pass the prefixes through `-DCMAKE_PREFIX_PATH` |
| `traced_communicator.h` (core, no sibling) | Decorator reporting every completed operation (blocking and, at request completion, non-blocking) to a `std::function` sink | always built; bind the sink to any logger |

The `traced_communicator` sink is the trace-hook point for the Logging
project: bind it to `Logging`'s logger when that library is linked.

## Tests

| Test | What it checks |
| --- | --- |
| `Testing/Cxx/TestCommunicatorConformance.cxx` | Typed local communicator |
| `Testing/Cxx/TestCommunicatorConformanceGloo.cxx` | Typed Gloo mesh (CMake, Gloo ON) |
| `Testing/Cxx/TestCommunicatorConformanceMpi.cxx` | Typed MPI communicator (CMake, MPI ON) |
| `Testing/Cxx/TestStore.cxx` | `local_store` and `tcp_store` |
| `Testing/Cxx/TestEuropeanCall.cxx` | European-call Monte Carlo against Black-Scholes |
| `Testing/Cxx/TestEuropeanCallMpi.cxx` | The same price across MPI ranks (MPI ON) |
| `Testing/Cxx/TestTracedCommunicator.cxx` | Trace decorator |
| `Testing/Cxx/TestDirectory.cxx` | Local directory API |
| `Testing/Cxx/TestUnsignedIntScalarTag.cxx` | Legacy void-array unsigned-int tag |
| `Testing/Cxx/MPIController.cxx` | MPI bridge controller (MPI ON) |
| `Testing/Cxx/ExerciseMultiProcessController.cxx` | Bridge collectives (MPI ON) |
| `Testing/Cxx/TestNonBlockingCommunication.cxx` | Non-blocking MPI bridge |
| `Testing/Cxx/TestProcess.cxx` | `parallel_process` |
| `Testing/Python/TestParallelNumpy.py` | mpi4py bridge, currently commented out |

## Related projects

- [Parallel](https://github.com/KhwarizmiAnalytix/Parallel): map-reduce, task queues and thread pools

## License

<!-- license:begin (managed by lint-tool license) -->
Dual licensed:

- **Free for noncommercial use**, including research, study and academic work, under [PolyForm-Noncommercial-1.0.0](LICENSE).
- **Commercial use requires a commercial licence** from XSigma: <licensing@xsigma.co.uk>.

Third-party material keeps its own licence.
<!-- license:end -->

VTK-derived sources in this tree are under the BSD-3-Clause terms in `LICENSE`. Keep that notice with any redistribution.

The typed API under `include/parallel_communicator/` and `src/parallel_communicator/` is original work. Its design follows PyTorch's c10d layer (BSD-3-Clause) as a reference; no PyTorch code is copied. See `NOTICE` for provenance and the rule that applies if PyTorch code is ever copied in the future.
