// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_dummy_communicator
 * @brief   Dummy controller for single process applications.
 *
 *
 *
 * This is a dummy parallel_communicator, which can be used by applications that always
 * require a controller but are also compiled on systems without threads or MPI.
 * Because there is always only one process, no real communication takes place.
 *
 */

#ifndef parallel_dummy_communicator_h
#define parallel_dummy_communicator_h

#include "exception.h"
#include "parallel_communicator.h"

namespace parallel_communicator
{

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_dummy_communicator : public parallel_communicator
{
public:
    MACRO_CORE_TYPE(parallel_dummy_communicator, parallel_communicator);
    static parallel_dummy_communicator* New();
    //@{
    /**
     * Since there is no one to communicate with, these methods just report an
     * error.
     */
    int SendVoidArray(const void*, int64_t, int, int, int) override
    {
        MACRO_LOG_WARNING("There is no one to send to.");
        return 0;
    }
    int ReceiveVoidArray(void*, int64_t, int, int, int) override
    {
        MACRO_LOG_WARNING("There is no one to receive from.");
        return 0;
    }
    //@}

private:
    parallel_dummy_communicator();
    ~parallel_dummy_communicator() override                         = default;
    parallel_dummy_communicator(const parallel_dummy_communicator&) = delete;
    void operator=(const parallel_dummy_communicator&)              = delete;
};
}  // namespace parallel_communicator

#endif  // parallel_dummy_communicator_h
