// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   traced_communicator.h
 * @brief  Decorator adding communication tracing to any communicator.
 *
 * traced_communicator wraps another communicator and reports every
 * completed operation to a sink: blocking calls report when they return,
 * non-blocking calls report when their request completes (wait, cancel, or
 * destruction, whichever comes first). The sink is a std::function, so any
 * logger fits — including the Logging project, which is the intended
 * production sink. No backend or logger dependency is introduced.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TRACED_COMMUNICATOR_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TRACED_COMMUNICATOR_H

#include "capabilities.h"
#include "communicator.h"

#include <chrono>
#include <functional>
#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * One completed operation. count is in elements; type is scalar_type::VOID
 * for operations without a payload type. elapsed_ms covers the blocking
 * call, or the time from posting to completion for non-blocking ones.
 */
struct trace_event
{
    const char* operation;
    std::size_t count;
    scalar_type type;
    status      result;
    double      elapsed_ms;
};

class PARALLEL_COMMUNICATOR_API traced_communicator final : public communicator
{
public:
    using sink_type = std::function<void(const trace_event&)>;

    /**
     * Wraps inner without taking ownership. Both this wrapper and inner
     * must outlive each other; in practice, wrap for the same scope.
     */
    traced_communicator(communicator& inner, sink_type sink);

    int rank() const noexcept override { return inner_.rank(); }
    int size() const noexcept override { return inner_.size(); }

    backend get_backend() const noexcept override { return inner_.get_backend(); }

    const capabilities& get_capabilities() const noexcept override
    {
        return inner_.get_capabilities();
    }

    memory_space buffer_space() const noexcept override { return inner_.buffer_space(); }

    void barrier() override;

    /**
     * Splits the inner communicator and wraps the subgroup in a
     * traced_communicator sharing this one's sink.
     */
    std::unique_ptr<communicator> split(int color, int key) override;

private:
    status send_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override;
    status receive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override;
    std::unique_ptr<request> isend_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override;
    std::unique_ptr<request> ireceive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override;
    status broadcast_impl(void* data, std::size_t count, scalar_type type, int root) override;
    std::unique_ptr<request> ibroadcast_impl(
        void* data, std::size_t count, scalar_type type, int root) override;
    status                   reduce_impl(const void* input,
                          void*                      output,
                          std::size_t                count,
                          scalar_type                type,
                          reduction                  op,
                          int                        root) override;
    std::unique_ptr<request> ireduce_impl(const void* input,
        void*                                         output,
        std::size_t                                   count,
        scalar_type                                   type,
        reduction                                     op,
        int                                           root) override;
    status                   gather_impl(
                          const void* input, void* output, std::size_t count, scalar_type type, int root) override;
    std::unique_ptr<request> igather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override;
    status all_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override;
    std::unique_ptr<request> iall_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override;
    status scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override;
    std::unique_ptr<request> iscatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override;
    status                   all_reduce_impl(const void* input,
                          void*                          output,
                          std::size_t                    count,
                          scalar_type                    type,
                          reduction                      op) override;
    std::unique_ptr<request> iall_reduce_impl(const void* input,
        void*                                             output,
        std::size_t                                       count,
        scalar_type                                       type,
        reduction                                         op) override;
    status                   reduce_scatter_impl(const void* input,
                          void*                              output,
                          std::size_t                        count,
                          scalar_type                        type,
                          reduction                          op) override;
    std::unique_ptr<request> ireduce_scatter_impl(const void* input,
        void*                                                 output,
        std::size_t                                           count,
        scalar_type                                           type,
        reduction                                             op) override;
    status                   all_to_all_impl(
                          const void* input, void* output, std::size_t chunk, scalar_type type) override;
    std::unique_ptr<request> iall_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) override;
    std::unique_ptr<request> ibarrier_impl() override;

    /**
     * Times call, emits an event with its outcome, and returns the outcome.
     */
    template <typename F>
    status trace(const char* operation, std::size_t count, scalar_type type, F&& call)
    {
        const auto   start  = std::chrono::steady_clock::now();
        status       result = call();
        const double elapsed =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count();
        sink_(trace_event{operation, count, type, result, elapsed});
        return result;
    }

    std::unique_ptr<request> trace_request(
        const char* operation, std::size_t count, scalar_type type, std::unique_ptr<request> inner);

    communicator&                 inner_;
    sink_type                     sink_;
    std::unique_ptr<communicator> owned_inner_;  ///< Set only on split() results.
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TRACED_COMMUNICATOR_H
