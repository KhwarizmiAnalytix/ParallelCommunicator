// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_sub_communicator
 * @brief   Provides communication on a process group.
 *
 *
 *
 * This class provides an implementation for communicating on process groups.
 * In general, you should never use this class directly.  Instead, use the
 * parallel_multi_process_controller::CreateSubController method.
 *
 *
 * @bug
 * Because all communication is delegated to the original parallel_communicator,
 * any error will report process ids with respect to the original
 * parallel_communicator, not this parallel_communicator that was actually used.
 *
 * @sa
 * parallel_communicator, parallel_multi_process_controller
 *
 */

#ifndef parallel_sub_communicator_h
#define parallel_sub_communicator_h

#include "parallel_communicator.h"

namespace parallel_communicator
{
class parallel_process_group;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_sub_communicator : public parallel_communicator
{
public:
    MACRO_CORE_TYPE(parallel_sub_communicator, parallel_communicator);
    static parallel_sub_communicator* New();
    //@{
    /**
     * Set/get the group on which communication will happen.
     */
    MACRO_PARALLEL_GET_OBJECT(Group, parallel_process_group);
    virtual void SetGroup(parallel_process_group* group);
    //@}

    //@{
    /**
     * Implementation for abstract supercalss.
     */
    int SendVoidArray(
        const void* data, int64_t length, int type, int remoteHandle, int tag) override;
    int ReceiveVoidArray(void* data, int64_t length, int type, int remoteHandle, int tag) override;
    //@}

protected:
    parallel_sub_communicator();
    ~parallel_sub_communicator() override;
    parallel_process_group* Group;

private:
    parallel_sub_communicator(const parallel_sub_communicator&) = delete;
    void operator=(const parallel_sub_communicator&)            = delete;
};
}  // namespace parallel_communicator

#endif  // parallel_sub_communicator_h
