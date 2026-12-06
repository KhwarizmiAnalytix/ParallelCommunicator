# ParallelCommunicator, PyTorch, and TensorFlow

The typed `communicator` is a process group: one rank, one world, explicit
collectives on buffers. PyTorch `torch.distributed` (c10d) is that same
object. TensorFlow `tf.distribute` is a training strategy that uses a few of
those collectives and hides the rest.

`NOTICE` records PyTorch's process group as the design reference: `rank` and
`size`, a request handle, `split`, a store, and a capabilities object that
fails a call the backend cannot perform. New call sites line up with c10d.
TensorFlow's public surface is `ReplicaContext.all_reduce`,
`ReplicaContext.all_gather`, `Strategy.gather`, and
`StrategyExtended.reduce_to`.

No timings were measured. NCCL and RCCL in this tree call the vendor
libraries. They do not copy `ProcessGroupNCCL` or `ProcessGroupRCCL`. A
shared collective name does not mean the same algorithm, the same in-place
rule, or the same dtype set.

Sources for the other two columns: PyTorch distributed docs (main, updated
20 Nov 2026) and the TensorFlow 2.16 distribute guide plus
`CommunicationImplementation`. Capability flags for this library come from
`local_communicator`, `mpi_facade_communicator`, `gloo_runtime`, and
`gpu_collective.inl`.

## The same all-reduce

```cpp
comm.all_reduce(input, output, parallel_communicator::reduction::SUM);
```

```python
dist.all_reduce(tensor, op=dist.ReduceOp.SUM)
```

```python
ctx.all_reduce(tf.distribute.ReduceOp.SUM, value)
```

This library takes separate input and output views. The caller owns both
buffers. The element type is a compile-time scalar.

PyTorch updates `tensor` in place. `async_op=True` returns a `Work`. That
flag is the non-blocking form of the same function.

TensorFlow returns a new tensor. The call is valid inside `strategy.run`.
The strategy ops are `SUM` and `MEAN`. Gradient all-reduce happens without
a manual call.

Every `i`-prefixed method here (`iall_reduce`, `isend`, and the rest) is
the non-blocking form. PyTorch expresses that as `async_op=True`. TensorFlow
eager collectives return when the op finishes, so there is no request handle.

## Operation map

"TensorFlow public" means a method on `ReplicaContext` or `Strategy`. Graph
ops under `tf.raw_ops` are named where they exist and are not counted as the
public call.

| Call | ParallelCommunicator | PyTorch | TensorFlow |
| --- | --- | --- | --- |
| rank / size | `rank()`, `size()` | `get_rank()`, `get_world_size()` | Task index in `TF_CONFIG`; `num_replicas_in_sync` |
| send / isend | `send`, `isend`. Tag plus destination. NCCL and RCCL return `UNSUPPORTED_OPERATION`. | `dist.send`, `dist.isend`. NCCL send exists on CUDA and has no user tag. | No rank-tagged send. `tf.raw_ops.Send` is a graph-partition edge. |
| receive / ireceive | `receive`, `ireceive`. Fails if the message is longer than the buffer. | `dist.recv`, `dist.irecv`. Gloo and MPI match on `(rank, tag)`. | No matching receive. `Recv` is the graph-partition counterpart of `Send`. |
| broadcast / ibroadcast | `broadcast` in place from root. | `dist.broadcast(tensor, src)` in place. `async_op=True` returns `Work`. | No `ReplicaContext.broadcast`. The strategy broadcasts variables. `CollectiveBcastSend` / `Recv` are graph ops. |
| reduce / ireduce | `reduce(input, output, op, root)`. Only root reads `output`. | `dist.reduce(tensor, dst, op)` in place. The result is valid on `dst` only. | `StrategyExtended.reduce_to` in the cross-replica context. |
| gather / igather | `gather`. Root output length is `count * size`, in rank order. | `dist.gather(tensor, gather_list, dst)`. A list of tensors. | `Strategy.gather` concatenates along an axis onto the host of each worker. |
| all_gather / iall_gather | `all_gather` into one buffer of `count * size`. | `dist.all_gather` (list) and `all_gather_into_tensor` (one buffer, same layout as here). | `ReplicaContext.all_gather(value, axis)`. Shapes may differ on that axis, except on TPU. |
| scatter / iscatter | `scatter`. Root input length is `count * size`. | `dist.scatter(tensor, scatter_list, src)`. One tensor per destination rank. | No public scatter. |
| all_reduce / iall_reduce | `all_reduce(input, output, op)`. Counts must match. | `dist.all_reduce(tensor, op)` in place. Complex tensors are supported. | `ReplicaContext.all_reduce(reduce_op, value)` returns a new tensor. `SUM` and `MEAN`. |
| reduce_scatter / ireduce_scatter | `reduce_scatter`. Input length is output count times size. MPI calls `MPI_Reduce_scatter_block`. | `dist.reduce_scatter_tensor`. Documented on Gloo and NCCL. The MPI backend table marks it unsupported. | No strategy method. `CollectiveReduceScatterV2` is a graph op. |
| all_to_all / iall_to_all | `all_to_all` with equal chunks. Implemented on Gloo, MPI, NCCL, and RCCL. | `dist.all_to_all_single`. Documented on MPI and NCCL. The Gloo column is unsupported. | No strategy method. `CollectiveAllToAllV2` and `CollectivePermute` are graph ops. |
| barrier / ibarrier | `barrier`, `ibarrier`. NCCL and RCCL implement barrier as an all-reduce of one device integer. | `dist.barrier`. `monitored_barrier` adds a timeout. The Gloo table lists barrier as CPU-only. | No user barrier. Participation is implied by every collective. |
| split | `split(color, key)`, `MPI_Comm_split` rules. Color `-1` returns `nullptr`. | `dist.new_group(ranks)` takes an explicit rank list. c10d split stays inside the process group. | The replica set is fixed by the strategy. |
| pending operation | `request`: `test`, `wait`, `wait_for`, `cancel`. Cancel is for unmatched point-to-point. | `Work`: `is_completed`, `wait(timeout)`. Collectives have no cancel. Buffers stay live until `wait`. | Eager ops finish before they return. |
| rendezvous | `store`: `set`, `get`, `add`, `check`, `wait`. `local_store` and `tcp_store`. `add()` assigns ranks. | c10d `Store`: `TCPStore`, `FileStore`, `HashStore`, `PrefixStore`. Rank usually comes from the environment. | `TF_CONFIG` plus a cluster resolver. No byte-string store in the public API. |
| capability check | `get_capabilities()`. An unsupported call returns `status::UNSUPPORTED_OPERATION`. The library does not emulate it. | The backend support table. A missing op raises `RuntimeError`. | `CommunicationImplementation` `NCCL` or `RING`. NCCL all-gather and broadcast fall back to `RING`. |
| buffer | `buffer_view<T>` plus `memory_space`. One space per backend: `HOST`, `CUDA`, or `HIP`. | `Tensor.device`. Gloo is CPU and some CUDA collectives. NCCL is CUDA only. | `tf.Tensor` on the replica device. `RING` is CPU and GPU. NCCL is GPU all-reduce. |
| bytes / objects | `send_bytes` / `receive_bytes`. The serialization adapter prefixes a length. The communicator stays untyped. | Send of a `uint8` tensor, or `broadcast_object_list` / `all_gather_object` (pickle). | A `tf.nest` of tensors inside `all_reduce` / `all_gather`. No pickled object collective. |

Of these 18 calls, each has a PyTorch function or object (`Work`, `Store`,
`new_group`, `Tensor`). TensorFlow's strategy methods cover `all_reduce`,
`all_gather`, `gather`, and `reduce_to`, plus rank identity through
`TF_CONFIG`. `broadcast`, `reduce_scatter`, and `all_to_all` exist as graph
ops. `send`, `receive`, `scatter`, `barrier`, `split`, and `request` have no
strategy equivalent.

## Where the same name still differs

| Contract | This library | PyTorch | TensorFlow |
| --- | --- | --- | --- |
| Buffer layout | Out of place, except `broadcast`. Unequal counts return `FAILURE` before the backend runs. | In place on one tensor. Gather and scatter take a list. `all_gather_into_tensor` matches the single-buffer layout. | Returns a new tensor. `all_gather` concatenates on an axis and may be ragged on that axis. |
| Missing backend support | `status::UNSUPPORTED_OPERATION`. NCCL and RCCL reject logical and bitwise reductions. | `RuntimeError` when the backend table marks the op absent. | NCCL is GPU all-reduce. All-gather and broadcast fall back to `RING`. |
| NCCL point-to-point | `send` and `receive` are unsupported. `point_to_point` is false. | `send` and `recv` run on CUDA. There is no user tag. | No send or receive on the strategy. |
| CPU all-to-all | Gloo implements `all_to_all` and `reduce_scatter`. | Gloo's documented table has no `all_to_all`. MPI's table has no `reduce_scatter`. | Neither call is on `ReplicaContext`. |
| Subgroup | `split(color, key)` on every rank. NCCL and RCCL need 2.18 for `ncclCommSplit`. | `new_group` takes a rank list. Ranks outside the list pass `None`. | Replica groups come from the strategy constructor. |
| Launch | `local_runtime` in-process. `mpi_runtime` under `mpiexec`, or `create_external` when `MPI_Init` already ran. Gloo, NCCL, and RCCL take a store, rank, size, and host or device. | `torchrun` sets `RANK`, `WORLD_SIZE`, `MASTER_ADDR`, `MASTER_PORT`. `init_process_group(backend)`. | One process per worker. `TF_CONFIG` lists hosts. `MultiWorkerMirroredStrategy`. |

## Backends

PyTorch also ships UCC, XCCL, a fake backend, and the NCCL variants `nccl`,
`nccl-lazy`, and `nccl-legacy`. This tree has no counterpart for those.
TensorFlow's third choice is `AUTO`, which picks `RING` or `NCCL`.

| Role | ParallelCommunicator | PyTorch | TensorFlow |
| --- | --- | --- | --- |
| One process | `local_runtime`. Collectives succeed. Point-to-point returns `FAILURE` because there is no peer. `point_to_point` is false. Non-blocking collectives complete immediately. | Gloo with world size 1, or the fake backend. | `OneDeviceStrategy`, or the default single-device strategy. |
| CPU mesh | `gloo_runtime` over a store. TCP, libuv on macOS. No `mpiexec`. | `gloo`. CPU send, receive, collectives, and barrier. The table marks GPU barrier unsupported. | `CommunicationImplementation.RING` over gRPC. CPU and GPU. |
| MPI | `mpi_runtime`. Optional build. Counts above `INT_MAX` are rejected. Point-to-point, collectives, and `split` are on. | `mpi`, only when PyTorch is built with MPI. CUDA support depends on that MPI. | Not in stock TensorFlow. |
| CUDA | `nccl_runtime`. `memory_space::CUDA` only. No tagged point-to-point. Reductions are `SUM`, `PRODUCT`, `MIN`, `MAX`. | `nccl`. CUDA only. `send` / `recv` plus the collective set, including `all_to_all`. | `NCCL` for GPU all-reduce. Other collectives fall back to `RING`. |
| HIP | `rccl_runtime`, a separate backend. `memory_space::HIP`. Same contract as NCCL. | ROCm builds expose RCCL through the NCCL API. There is no `rccl` backend name. | ROCm builds route the NCCL implementation at RCCL. The enum value is still `NCCL`. |
| Rendezvous | `local_store`, `tcp_store`. Rank comes from `store.add`. | `TCPStore` is the usual master. `FileStore` and `HashStore` also exist. | Cluster resolver. No user store. |
| Device memory | `capabilities.device_memory` is true only for NCCL and RCCL. | Inferred from `tensor.device` and the backend. | Inferred from the replica device. |

This library's per-backend flags:

| Capability | Local | MPI | Gloo | NCCL | RCCL |
| --- | --- | --- | --- | --- | --- |
| Point-to-point | no | yes | yes | no | no |
| User tags | no | yes | yes | no | no |
| Non-blocking point-to-point | no | yes | yes | no | no |
| Collectives | yes | yes | yes | yes | yes |
| Non-blocking collectives | yes | yes | yes | yes | yes |
| `reduce_scatter` and `all_to_all` | yes | yes | yes | yes | yes |
| `split` | yes | yes | yes | yes (NCCL 2.18) | yes (same C API) |
| Device memory | no | no | no | CUDA | HIP |
| Logical and bitwise reductions | single rank | yes | integers only | rejected | rejected |

## Reductions

| Op | This library | PyTorch `ReduceOp` | TensorFlow |
| --- | --- | --- | --- |
| `SUM` | All backends | `SUM` | `SUM` |
| `PRODUCT` | All backends | `PRODUCT` | `Mul` on the `CollectiveReduce` graph op |
| `MIN` | All backends | `MIN` | `Min` on the graph op |
| `MAX` | All backends | `MAX` | `Max` on the graph op |
| `LOGICAL_AND`, `LOGICAL_OR`, `LOGICAL_XOR` | MPI, and Gloo on integers | No named logical op | Absent |
| `BITWISE_AND`, `BITWISE_OR`, `BITWISE_XOR` | MPI, and Gloo on integers. NCCL and RCCL reject them. | `BAND`, `BOR`, `BXOR` | Absent |
| Mean | Divide after `SUM` | `AVG` | `MEAN` on the strategy |
| Premultiplied sum | Absent | `PREMUL_SUM` | Absent |
| Custom associative op | Legacy `Operation*` on the VTK bridge only. `Function` writes `A op B` into `B`. `Commutative()` is an MPI hint. | Not a public `ReduceOp` | Closed `merge_op` set: `Min`, `Max`, `Mul`, `Add`, with final op `Id` or `Div` |

Gloo floating reductions are `SUM`, `PRODUCT`, `MIN`, and `MAX`. The GPU
`redop` switch returns false for logical and bitwise ops, so those calls
never reach NCCL or RCCL.

## Element types

The typed API accepts `char`, `signed char`, `unsigned char`, `short`,
`unsigned short`, `int`, `unsigned int`, `long`, `unsigned long`,
`long long`, `unsigned long long`, `float`, and `double`.

PyTorch collectives also take `bool`, half, `bfloat16`, float8, complex, and
the quantized dtypes the selected backend implements. TensorFlow strategies
move `float16` and `bfloat16` as ordinary tensors.

`scalar_type` still lists `VOID`, `BIT`, `STRING`, and `ID_TYPE` for the
legacy bridge. Those are not `buffer_view` element types, and the GPU
backends reject them.

## Present on one side only

### This library

- `capabilities` and a `status` code. An unsupported operation is a return value.
- `request.cancel` for a point-to-point call that will never be matched. Cancelling a collective is a no-op that reports `FAILURE`.
- A named RCCL backend and `memory_space::HIP`.
- Gloo `all_to_all` and MPI `reduce_scatter`, both marked unsupported in PyTorch's backend table.
- `traced_communicator`, a decorator that reports each completed operation to a user sink.
- An explicit reject when an MPI count exceeds `INT_MAX`.
- On the legacy bridge: `GatherV`, `ScatterV`, `AllGatherV`, a custom `Operation`, and gRPC remote method invocation.

### PyTorch

DDP, FSDP, `DeviceMesh`, tensor and pipeline parallel, functional collectives
that participate in autograd, coalesced all-reduce, `batch_isend_irecv`,
object collectives via pickle, `monitored_barrier`, the flight recorder, and
per-collective NCCL configuration on recent builds. Uneven all-to-all uses
per-rank split sizes. `AVG` and `PREMUL_SUM` are first-class reduce ops.

### TensorFlow

`MirroredStrategy` and `MultiWorkerMirroredStrategy`, automatic gradient
all-reduce, `VariableSynchronization`, Keras `fit` across workers,
`ParameterServerStrategy`, and `TPUStrategy`. `MEAN` is a first-class
reduce. `batch_reduce_to` packs several reductions. The ring implementation
is gRPC and does not link Gloo.

## Legacy bridge

The VTK-era controller is the MPI facade. It is not the API to line up with
c10d. A few of its extras still have a nearest neighbor.

| Bridge feature | Nearest neighbor |
| --- | --- |
| `GatherV`, `ScatterV`, `AllGatherV` | PyTorch `all_to_all_single` with per-rank split sizes. TensorFlow `all_gather` may differ on one axis. The typed API has no variable-count collective. |
| `parallel_communicator::Operation` | Neither framework publishes a user reduction callback. The bridge operation must be associative. |
| gRPC `TriggerRMI` / `ProcessRMIs` | The historical neighbor is `torch.distributed.rpc`, a separate RPC library. TensorFlow has no callback channel. Application `Send` and `Receive` stay on the MPI communicator. |
| `mpi4py_communicator::convert_to_python` | Sharing one `MPI_Comm` with mpi4py. PyTorch's MPI backend can be initialized from an existing communicator in some builds. TensorFlow does not wrap `MPI_Comm`. |
| User tags above 100 | PyTorch tags are ordinary integers. Tags 10 through 16 (`BROADCAST_TAG` through `BARRIER_TAG`) belong to this bridge's collective emulation. |

## What this comparison leaves out

Algorithm choice inside NCCL, RCCL, Gloo, and MPI is the vendor library's.
This document maps names, buffer rules, dtypes, and which backend accepts
the call. It does not rank throughput.
