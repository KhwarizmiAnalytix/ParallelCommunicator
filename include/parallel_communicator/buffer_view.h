// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   buffer_view.h
 * @brief  Non-owning typed buffer view passed to communication calls.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_BUFFER_VIEW_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_BUFFER_VIEW_H

#include "types.h"

#include <cstddef>

namespace parallel_communicator
{

/**
 * Non-owning view of a typed buffer. The caller keeps ownership of the
 * memory and must keep it alive until the operation — including any
 * asynchronous request — has completed.
 *
 * count is a number of elements, not bytes. space selects the memory
 * the pointer lives in. Each backend accepts one space, reported by
 * communicator::buffer_space(): HOST for the local, MPI, and Gloo
 * backends, CUDA for NCCL, and HIP for RCCL.
 */
template <typename T> struct buffer_view
{
    T*           data;
    std::size_t  count;
    memory_space space     = memory_space::HOST;
    int          device_id = 0;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_BUFFER_VIEW_H
