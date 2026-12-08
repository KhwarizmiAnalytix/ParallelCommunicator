// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   runtime.h
 * @brief  RAII ownership of one communication backend.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RUNTIME_H

#include "types.h"

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

class communicator;

/**
 * Owns the lifetime of one communication backend: construction initializes
 * it and destruction finalizes it. world() returns the communicator for the
 * whole group; the reference stays valid while the runtime is alive.
 *
 * This replaces the legacy global controller: pass the communicator to the
 * code that needs it instead of fetching a global. Backend-specific
 * creation functions (for example mpi_runtime::create) decide who calls
 * the underlying library init and finalize entry points. The RAII
 * ownership model follows c10d's init_process_group lifecycle; see NOTICE
 * for design provenance.
 */
class PARALLEL_COMMUNICATOR_API runtime
{
public:
    virtual ~runtime() = default;

    virtual communicator& world()                      = 0;
    virtual backend       get_backend() const noexcept = 0;

protected:
    runtime()                          = default;
    runtime(const runtime&)            = delete;
    runtime& operator=(const runtime&) = delete;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_RUNTIME_H
