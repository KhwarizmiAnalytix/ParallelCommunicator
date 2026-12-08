// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   rccl_runtime.h
 * @brief  RAII runtime for the RCCL backend.
 *
 * Original work. RCCL is linked, not copied. ProcessGroupRCCL was a
 * design reference only. See NOTICE.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RCCL_RCCL_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RCCL_RCCL_RUNTIME_H

#include "runtime.h"
#include "store.h"

#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API_RCCL
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API_RCCL

namespace parallel_communicator
{

class communicator;

/**
 * RAII runtime for RCCL on one HIP device. The contract matches
 * nccl_runtime: device buffers only (memory_space::HIP), no tagged
 * point-to-point, collectives and split() supported. Requires an RCCL
 * build that exposes the NCCL 2.18-compatible C API, including
 * ncclCommSplit.
 *
 * create() throws std::runtime_error when RCCL or HIP rejects init.
 */
class PARALLEL_COMMUNICATOR_API rccl_runtime final : public runtime
{
public:
    static std::unique_ptr<rccl_runtime> create(
        std::shared_ptr<store> rendezvous, int rank, int size, int device_id);

    ~rccl_runtime() override;

    rccl_runtime(const rccl_runtime&)            = delete;
    rccl_runtime& operator=(const rccl_runtime&) = delete;

    communicator& world() override;
    backend       get_backend() const noexcept override { return backend::RCCL; }

private:
    rccl_runtime() = default;

    std::unique_ptr<communicator> world_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RCCL_RCCL_RUNTIME_H
