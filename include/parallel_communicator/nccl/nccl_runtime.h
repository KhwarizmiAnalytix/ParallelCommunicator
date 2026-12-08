// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   nccl_runtime.h
 * @brief  RAII runtime for the NCCL backend.
 *
 * Original work. NCCL is linked, not copied. ProcessGroupNCCL was a
 * design reference only. See NOTICE.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_NCCL_NCCL_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_NCCL_NCCL_RUNTIME_H

#include "runtime.h"
#include "store.h"

#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API_NCCL
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API_NCCL

namespace parallel_communicator
{

class communicator;

/**
 * RAII runtime for NCCL on one CUDA device. Every rank passes the same
 * store, its rank, and the group size. device_id is the CUDA device
 * this process uses; buffers must be memory_space::CUDA on that device.
 *
 * NCCL has no user tags, so send and receive report
 * status::UNSUPPORTED_OPERATION. Collectives, including non-blocking
 * ones, and split() are supported. A failed NCCL operation leaves the
 * communicator unusable, matching NCCL itself. Destroy subgroups
 * before the runtime. Requires NCCL 2.18 or newer (ncclCommSplit).
 *
 * create() throws std::runtime_error when NCCL or CUDA rejects init.
 */
class PARALLEL_COMMUNICATOR_API nccl_runtime final : public runtime
{
public:
    static std::unique_ptr<nccl_runtime> create(
        std::shared_ptr<store> rendezvous, int rank, int size, int device_id);

    ~nccl_runtime() override;

    nccl_runtime(const nccl_runtime&)            = delete;
    nccl_runtime& operator=(const nccl_runtime&) = delete;

    communicator& world() override;
    backend       get_backend() const noexcept override { return backend::NCCL; }

private:
    nccl_runtime() = default;

    std::unique_ptr<communicator> world_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_NCCL_NCCL_RUNTIME_H
