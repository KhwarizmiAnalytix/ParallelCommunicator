// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   status.h
 * @brief  Return-value error contract of the typed communication API.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STATUS_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STATUS_H

#include <cstdint>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Outcome of a communication call. Expected failures are reported through
 * this return value, not through exceptions. UNSUPPORTED_OPERATION means
 * the operation is outside the backend's capabilities and was rejected
 * without attempting a fallback.
 */
enum class status : std::uint8_t
{
    SUCCESS,
    FAILURE,
    UNSUPPORTED_OPERATION
};

/**
 * Returns a static string naming the status, for logging.
 */
PARALLEL_COMMUNICATOR_API const char* to_string(status value);

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STATUS_H
