// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   gpu_collective.inl
 * @brief  Communicator implementation shared by the NCCL and RCCL backends.
 *
 * Included from one translation unit that defines PcGpuApi. Not a public
 * header. Original work; the NCCL and RCCL C APIs are called, not copied.
 */

#include <cstring>
#include <stdexcept>
#include <utility>
#include <vector>

namespace parallel_communicator
{
namespace gpu_detail
{

template <typename Api> class gpu_request final : public request
{
public:
    explicit gpu_request(typename Api::event_t event) : event_(event), live_(true) {}

    ~gpu_request() override
    {
        if (!live_)
        {
            return;
        }
        try
        {
            (void)Api::event_sync(event_);
            (void)Api::event_destroy(event_);
        }
        catch (...)
        {
            live_ = false;
        }
        live_ = false;
    }

    bool test() override
    {
        if (!live_)
        {
            return true;
        }
        if (Api::event_query(event_) == 0)
        {
            return false;
        }
        (void)Api::event_destroy(event_);
        live_ = false;
        return true;
    }

    status wait() override
    {
        if (!live_)
        {
            return outcome_;
        }
        outcome_ = Api::event_sync(event_) == 0 ? status::SUCCESS : status::FAILURE;
        (void)Api::event_destroy(event_);
        live_ = false;
        return outcome_;
    }

    status cancel() override { return status::FAILURE; }

private:
    typename Api::event_t event_{};
    bool                  live_    = false;
    status                outcome_ = status::SUCCESS;
};

template <typename Api> class gpu_communicator final : public communicator
{
public:
    static std::unique_ptr<communicator> open(
        const std::shared_ptr<store>& rendezvous, int rank, int size, int device_id)
    {
        if (!rendezvous || rank < 0 || size < 1 || rank >= size || device_id < 0)
        {
            throw std::runtime_error("gpu runtime rank, size, device, or store is invalid");
        }
        if (Api::set_device(device_id) != 0)
        {
            throw std::runtime_error("gpu runtime could not select the device");
        }
        std::vector<std::uint8_t> ident(Api::unique_id_bytes);
        if (rank == 0)
        {
            if (Api::write_unique_id(ident.data()) != 0)
            {
                throw std::runtime_error("gpu runtime could not create a unique id");
            }
            rendezvous->set("gpu/world/id", ident);
        }
        else
        {
            ident = rendezvous->get("gpu/world/id");
            if (ident.size() != Api::unique_id_bytes)
            {
                throw std::runtime_error("gpu runtime received a truncated unique id");
            }
        }
        typename Api::comm_t comm{};
        if (Api::init_rank(&comm, size, ident.data(), rank) != 0)
        {
            throw std::runtime_error("gpu runtime communicator init failed");
        }
        return adopt(comm, rank, size, device_id);
    }

    ~gpu_communicator() override
    {
        if (stream_live_)
        {
            (void)Api::stream_sync(stream_);
        }
        if (scratch_ != nullptr)
        {
            (void)Api::free(scratch_);
            scratch_ = nullptr;
        }
        if (comm_live_)
        {
            (void)Api::destroy(comm_);
            comm_live_ = false;
        }
        if (stream_live_)
        {
            (void)Api::stream_destroy(stream_);
            stream_live_ = false;
        }
    }

    int rank() const noexcept override { return rank_; }
    int size() const noexcept override { return size_; }

    backend             get_backend() const noexcept override { return Api::kind; }
    const capabilities& get_capabilities() const noexcept override { return capabilities_; }
    memory_space        buffer_space() const noexcept override { return Api::space; }

    void barrier() override { (void)this->finish([this] { return this->barrier_on_stream(); }); }

    std::unique_ptr<communicator> split(int color, int key) override
    {
        if (this->finish([this] { return 0; }) != status::SUCCESS)
        {
            return nullptr;
        }
        typename Api::comm_t next{};
        if (Api::split(comm_, color, key, &next) != 0 || next == nullptr)
        {
            return nullptr;
        }
        int new_rank = 0;
        int new_size = 0;
        if (Api::user_rank(next, &new_rank) != 0 || Api::count(next, &new_size) != 0)
        {
            (void)Api::destroy(next);
            return nullptr;
        }
        try
        {
            return adopt(next, new_rank, new_size, device_id_);
        }
        catch (...)
        {
            (void)Api::destroy(next);
            return nullptr;
        }
    }

private:
    gpu_communicator(typename Api::comm_t comm, int rank, int size, int device_id)
        : comm_(comm), rank_(rank), size_(size), device_id_(device_id), comm_live_(true)
    {
        if (Api::set_device(device_id_) != 0 || Api::stream_create(&stream_) != 0)
        {
            (void)Api::destroy(comm_);
            comm_live_ = false;
            throw std::runtime_error("gpu runtime could not create a stream");
        }
        stream_live_ = true;
        if (Api::malloc(&scratch_, sizeof(int)) != 0)
        {
            (void)Api::stream_destroy(stream_);
            stream_live_ = false;
            (void)Api::destroy(comm_);
            comm_live_ = false;
            throw std::runtime_error("gpu runtime could not allocate barrier scratch");
        }
        capabilities_.point_to_point            = false;
        capabilities_.non_blocking              = false;
        capabilities_.tagged_messages           = false;
        capabilities_.collectives               = true;
        capabilities_.non_blocking_collectives  = true;
        capabilities_.reduce_scatter_all_to_all = true;
        capabilities_.subgroups                 = true;
        capabilities_.device_memory             = true;
    }

    static std::unique_ptr<communicator> adopt(
        typename Api::comm_t comm, int rank, int size, int device_id)
    {
        return std::unique_ptr<communicator>(new gpu_communicator(comm, rank, size, device_id));
    }

    template <typename Fn> status finish(Fn&& post)
    {
        if (post() != 0)
        {
            return status::FAILURE;
        }
        return Api::stream_sync(stream_) == 0 ? status::SUCCESS : status::FAILURE;
    }

    template <typename Fn> std::unique_ptr<request> later(Fn&& post)
    {
        if (post() != 0)
        {
            return make_immediate_request(status::FAILURE);
        }
        typename Api::event_t event{};
        if (Api::event_create(&event) != 0)
        {
            return make_immediate_request(status::FAILURE);
        }
        if (Api::event_record(event, stream_) != 0)
        {
            (void)Api::event_destroy(event);
            return make_immediate_request(status::FAILURE);
        }
        return std::make_unique<gpu_request<Api>>(event);
    }

    status send_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override
    {
        (void)data;
        (void)count;
        (void)type;
        (void)destination;
        (void)tag;
        return status::UNSUPPORTED_OPERATION;
    }

    status receive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override
    {
        (void)data;
        (void)count;
        (void)type;
        (void)source;
        (void)tag;
        return status::UNSUPPORTED_OPERATION;
    }

    std::unique_ptr<request> isend_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override
    {
        (void)data;
        (void)count;
        (void)type;
        (void)destination;
        (void)tag;
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }

    std::unique_ptr<request> ireceive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override
    {
        (void)data;
        (void)count;
        (void)type;
        (void)source;
        (void)tag;
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }

    status broadcast_impl(void* data, std::size_t count, scalar_type type, int root) override
    {
        return this->finish(
            [&]
            {
                return this->broadcast_on_stream(data, count, type, root);
            });
    }

    std::unique_ptr<request> ibroadcast_impl(
        void* data, std::size_t count, scalar_type type, int root) override
    {
        return this->later(
            [&]
            {
                return this->broadcast_on_stream(data, count, type, root);
            });
    }

    status reduce_impl(const void* input,
        void*                      output,
        std::size_t                count,
        scalar_type                type,
        reduction                  op,
        int                        root) override
    {
        return this->finish(
            [&]
            {
                return this->reduce_on_stream(input, output, count, type, op, root);
            });
    }

    std::unique_ptr<request> ireduce_impl(const void* input,
        void*                                         output,
        std::size_t                                   count,
        scalar_type                                   type,
        reduction                                     op,
        int                                           root) override
    {
        return this->later(
            [&]
            {
                return this->reduce_on_stream(input, output, count, type, op, root);
            });
    }

    status gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->finish(
            [&]
            {
                return this->gather_on_stream(input, output, count, type, root);
            });
    }

    std::unique_ptr<request> igather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->later(
            [&]
            {
                return this->gather_on_stream(input, output, count, type, root);
            });
    }

    status all_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override
    {
        return this->finish(
            [&]
            {
                return this->all_gather_on_stream(input, output, count, type);
            });
    }

    std::unique_ptr<request> iall_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override
    {
        return this->later(
            [&]
            {
                return this->all_gather_on_stream(input, output, count, type);
            });
    }

    status scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->finish(
            [&]
            {
                return this->scatter_on_stream(input, output, count, type, root);
            });
    }

    std::unique_ptr<request> iscatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->later(
            [&]
            {
                return this->scatter_on_stream(input, output, count, type, root);
            });
    }

    status all_reduce_impl(const void* input,
        void*                          output,
        std::size_t                    count,
        scalar_type                    type,
        reduction                      op) override
    {
        return this->finish(
            [&]
            {
                return this->all_reduce_on_stream(input, output, count, type, op);
            });
    }

    std::unique_ptr<request> iall_reduce_impl(const void* input,
        void*                                             output,
        std::size_t                                       count,
        scalar_type                                       type,
        reduction                                         op) override
    {
        return this->later(
            [&]
            {
                return this->all_reduce_on_stream(input, output, count, type, op);
            });
    }

    status reduce_scatter_impl(const void* input,
        void*                              output,
        std::size_t                        count,
        scalar_type                        type,
        reduction                          op) override
    {
        return this->finish(
            [&]
            {
                return this->reduce_scatter_on_stream(input, output, count, type, op);
            });
    }

    std::unique_ptr<request> ireduce_scatter_impl(const void* input,
        void*                                                 output,
        std::size_t                                           count,
        scalar_type                                           type,
        reduction                                             op) override
    {
        return this->later(
            [&]
            {
                return this->reduce_scatter_on_stream(input, output, count, type, op);
            });
    }

    status all_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) override
    {
        return this->finish(
            [&]
            {
                return this->all_to_all_on_stream(input, output, chunk, type);
            });
    }

    std::unique_ptr<request> iall_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) override
    {
        return this->later(
            [&]
            {
                return this->all_to_all_on_stream(input, output, chunk, type);
            });
    }

    std::unique_ptr<request> ibarrier_impl() override
    {
        return this->later([this] { return this->barrier_on_stream(); });
    }

    int broadcast_on_stream(void* data, std::size_t count, scalar_type type, int root)
    {
        typename Api::dtype_t dtype{};
        if (!Api::dtype(type, &dtype))
        {
            return 1;
        }
        return Api::broadcast(data, data, count, dtype, root, comm_, stream_);
    }

    int reduce_on_stream(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
    {
        typename Api::dtype_t dtype{};
        typename Api::redop_t redop{};
        if (!Api::dtype(type, &dtype) || !Api::redop(op, &redop))
        {
            return 1;
        }
        return Api::reduce(input, output, count, dtype, redop, root, comm_, stream_);
    }

    int all_reduce_on_stream(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op)
    {
        typename Api::dtype_t dtype{};
        typename Api::redop_t redop{};
        if (!Api::dtype(type, &dtype) || !Api::redop(op, &redop))
        {
            return 1;
        }
        return Api::all_reduce(input, output, count, dtype, redop, comm_, stream_);
    }

    int all_gather_on_stream(const void* input, void* output, std::size_t count, scalar_type type)
    {
        typename Api::dtype_t dtype{};
        if (!Api::dtype(type, &dtype))
        {
            return 1;
        }
        return Api::all_gather(input, output, count, dtype, comm_, stream_);
    }

    int reduce_scatter_on_stream(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op)
    {
        typename Api::dtype_t dtype{};
        typename Api::redop_t redop{};
        if (!Api::dtype(type, &dtype) || !Api::redop(op, &redop))
        {
            return 1;
        }
        return Api::reduce_scatter(input, output, count, dtype, redop, comm_, stream_);
    }

    int barrier_on_stream()
    {
        if (Api::copy_to_device(scratch_, &barrier_one_, sizeof(barrier_one_), stream_) != 0)
        {
            return 1;
        }
        return Api::all_reduce(scratch_, scratch_, 1, Api::int_dtype(), Api::sum_op(), comm_, stream_);
    }

    int gather_on_stream(
        const void* input, void* output, std::size_t count, scalar_type type, int root)
    {
        typename Api::dtype_t dtype{};
        if (!Api::dtype(type, &dtype))
        {
            return 1;
        }
        const std::size_t width = scalar_size_of(type);
        if (Api::group_start() != 0)
        {
            return 1;
        }
        int rc = 0;
        if (rank_ == root)
        {
            for (int source = 0; source < size_; ++source)
            {
                if (source == rank_)
                {
                    continue;
                }
                auto* slot = static_cast<char*>(output) +
                             static_cast<std::size_t>(source) * count * width;
                if (Api::recv(slot, count, dtype, source, comm_, stream_) != 0)
                {
                    rc = 1;
                    break;
                }
            }
        }
        else if (Api::send(input, count, dtype, root, comm_, stream_) != 0)
        {
            rc = 1;
        }
        if (Api::group_end() != 0)
        {
            rc = 1;
        }
        if (rc != 0)
        {
            return rc;
        }
        if (rank_ == root)
        {
            auto* slot =
                static_cast<char*>(output) + static_cast<std::size_t>(rank_) * count * width;
            return Api::copy_device(slot, input, count * width, stream_);
        }
        return 0;
    }

    int scatter_on_stream(
        const void* input, void* output, std::size_t count, scalar_type type, int root)
    {
        typename Api::dtype_t dtype{};
        if (!Api::dtype(type, &dtype))
        {
            return 1;
        }
        const std::size_t width = scalar_size_of(type);
        if (Api::group_start() != 0)
        {
            return 1;
        }
        int rc = 0;
        if (rank_ == root)
        {
            for (int dest = 0; dest < size_; ++dest)
            {
                if (dest == rank_)
                {
                    continue;
                }
                const auto* slot = static_cast<const char*>(input) +
                                   static_cast<std::size_t>(dest) * count * width;
                if (Api::send(slot, count, dtype, dest, comm_, stream_) != 0)
                {
                    rc = 1;
                    break;
                }
            }
        }
        else if (Api::recv(output, count, dtype, root, comm_, stream_) != 0)
        {
            rc = 1;
        }
        if (Api::group_end() != 0)
        {
            rc = 1;
        }
        if (rc != 0)
        {
            return rc;
        }
        if (rank_ == root)
        {
            const auto* slot = static_cast<const char*>(input) +
                               static_cast<std::size_t>(rank_) * count * width;
            return Api::copy_device(output, slot, count * width, stream_);
        }
        return 0;
    }

    int all_to_all_on_stream(const void* input, void* output, std::size_t chunk, scalar_type type)
    {
        typename Api::dtype_t dtype{};
        if (!Api::dtype(type, &dtype))
        {
            return 1;
        }
        const std::size_t width = scalar_size_of(type);
        if (Api::group_start() != 0)
        {
            return 1;
        }
        int rc = 0;
        for (int peer = 0; peer < size_; ++peer)
        {
            if (peer == rank_)
            {
                continue;
            }
            const auto* send_slot =
                static_cast<const char*>(input) + static_cast<std::size_t>(peer) * chunk * width;
            auto* recv_slot =
                static_cast<char*>(output) + static_cast<std::size_t>(peer) * chunk * width;
            if (Api::send(send_slot, chunk, dtype, peer, comm_, stream_) != 0 ||
                Api::recv(recv_slot, chunk, dtype, peer, comm_, stream_) != 0)
            {
                rc = 1;
                break;
            }
        }
        if (Api::group_end() != 0)
        {
            rc = 1;
        }
        if (rc != 0)
        {
            return rc;
        }
        const auto* self_in =
            static_cast<const char*>(input) + static_cast<std::size_t>(rank_) * chunk * width;
        auto* self_out =
            static_cast<char*>(output) + static_cast<std::size_t>(rank_) * chunk * width;
        return Api::copy_device(self_out, self_in, chunk * width, stream_);
    }

    typename Api::comm_t   comm_{};
    typename Api::stream_t stream_{};
    void*                  scratch_ = nullptr;
    int                    rank_    = 0;
    int                    size_    = 1;
    int                    device_id_ = 0;
    bool                   comm_live_   = false;
    bool                   stream_live_ = false;
    int                    barrier_one_ = 1;
    capabilities           capabilities_{};
};

}  // namespace gpu_detail
}  // namespace parallel_communicator
