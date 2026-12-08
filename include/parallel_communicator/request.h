// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   request.h
 * @brief  Handle of one pending non-blocking operation.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_REQUEST_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_REQUEST_H

#include "status.h"

#include <chrono>
#include <memory>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Handle of one pending non-blocking operation, returned by isend,
 * ireceive, and iall_reduce. The referenced buffer stays owned by the
 * caller and must stay alive until wait() has returned.
 *
 * Lifetime: a request may outlive the runtime that produced it — destroying
 * the handle is always safe — but no method may be called after the backend
 * is finalized.
 */
class PARALLEL_COMMUNICATOR_API request
{
public:
    virtual ~request() = default;

    /**
     * Non-blocking completion check. True means wait() would not block.
     */
    virtual bool test() = 0;

    /**
     * Convenience form of test(), matching the c10d Work naming.
     */
    bool is_completed() { return this->test(); }

    /**
     * Blocks until the operation completes and returns its outcome.
     * Backend failures surface here, not at the call that produced the
     * request.
     */
    virtual status wait() = 0;

    /**
     * Polls test() until the operation completes or the timeout elapses.
     * Returns true when the operation completed, false on timeout.
     *
     * A timeout does NOT cancel the operation and does not unblock peer
     * ranks: MPI has no collective abort. Use cancel() to abandon a
     * point-to-point request that will never be matched.
     */
    bool wait_for(std::chrono::milliseconds timeout);

    /**
     * Abandons the operation. After cancel(), test() is true and wait()
     * reports status::FAILURE without touching the backend. Cancel is for
     * point-to-point requests; cancelling a completed or collective
     * request is a no-op that reports status::FAILURE.
     */
    virtual status cancel() = 0;

protected:
    request()                          = default;
    request(const request&)            = delete;
    request& operator=(const request&) = delete;
    request(request&&)                 = delete;
    request& operator=(request&&)      = delete;
};

/**
 * Returns a request that is already complete with the given outcome. Used
 * by backends to report an operation that failed before it was posted.
 */
PARALLEL_COMMUNICATOR_API std::unique_ptr<request> make_immediate_request(status outcome);

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_REQUEST_H
