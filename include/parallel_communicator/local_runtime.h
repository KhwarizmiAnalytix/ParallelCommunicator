// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   local_runtime.h
 * @brief  Single-process runtime of the typed API.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_RUNTIME_H

#include "local_communicator.h"
#include "runtime.h"

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Single-process runtime. Construction and destruction have no side
 * effects; world() is a local_communicator with one rank.
 */
class PARALLEL_COMMUNICATOR_API local_runtime final : public runtime
{
public:
    local_runtime() = default;

    communicator& world() override { return communicator_; }
    backend       get_backend() const noexcept override { return backend::LOCAL; }

private:
    local_communicator communicator_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_RUNTIME_H
