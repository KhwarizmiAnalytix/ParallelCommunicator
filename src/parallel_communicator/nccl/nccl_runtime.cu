// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "nccl/nccl_runtime.h"

#include "communicator.h"
#include "request.h"
#include "types.h"

#include <cuda_runtime.h>
#include <nccl.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace parallel_communicator
{
namespace
{

struct nccl_api
{
    using comm_t   = ncclComm_t;
    using stream_t = cudaStream_t;
    using event_t  = cudaEvent_t;
    using dtype_t  = ncclDataType_t;
    using redop_t  = ncclRedOp_t;

    static constexpr backend      kind            = backend::NCCL;
    static constexpr memory_space space           = memory_space::CUDA;
    static constexpr std::size_t  unique_id_bytes = sizeof(ncclUniqueId);

    static int set_device(int device) { return cudaSetDevice(device) == cudaSuccess ? 0 : 1; }

    static int write_unique_id(std::uint8_t* bytes)
    {
        ncclUniqueId ident{};
        if (ncclGetUniqueId(&ident) != ncclSuccess)
        {
            return 1;
        }
        std::memcpy(bytes, &ident, sizeof(ident));
        return 0;
    }

    static int init_rank(comm_t* comm, int nranks, const std::uint8_t* bytes, int rank)
    {
        ncclUniqueId ident{};
        std::memcpy(&ident, bytes, sizeof(ident));
        return ncclCommInitRank(comm, nranks, ident, rank) == ncclSuccess ? 0 : 1;
    }

    static int destroy(comm_t comm) { return ncclCommDestroy(comm) == ncclSuccess ? 0 : 1; }

    static int split(comm_t comm, int color, int key, comm_t* next)
    {
        const int used = color < 0 ? NCCL_SPLIT_NOCOLOR : color;
        return ncclCommSplit(comm, used, key, next, nullptr) == ncclSuccess ? 0 : 1;
    }

    static int user_rank(comm_t comm, int* rank)
    {
        return ncclCommUserRank(comm, rank) == ncclSuccess ? 0 : 1;
    }

    static int count(comm_t comm, int* nranks)
    {
        return ncclCommCount(comm, nranks) == ncclSuccess ? 0 : 1;
    }

    static int stream_create(stream_t* stream)
    {
        return cudaStreamCreate(stream) == cudaSuccess ? 0 : 1;
    }
    static int stream_sync(stream_t stream)
    {
        return cudaStreamSynchronize(stream) == cudaSuccess ? 0 : 1;
    }
    static int stream_destroy(stream_t stream)
    {
        return cudaStreamDestroy(stream) == cudaSuccess ? 0 : 1;
    }

    static int event_create(event_t* event)
    {
        return cudaEventCreateWithFlags(event, cudaEventDisableTiming) == cudaSuccess ? 0 : 1;
    }

    static int event_record(event_t event, stream_t stream)
    {
        return cudaEventRecord(event, stream) == cudaSuccess ? 0 : 1;
    }

    static int event_query(event_t event) { return cudaEventQuery(event) == cudaSuccess ? 1 : 0; }
    static int event_sync(event_t event)
    {
        return cudaEventSynchronize(event) == cudaSuccess ? 0 : 1;
    }
    static int event_destroy(event_t event)
    {
        return cudaEventDestroy(event) == cudaSuccess ? 0 : 1;
    }

    static int malloc(void** ptr, std::size_t bytes)
    {
        return cudaMalloc(ptr, bytes) == cudaSuccess ? 0 : 1;
    }
    static int free(void* ptr) { return cudaFree(ptr) == cudaSuccess ? 0 : 1; }

    static int copy_to_device(void* dst, const void* src, std::size_t bytes, stream_t stream)
    {
        return cudaMemcpyAsync(dst, src, bytes, cudaMemcpyHostToDevice, stream) == cudaSuccess ? 0
                                                                                               : 1;
    }

    static int copy_device(void* dst, const void* src, std::size_t bytes, stream_t stream)
    {
        return cudaMemcpyAsync(dst, src, bytes, cudaMemcpyDeviceToDevice, stream) == cudaSuccess
                   ? 0
                   : 1;
    }

    static bool dtype(scalar_type type, dtype_t* out)
    {
        switch (type)
        {
        case scalar_type::CHAR:
        case scalar_type::SIGNED_CHAR:
            *out = ncclChar;
            return true;
        case scalar_type::UNSIGNED_CHAR:
            *out = ncclUint8;
            return true;
        case scalar_type::INT:
            *out = ncclInt;
            return true;
        case scalar_type::UNSIGNED_INT:
            *out = ncclUint32;
            return true;
        case scalar_type::LONG:
            *out = sizeof(long) == sizeof(std::int64_t) ? ncclInt64 : ncclInt;
            return true;
        case scalar_type::UNSIGNED_LONG:
            *out = sizeof(unsigned long) == sizeof(std::uint64_t) ? ncclUint64 : ncclUint32;
            return true;
        case scalar_type::LONG_LONG:
            *out = ncclInt64;
            return true;
        case scalar_type::UNSIGNED_LONG_LONG:
            *out = ncclUint64;
            return true;
        case scalar_type::FLOAT:
            *out = ncclFloat;
            return true;
        case scalar_type::DOUBLE:
            *out = ncclDouble;
            return true;
        case scalar_type::SHORT:
        case scalar_type::UNSIGNED_SHORT:
        case scalar_type::VOID:
        case scalar_type::BIT:
        case scalar_type::ID_TYPE:
        case scalar_type::STRING:
            return false;
        }
        return false;
    }

    static bool redop(reduction op, redop_t* out)
    {
        switch (op)
        {
        case reduction::SUM:
            *out = ncclSum;
            return true;
        case reduction::PRODUCT:
            *out = ncclProd;
            return true;
        case reduction::MAX:
            *out = ncclMax;
            return true;
        case reduction::MIN:
            *out = ncclMin;
            return true;
        case reduction::LOGICAL_AND:
        case reduction::BITWISE_AND:
        case reduction::LOGICAL_OR:
        case reduction::BITWISE_OR:
        case reduction::LOGICAL_XOR:
        case reduction::BITWISE_XOR:
            return false;
        }
        return false;
    }

    static dtype_t int_dtype() { return ncclInt; }
    static redop_t sum_op() { return ncclSum; }

    static int broadcast(const void* input,
        void*                        output,
        std::size_t                  count,
        dtype_t                      type,
        int                          root,
        comm_t                       comm,
        stream_t                     stream)
    {
        return ncclBroadcast(input, output, count, type, root, comm, stream) == ncclSuccess ? 0 : 1;
    }

    static int reduce(const void* input,
        void*                     output,
        std::size_t               count,
        dtype_t                   type,
        redop_t                   op,
        int                       root,
        comm_t                    comm,
        stream_t                  stream)
    {
        return ncclReduce(input, output, count, type, op, root, comm, stream) == ncclSuccess ? 0
                                                                                             : 1;
    }

    static int all_reduce(const void* input,
        void*                         output,
        std::size_t                   count,
        dtype_t                       type,
        redop_t                       op,
        comm_t                        comm,
        stream_t                      stream)
    {
        return ncclAllReduce(input, output, count, type, op, comm, stream) == ncclSuccess ? 0 : 1;
    }

    static int all_gather(const void* input,
        void*                         output,
        std::size_t                   count,
        dtype_t                       type,
        comm_t                        comm,
        stream_t                      stream)
    {
        return ncclAllGather(input, output, count, type, comm, stream) == ncclSuccess ? 0 : 1;
    }

    static int reduce_scatter(const void* input,
        void*                             output,
        std::size_t                       count,
        dtype_t                           type,
        redop_t                           op,
        comm_t                            comm,
        stream_t                          stream)
    {
        return ncclReduceScatter(input, output, count, type, op, comm, stream) == ncclSuccess ? 0
                                                                                              : 1;
    }

    static int group_start() { return ncclGroupStart() == ncclSuccess ? 0 : 1; }
    static int group_end() { return ncclGroupEnd() == ncclSuccess ? 0 : 1; }

    static int send(
        const void* data, std::size_t count, dtype_t type, int peer, comm_t comm, stream_t stream)
    {
        return ncclSend(data, count, type, peer, comm, stream) == ncclSuccess ? 0 : 1;
    }

    static int recv(
        void* data, std::size_t count, dtype_t type, int peer, comm_t comm, stream_t stream)
    {
        return ncclRecv(data, count, type, peer, comm, stream) == ncclSuccess ? 0 : 1;
    }
};

}  // namespace

}  // namespace parallel_communicator

#include "../gpu/gpu_collective.inl"

namespace parallel_communicator
{

std::unique_ptr<nccl_runtime> nccl_runtime::create(
    std::shared_ptr<store> rendezvous, int rank, int size, int device_id)
{
    try
    {
        auto world =
            gpu_detail::gpu_communicator<nccl_api>::open(rendezvous, rank, size, device_id);
        auto runtime    = std::unique_ptr<nccl_runtime>(new nccl_runtime());
        runtime->world_ = std::move(world);
        return runtime;
    }
    catch (const std::exception& error)
    {
        throw std::runtime_error(std::string("nccl_runtime::create failed: ") + error.what());
    }
}

nccl_runtime::~nccl_runtime() = default;

communicator& nccl_runtime::world()
{
    return *world_;
}

}  // namespace parallel_communicator
