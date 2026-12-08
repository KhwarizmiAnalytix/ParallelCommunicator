// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   memory_adapter.h
 * @brief  buffer_view construction from Memory project buffers.
 *
 * One-directional adapter: this header includes Memory headers; Memory
 * never includes ParallelCommunicator headers. The view is non-owning — the
 * data_ptr must outlive any operation using the view, including pending
 * asynchronous requests. Host (CPU) buffers only: device buffers gain a
 * memory_space mapping with the accelerator backend.
 *
 * Build: configure with PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS=ON and
 * PARALLEL_COMMUNICATOR_MEMORY_ROOT pointing at the Memory repository.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_MEMORY_ADAPTER_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_MEMORY_ADAPTER_H

#include "buffer_view.h"

#include <common/data_ptr.h>

namespace parallel_communicator
{

/**
 * Non-owning typed view of a Memory data_ptr allocation.
 */
template <typename T> buffer_view<T> buffer_view_from(memory::data_ptr<T>& buffer)
{
    return buffer_view<T>{buffer.data(), buffer.size()};
}

/**
 * Read-only overload.
 */
template <typename T> buffer_view<const T> buffer_view_from(const memory::data_ptr<T>& buffer)
{
    return buffer_view<const T>{buffer.data(), buffer.size()};
}

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_MEMORY_ADAPTER_H
