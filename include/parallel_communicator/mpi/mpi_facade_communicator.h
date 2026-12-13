// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   mpi_facade_communicator.h
 * @brief  Typed communicator facade over the legacy MPI communicator.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_FACADE_COMMUNICATOR_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_FACADE_COMMUNICATOR_H

#include "capabilities.h"
#include "communicator.h"

#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API_MPI

namespace parallel_communicator
{

class parallel_communicator;
class mpi_communicator;
class mpi_controller;

/**
 * Typed communicator over a legacy parallel_communicator driven by MPI.
 * Blocking calls forward to the legacy void-array entry points, which the
 * MPI backend already implements with native MPI collectives; non-blocking
 * point-to-point calls forward to the legacy NoBlock methods and therefore
 * cover the scalar types those methods support (int, unsigned long, the
 * char types, float, and double). Non-blocking collectives, reduce_scatter,
 * and all_to_all call the native MPI operations on the wrapped
 * communicator's handle — the legacy wrapper exposes no entry point for
 * them, but the underlying communicator is the same one.
 *
 * Counts above INT_MAX are rejected with status::FAILURE: the legacy MPI
 * backend enforces that limit internally. A chunked or MPI_Count-based
 * large-count path is tracked as future work.
 *
 * The facade does not own the legacy controller behind a communicator
 * handed out by mpi_runtime; split() results do own theirs. In both cases
 * the communicator must not outlive the runtime.
 */
class PARALLEL_COMMUNICATOR_API mpi_facade_communicator final : public communicator
{
public:
    /**
     * Wraps the controller's communicator without taking ownership of the
     * controller.
     */
    mpi_facade_communicator(parallel_communicator* legacy, mpi_controller* controller);

    /**
     * Wraps the controller's communicator and takes ownership of the
     * controller. Used by split().
     */
    static std::unique_ptr<mpi_facade_communicator> create_owning(mpi_controller* controller);

    int rank() const noexcept override;
    int size() const noexcept override;

    backend get_backend() const noexcept override { return backend::MPI; }

    const capabilities& get_capabilities() const noexcept override { return capabilities_; }

    void barrier() override;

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

    parallel_communicator*          legacy_;      ///< Non-owning; owned by controller_.
    mpi_communicator*               mpi_;         ///< Non-owning; null when legacy_ is not MPI.
    mpi_controller*                 controller_;  ///< Non-owning; owned by the runtime or owned_.
    std::shared_ptr<mpi_controller> owned_;  ///< Keeps a split controller alive; null on world.
    capabilities                    capabilities_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_FACADE_COMMUNICATOR_H
