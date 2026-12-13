// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   local_communicator.h
 * @brief  Single-process backend of the typed API.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_COMMUNICATOR_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_COMMUNICATOR_H

#include "capabilities.h"
#include "communicator.h"

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Single-process backend, the typed counterpart of the legacy
 * parallel_dummy_controller. send / receive report status::FAILURE because
 * there is no peer; the collectives reduce to copies or no-ops, so call
 * sites written for many ranks still run and produce a result on one
 * process. split() returns another single-process communicator.
 */
class PARALLEL_COMMUNICATOR_API local_communicator final : public communicator
{
public:
    local_communicator();

    int rank() const noexcept override { return 0; }
    int size() const noexcept override { return 1; }

    backend get_backend() const noexcept override { return backend::LOCAL; }

    const capabilities& get_capabilities() const noexcept override { return capabilities_; }

    void barrier() override {}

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

    capabilities capabilities_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_COMMUNICATOR_H
