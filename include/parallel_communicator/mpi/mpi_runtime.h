// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   mpi_runtime.h
 * @brief  RAII runtime for the MPI backend.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_RUNTIME_H

#include "mpi/mpi_facade_communicator.h"
#include "runtime.h"

#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API_MPI

namespace parallel_communicator
{

class mpi_controller;

/**
 * RAII runtime for the MPI backend. create() initializes MPI through the
 * legacy controller and the destructor finalizes it once; create_external()
 * is for processes where another library owns MPI_Init and MPI_Finalize.
 * One process should hold at most one mpi_runtime, matching the legacy
 * controller's single-init / single-finalize contract.
 */
class PARALLEL_COMMUNICATOR_API mpi_runtime final : public runtime
{
public:
    /**
     * Creates a runtime that calls MPI_Init on construction and
     * MPI_Finalize on destruction.
     */
    static std::unique_ptr<mpi_runtime> create(int* argc, char*** argv);

    /**
     * Creates a runtime for a process where MPI_Init already happened and
     * someone else will call MPI_Finalize.
     */
    static std::unique_ptr<mpi_runtime> create_external(int* argc, char*** argv);

    ~mpi_runtime() override;

    mpi_runtime(const mpi_runtime&)            = delete;
    mpi_runtime& operator=(const mpi_runtime&) = delete;

    communicator& world() override { return *facade_; }
    backend       get_backend() const noexcept override { return backend::MPI; }

private:
    mpi_runtime(int* argc, char*** argv, bool external);

    std::shared_ptr<mpi_controller>          controller_;
    std::unique_ptr<mpi_facade_communicator> facade_;
    bool                                     external_ = false;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_MPI_MPI_RUNTIME_H
