// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_sub_communicator.h"

#include "parallel_multi_process_controller.h"
#include "parallel_process_group.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_sub_communicator);

//-----------------------------------------------------------------------------
parallel_sub_communicator::parallel_sub_communicator()
{
    this->Group = nullptr;
}

parallel_sub_communicator::~parallel_sub_communicator()
{
    this->SetGroup(nullptr);
}

//-----------------------------------------------------------------------------
int parallel_sub_communicator::SendVoidArray(
    const void* data, int64_t length, int type, int remoteHandle, int tag)
{
    int realHandle = this->Group->GetProcessId(remoteHandle);
    return this->Group->GetCommunicator()->SendVoidArray(data, length, type, realHandle, tag);
}

//-----------------------------------------------------------------------------
int parallel_sub_communicator::ReceiveVoidArray(
    void* data, int64_t length, int type, int remoteHandle, int tag)
{
    int realHandle;
    if (remoteHandle == parallel_multi_process_controller::ANY_SOURCE)
    {
        realHandle = parallel_multi_process_controller::ANY_SOURCE;
    }
    else
    {
        realHandle = this->Group->GetProcessId(remoteHandle);
    }
    return this->Group->GetCommunicator()->ReceiveVoidArray(data, length, type, realHandle, tag);
}

//-----------------------------------------------------------------------------
void parallel_sub_communicator::SetGroup(parallel_process_group* group)
{
    MACRO_PARALLEL_SET_OBJECT_BODY(Group, parallel_process_group, group);

    if (this->Group)
    {
        this->local_process_id_ = this->Group->GetLocalProcessId();
        if (this->max_number_of_processes_ != this->Group->GetNumberOfProcessIds())
        {
            this->number_of_processes_ = this->max_number_of_processes_ =
                this->Group->GetNumberOfProcessIds();
        }
    }
    else
    {
        this->local_process_id_        = -1;
        this->number_of_processes_     = 0;
        this->max_number_of_processes_ = 0;
    }
}
}  // namespace parallel_communicator