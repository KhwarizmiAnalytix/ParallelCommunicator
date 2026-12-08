// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "traced_communicator.h"

#include <chrono>
#include <utility>

namespace parallel_communicator
{

namespace
{

/**
 * Request wrapper that emits exactly one trace event: at wait(), at
 * cancel(), or at destruction, whichever comes first. An un-awaited
 * request is reported with status::FAILURE.
 */
class traced_request final : public request
{
public:
    traced_request(const char*         operation,
        std::size_t                    count,
        scalar_type                    type,
        std::unique_ptr<request>       inner,
        traced_communicator::sink_type sink)
        : operation_(operation), count_(count), type_(type), inner_(std::move(inner)),
          sink_(std::move(sink)), posted_(std::chrono::steady_clock::now())
    {
    }

    ~traced_request() override
    {
        try
        {
            emit(status::FAILURE);
        }
        catch (...)
        {
            // A throwing sink must never escape a destructor.
            (void)0;
        }
    }

    bool test() override { return inner_->test(); }

    status wait() override
    {
        status result = inner_->wait();
        emit(result);
        return result;
    }

    status cancel() override
    {
        status result = inner_->cancel();
        emit(status::FAILURE);
        return result;
    }

private:
    void emit(status result)
    {
        if (emitted_)
        {
            return;
        }
        emitted_ = true;
        const double elapsed =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - posted_)
                .count();
        sink_(trace_event{operation_, count_, type_, result, elapsed});
    }

    const char*                           operation_;
    std::size_t                           count_;
    scalar_type                           type_;
    std::unique_ptr<request>              inner_;
    traced_communicator::sink_type        sink_;
    std::chrono::steady_clock::time_point posted_;
    bool                                  emitted_ = false;
};

}  // namespace

traced_communicator::traced_communicator(communicator& inner, sink_type sink)
    : inner_(inner), sink_(std::move(sink))
{
}

void traced_communicator::barrier()
{
    trace("barrier",
        0,
        scalar_type::VOID,
        [&]
        {
            inner_.barrier();
            return status::SUCCESS;
        });
}

std::unique_ptr<communicator> traced_communicator::split(int color, int key)
{
    std::unique_ptr<communicator> sub = inner_.split(color, key);
    if (sub == nullptr)
    {
        return nullptr;
    }
    std::unique_ptr<traced_communicator> wrapper(new traced_communicator(*sub, sink_));
    wrapper->owned_inner_ = std::move(sub);
    return wrapper;
}

std::unique_ptr<request> traced_communicator::trace_request(
    const char* operation, std::size_t count, scalar_type type, std::unique_ptr<request> inner)
{
    return std::make_unique<traced_request>(operation, count, type, std::move(inner), sink_);
}

status traced_communicator::send_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    return trace(
        "send", count, type, [&] { return inner_.send_impl(data, count, type, destination, tag); });
}

status traced_communicator::receive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    return trace("receive",
        count,
        type,
        [&] { return inner_.receive_impl(data, count, type, source, tag); });
}

std::unique_ptr<request> traced_communicator::isend_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    return trace_request(
        "isend", count, type, inner_.isend_impl(data, count, type, destination, tag));
}

std::unique_ptr<request> traced_communicator::ireceive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    return trace_request(
        "ireceive", count, type, inner_.ireceive_impl(data, count, type, source, tag));
}

status traced_communicator::broadcast_impl(
    void* data, std::size_t count, scalar_type type, int root)
{
    return trace(
        "broadcast", count, type, [&] { return inner_.broadcast_impl(data, count, type, root); });
}

std::unique_ptr<request> traced_communicator::ibroadcast_impl(
    void* data, std::size_t count, scalar_type type, int root)
{
    return trace_request(
        "ibroadcast", count, type, inner_.ibroadcast_impl(data, count, type, root));
}

status traced_communicator::reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    return trace("reduce",
        count,
        type,
        [&] { return inner_.reduce_impl(input, output, count, type, op, root); });
}

std::unique_ptr<request> traced_communicator::ireduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    return trace_request(
        "ireduce", count, type, inner_.ireduce_impl(input, output, count, type, op, root));
}

status traced_communicator::gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return trace("gather",
        count,
        type,
        [&] { return inner_.gather_impl(input, output, count, type, root); });
}

std::unique_ptr<request> traced_communicator::igather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return trace_request(
        "igather", count, type, inner_.igather_impl(input, output, count, type, root));
}

status traced_communicator::all_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    return trace("all_gather",
        count,
        type,
        [&] { return inner_.all_gather_impl(input, output, count, type); });
}

std::unique_ptr<request> traced_communicator::iall_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    return trace_request(
        "iall_gather", count, type, inner_.iall_gather_impl(input, output, count, type));
}

status traced_communicator::scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return trace("scatter",
        count,
        type,
        [&] { return inner_.scatter_impl(input, output, count, type, root); });
}

std::unique_ptr<request> traced_communicator::iscatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return trace_request(
        "iscatter", count, type, inner_.iscatter_impl(input, output, count, type, root));
}

status traced_communicator::all_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return trace("all_reduce",
        count,
        type,
        [&] { return inner_.all_reduce_impl(input, output, count, type, op); });
}

std::unique_ptr<request> traced_communicator::iall_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return trace_request(
        "iall_reduce", count, type, inner_.iall_reduce_impl(input, output, count, type, op));
}

status traced_communicator::reduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return trace("reduce_scatter",
        count,
        type,
        [&] { return inner_.reduce_scatter_impl(input, output, count, type, op); });
}

std::unique_ptr<request> traced_communicator::ireduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return trace_request("ireduce_scatter",
        count,
        type,
        inner_.ireduce_scatter_impl(input, output, count, type, op));
}

status traced_communicator::all_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    return trace("all_to_all",
        chunk,
        type,
        [&] { return inner_.all_to_all_impl(input, output, chunk, type); });
}

std::unique_ptr<request> traced_communicator::iall_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    return trace_request(
        "iall_to_all", chunk, type, inner_.iall_to_all_impl(input, output, chunk, type));
}

std::unique_ptr<request> traced_communicator::ibarrier_impl()
{
    return trace_request("ibarrier", 0, scalar_type::VOID, inner_.ibarrier_impl());
}

}  // namespace parallel_communicator
