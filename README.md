# ObjectExchange

Multi-process exchange of **pricing objects** between ranks. One process prices, calibrates, or holds a market snapshot; the others receive that object, return a result, or reduce a vector of numbers. The payload is a pricing object or a numeric array, not an image, a mesh, or a volume.

This is not [KhwarizmiAnalytix/Parallel](https://github.com/KhwarizmiAnalytix/Parallel). That repository is shared-memory map-reduce (`parallel_for`, thread pools, OpenMP, TBB). ObjectExchange is the other axis: separate processes, MPI or a TCP pair, sending objects to each other.

## What you call

| Piece | Role |
| --- | --- |
| `parallel_multi_process_controller` | Start the ranks, run one function on every rank or a different function per rank, register a remote callback |
| `parallel_communicator` | Send, receive, broadcast, gather, scatter, and reduce arrays of scalars |
| `parallel_multi_process_stream` | Pack a pricing object whose size the receiver does not know, then send the buffer |
| `xsigmaMPIController` | The same controller on MPI |
| `parallel_socket_controller` | The same controller over TCP, two processes |
| `parallel_dummy_controller` | One process, so pricing code can call the API with no launch |

A pricing run looks like this:

1. `Initialize` on every rank.
2. `SingleMethodExecute` or `MultipleMethodExecute`.
3. Inside the method, `GetCommunicator()` and send the pricing object as a stream or a typed array (discount factors, exposures, calibrated parameters).
4. `Finalize`.

`Library/` in PRETORIAN still owns the pricing objects themselves: instruments, curves, analytics. ObjectExchange only moves them. Nothing in Analytics, Engine, or Market calls a controller yet. Shared-memory loops inside a single price stay on `Parallel` (the SMP library) or `Library/Core/SMP`.

## Layout

| Directory | Module | Contents |
| --- | --- | --- |
| `Core/` | `XSIGMA::ParallelCore` | Controller, communicator, stream, subgroups, socket pair, dummy backend, bounding box |
| `MPI/` | `XSIGMA::ParallelMPI` | MPI controller and communicator, non-blocking requests, synchronized printing |
| `System/` | `XSIGMA::System` | BSD sockets and directories used by the TCP backend |
| `MPI4Py/` | `XSIGMA::ParallelMPI4Py` | Convert an MPI communicator to and from mpi4py. Built only with Python wrapping |
| `DIY/` | `XSIGMA::ParallelDIY` | Block-assignment helpers kept from the original port. Not used for pricing objects |

Sockets and directories live here because the TCP controller is their only caller. In VTK they sit under `Common/System`.

## Not an image pipeline

The tree was ported from VTK’s process layer (`vtkMultiProcessController`, `vtkCommunicator`, `vtkMPIController`). VTK then sends images, meshes, and field data. Those entry points are not part of this library:

- `Send` / `Receive` / `Gather` of dataset and image types are commented out in `Core/parallel_communicator.h`. The live API is scalars, raw arrays, and `parallel_multi_process_stream`.
- `field_data_serializer` is not in the tree. `Core/Testing/Cxx/TestFieldDataSerialization.cxx` still names it and does not build.
- DIY dataset exchange and ghost cells (`vtkDIYDataExchanger`, `vtkDIYGhostUtilities`) were not ported. `diy_utilities::Save` / `Load` are empty. `DIY/` is compiled with `DIY_NO_THREADS` and is not a pricing path.
- Parallel image filters, parallel readers, and parallel rendering were not ported.

Pack a pricing object into a stream or an array. Do not revive the dataset methods.

## Build

These sources still inherit XSIGMA `base_object` and use the XSIGMA module files (`xsigma.module`). They compile inside PRETORIAN when `XSIGMA_PARALLEL_PROJECTS_BUILD` is on (default off):

```sh
cmake -S . -B build -DXSIGMA_PARALLEL_PROJECTS_BUILD=ON -DXSIGMA_USE_MPI=ON
```

MPI itself is `XSIGMA_USE_MPI`. There is no standalone `find_package(ObjectExchange)` yet. Splitting `base_object` out is a later step; this repository is the home of the sources.

## License

VTK-derived sources in this tree are under the BSD-3-Clause terms in `LICENSE`. Keep that notice with any redistribution.
