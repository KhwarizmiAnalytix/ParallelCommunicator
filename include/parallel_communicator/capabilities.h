// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   capabilities.h
 * @brief  Feature set of one backend instance.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_CAPABILITIES_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_CAPABILITIES_H

namespace parallel_communicator
{

/**
 * Feature set of one backend instance. Query it before use: an operation
 * outside the capabilities returns status::UNSUPPORTED_OPERATION instead of
 * silently emulating the operation. The explicit-failure contract follows
 * c10d's Backend; see NOTICE for design provenance.
 */
struct capabilities
{
    /** send / receive between distinct ranks. */
    bool point_to_point = false;
    /** isend / ireceive returning a pending request. */
    bool non_blocking = false;
    /** Point-to-point messages carry a user tag. */
    bool tagged_messages = true;
    /** broadcast, reduce, gather, all_gather, scatter, all_reduce, barrier. */
    bool collectives = true;
    /** iall_reduce and the other non-blocking collectives. */
    bool non_blocking_collectives = false;
    /** reduce_scatter and all_to_all. */
    bool reduce_scatter_all_to_all = false;
    /** split(color, key) creating subgroup communicators. */
    bool subgroups = false;
    /** buffer_view with a space other than memory_space::HOST. */
    bool device_memory = false;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_CAPABILITIES_H
