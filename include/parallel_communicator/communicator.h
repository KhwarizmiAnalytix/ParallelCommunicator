// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   communicator.h
 * @brief  Typed, backend-independent communication surface.
 *
 * This is the object user code talks to, in the spirit of c10d's
 * ProcessGroup: rank(), size(), collectives — blocking and non-blocking —
 * and split() for subgroups. The public template methods resolve the
 * element type at compile time and forward to a small set of virtual
 * void-array hooks that each backend implements. There are no scalar
 * overload lists and no integer status codes at this level.
 *
 * Every rank that participates in a collective must call it with matching
 * arguments, exactly as with the legacy controller.
 *
 * Original work; c10d was a design reference only. See NOTICE.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_COMMUNICATOR_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_COMMUNICATOR_H

#include "buffer_view.h"
#include "capabilities.h"
#include "request.h"
#include "status.h"
#include "types.h"

#include <cstddef>
#include <memory>
#include <type_traits>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

class traced_communicator;

class PARALLEL_COMMUNICATOR_API communicator
{
    // The decorator forwards through the same hooks it implements.
    friend class traced_communicator;

public:
    virtual ~communicator() = default;

    communicator(const communicator&)            = delete;
    communicator& operator=(const communicator&) = delete;

    /**
     * Rank of this process in [0, size()).
     */
    virtual int rank() const noexcept = 0;

    /**
     * Number of ranks in this communicator.
     */
    virtual int size() const noexcept = 0;

    virtual backend get_backend() const noexcept = 0;

    /**
     * Feature set of this backend instance. Operations outside it fail
     * with status::UNSUPPORTED_OPERATION.
     */
    virtual const capabilities& get_capabilities() const noexcept = 0;

    /**
     * Memory space accepted by this backend. Host backends use HOST.
     * The NCCL backend uses CUDA and the RCCL backend uses HIP; a buffer
     * in any other space fails with status::UNSUPPORTED_OPERATION.
     */
    virtual memory_space buffer_space() const noexcept { return memory_space::HOST; }

    /**
     * Sends data.count elements to destination, matched by tag on the
     * receiver. Blocks until the send buffer can be reused.
     */
    template <typename T> status send(buffer_view<const T> data, int destination, int tag)
    {
        if (!this->accepts(data))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        return this->send_impl(data.data, data.count, tag_of<T>(), destination, tag);
    }

    /**
     * Receives at most data.count elements from source, matched by tag.
     * Fails if the incoming message is longer than the buffer.
     */
    template <typename T> status receive(buffer_view<T> data, int source, int tag)
    {
        if (!this->accepts(data))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        return this->receive_impl(data.data, data.count, tag_of<T>(), source, tag);
    }

    /**
     * Sends a serialized payload as raw bytes. This is the contract for the
     * Serialisation project: encode the object there, then send the bytes
     * here. The communication layer never learns what the bytes mean.
     */
    status send_bytes(const void* data, std::size_t count, int destination, int tag)
    {
        return this->send(
            buffer_view<const char>{static_cast<const char*>(data), count}, destination, tag);
    }

    /**
     * Receives a serialized payload as raw bytes, the receive half of
     * send_bytes.
     */
    status receive_bytes(void* data, std::size_t max_count, int source, int tag)
    {
        return this->receive(buffer_view<char>{static_cast<char*>(data), max_count}, source, tag);
    }

    /**
     * Non-blocking send. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> isend(buffer_view<const T> data, int destination, int tag)
    {
        if (!this->accepts(data))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        return this->isend_impl(data.data, data.count, tag_of<T>(), destination, tag);
    }

    /**
     * Non-blocking receive. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> ireceive(buffer_view<T> data, int source, int tag)
    {
        if (!this->accepts(data))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        return this->ireceive_impl(data.data, data.count, tag_of<T>(), source, tag);
    }

    /**
     * Broadcasts data.count elements from root to every rank, in place.
     * Every rank must call with the same count and root.
     */
    template <typename T> status broadcast(buffer_view<T> data, int root)
    {
        if (!this->accepts(data))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (root < 0 || root >= this->size())
        {
            return status::FAILURE;
        }
        return this->broadcast_impl(data.data, data.count, tag_of<T>(), root);
    }

    /**
     * Non-blocking broadcast. The request reports the outcome on wait().
     */
    template <typename T> std::unique_ptr<request> ibroadcast(buffer_view<T> data, int root)
    {
        if (!this->accepts(data))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (root < 0 || root >= this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->ibroadcast_impl(data.data, data.count, tag_of<T>(), root);
    }

    /**
     * Reduces input.count elements across every rank with op. Only root
     * reads the result. input.count must equal output.count.
     */
    template <typename T>
    status reduce(buffer_view<const T> input, buffer_view<T> output, reduction op, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (input.count != output.count || root < 0 || root >= this->size())
        {
            return status::FAILURE;
        }
        return this->reduce_impl(input.data, output.data, input.count, tag_of<T>(), op, root);
    }

    /**
     * Non-blocking reduce. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> ireduce(
        buffer_view<const T> input, buffer_view<T> output, reduction op, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (input.count != output.count || root < 0 || root >= this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->ireduce_impl(input.data, output.data, input.count, tag_of<T>(), op, root);
    }

    /**
     * Gathers input.count elements from every rank onto root, stored in
     * rank order. On root, output.count must be input.count * size(); on
     * other ranks output is not read.
     */
    template <typename T> status gather(buffer_view<const T> input, buffer_view<T> output, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (root < 0 || root >= this->size())
        {
            return status::FAILURE;
        }
        if (this->rank() == root && output.count != input.count * this->size())
        {
            return status::FAILURE;
        }
        return this->gather_impl(input.data, output.data, input.count, tag_of<T>(), root);
    }

    /**
     * Non-blocking gather. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> igather(buffer_view<const T> input, buffer_view<T> output, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (root < 0 || root >= this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        if (this->rank() == root && output.count != input.count * this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->igather_impl(input.data, output.data, input.count, tag_of<T>(), root);
    }

    /**
     * Gathers input.count elements from every rank onto every rank, stored
     * in rank order. output.count must be input.count * size().
     */
    template <typename T> status all_gather(buffer_view<const T> input, buffer_view<T> output)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (output.count != input.count * this->size())
        {
            return status::FAILURE;
        }
        return this->all_gather_impl(input.data, output.data, input.count, tag_of<T>());
    }

    /**
     * Non-blocking all_gather. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> iall_gather(buffer_view<const T> input, buffer_view<T> output)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (output.count != input.count * this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->iall_gather_impl(input.data, output.data, input.count, tag_of<T>());
    }

    /**
     * Scatters root's input across the ranks: every rank receives
     * output.count elements, the i-th chunk of input on root. On root,
     * input.count must be output.count * size(); on other ranks input is
     * not read.
     */
    template <typename T>
    status scatter(buffer_view<const T> input, buffer_view<T> output, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (root < 0 || root >= this->size())
        {
            return status::FAILURE;
        }
        if (this->rank() == root && input.count != output.count * this->size())
        {
            return status::FAILURE;
        }
        return this->scatter_impl(input.data, output.data, output.count, tag_of<T>(), root);
    }

    /**
     * Non-blocking scatter. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> iscatter(buffer_view<const T> input, buffer_view<T> output, int root)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (root < 0 || root >= this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        if (this->rank() == root && input.count != output.count * this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->iscatter_impl(input.data, output.data, output.count, tag_of<T>(), root);
    }

    /**
     * Reduces input across every rank with op and leaves the result in
     * output on every rank. input.count must equal output.count.
     */
    template <typename T>
    status all_reduce(buffer_view<const T> input, buffer_view<T> output, reduction op)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (input.count != output.count)
        {
            return status::FAILURE;
        }
        return this->all_reduce_impl(input.data, output.data, input.count, tag_of<T>(), op);
    }

    /**
     * Non-blocking all_reduce. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> iall_reduce(
        buffer_view<const T> input, buffer_view<T> output, reduction op)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (input.count != output.count)
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->iall_reduce_impl(input.data, output.data, input.count, tag_of<T>(), op);
    }

    /**
     * Reduces input across every rank with op and scatters the result:
     * rank i receives the i-th chunk of output.count elements. input.count
     * must be output.count * size().
     */
    template <typename T>
    status reduce_scatter(buffer_view<const T> input, buffer_view<T> output, reduction op)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (input.count != output.count * this->size())
        {
            return status::FAILURE;
        }
        return this->reduce_scatter_impl(input.data, output.data, output.count, tag_of<T>(), op);
    }

    /**
     * Non-blocking reduce_scatter. The request reports the outcome on
     * wait().
     */
    template <typename T>
    std::unique_ptr<request> ireduce_scatter(
        buffer_view<const T> input, buffer_view<T> output, reduction op)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (input.count != output.count * this->size())
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->ireduce_scatter_impl(input.data, output.data, output.count, tag_of<T>(), op);
    }

    /**
     * Exchanges equal-size chunks between every pair of ranks: rank i
     * sends chunk j of input to rank j and receives chunk i of rank j's
     * input. input.count must equal output.count and be divisible by
     * size().
     */
    template <typename T> status all_to_all(buffer_view<const T> input, buffer_view<T> output)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (input.count != output.count || input.count % this->size() != 0)
        {
            return status::FAILURE;
        }
        return this->all_to_all_impl(
            input.data, output.data, input.count / this->size(), tag_of<T>());
    }

    /**
     * Non-blocking all_to_all. The request reports the outcome on wait().
     */
    template <typename T>
    std::unique_ptr<request> iall_to_all(buffer_view<const T> input, buffer_view<T> output)
    {
        if (!this->accepts(input) || !this->accepts(output))
        {
            return make_immediate_request(status::UNSUPPORTED_OPERATION);
        }
        if (input.count != output.count || input.count % this->size() != 0)
        {
            return make_immediate_request(status::FAILURE);
        }
        return this->iall_to_all_impl(
            input.data, output.data, input.count / this->size(), tag_of<T>());
    }

    /**
     * Blocks until every rank in the group has reached this call.
     */
    virtual void barrier() = 0;

    /**
     * Non-blocking barrier. The request reports completion on wait().
     */
    std::unique_ptr<request> ibarrier() { return this->ibarrier_impl(); }

    /**
     * Splits this communicator the way MPI_Comm_split does: ranks passing
     * the same color land in the same subgroup, ordered by key. Every rank
     * must call. Returns nullptr on a rank whose color places it in no
     * group (color -1, the MPI_UNDEFINED convention). The new communicator
     * is owned by the caller and must not outlive the runtime.
     */
    virtual std::unique_ptr<communicator> split(int color, int key) = 0;

protected:
    communicator() = default;

private:
    template <typename View> bool accepts(const View& view) const noexcept
    {
        return view.space == this->buffer_space();
    }

    template <typename T> static constexpr scalar_type tag_of()
    {
        return scalar_type_of<std::remove_cv_t<T>>::value;
    }

    virtual status send_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) = 0;
    virtual status receive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) = 0;
    virtual std::unique_ptr<request> isend_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) = 0;
    virtual std::unique_ptr<request> ireceive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag)                = 0;
    virtual status broadcast_impl(void* data, std::size_t count, scalar_type type, int root) = 0;
    virtual std::unique_ptr<request> ibroadcast_impl(
        void* data, std::size_t count, scalar_type type, int root) = 0;
    virtual status                   reduce_impl(const void* input,
                          void*                              output,
                          std::size_t                        count,
                          scalar_type                        type,
                          reduction                          op,
                          int                                root)                                = 0;
    virtual std::unique_ptr<request> ireduce_impl(const void* input,
        void*                                                 output,
        std::size_t                                           count,
        scalar_type                                           type,
        reduction                                             op,
        int                                                   root)                                                  = 0;
    virtual status                   gather_impl(
                          const void* input, void* output, std::size_t count, scalar_type type, int root) = 0;
    virtual std::unique_ptr<request> igather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) = 0;
    virtual status all_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) = 0;
    virtual std::unique_ptr<request> iall_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) = 0;
    virtual status scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) = 0;
    virtual std::unique_ptr<request> iscatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) = 0;
    virtual status all_reduce_impl(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op) = 0;
    virtual std::unique_ptr<request> iall_reduce_impl(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op) = 0;
    virtual status reduce_scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op) = 0;
    virtual std::unique_ptr<request> ireduce_scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op) = 0;
    virtual status all_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) = 0;
    virtual std::unique_ptr<request> iall_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) = 0;
    virtual std::unique_ptr<request> ibarrier_impl()                          = 0;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_COMMUNICATOR_H
