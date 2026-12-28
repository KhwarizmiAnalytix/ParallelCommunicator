// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_process_group.h"

#include <algorithm>

#include "parallel_communicator.h"
#include "parallel_multi_process_controller.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_process_group);

//-----------------------------------------------------------------------------
parallel_process_group::parallel_process_group()
{
    Communicator = nullptr;

    this->ProcessIds         = nullptr;
    this->NumberOfProcessIds = 0;
}

parallel_process_group::~parallel_process_group()
{
    this->SetCommunicator(nullptr);
}

//-----------------------------------------------------------------------------
void parallel_process_group::Initialize(parallel_multi_process_controller* controller)
{
    this->Initialize(controller->GetCommunicator());
}

void parallel_process_group::Initialize(parallel_communicator* parallel_communicator)
{
    this->SetCommunicator(parallel_communicator);

    this->NumberOfProcessIds = Communicator->GetNumberOfProcesses();
    for (int i = 0; i < this->NumberOfProcessIds; i++)
    {
        this->ProcessIds[i] = i;
    }
}

//-----------------------------------------------------------------------------
void parallel_process_group::SetCommunicator(parallel_communicator* communicator)
{
    // Adjust ProcessIds array.
    int* newProcessIds         = nullptr;
    int  newNumberOfProcessIds = 0;
    if (communicator)
    {
        newProcessIds         = new int[communicator->GetNumberOfProcesses()];
        newNumberOfProcessIds = communicator->GetNumberOfProcesses();
        if (newNumberOfProcessIds > this->NumberOfProcessIds)
        {
            newNumberOfProcessIds = this->NumberOfProcessIds;
        }
    }
    if (this->ProcessIds)
    {
        std::copy(newProcessIds, newProcessIds + newNumberOfProcessIds, this->ProcessIds);
    }
    if (Communicator)
    {
        delete[] this->ProcessIds;
    }
    this->ProcessIds         = newProcessIds;
    this->NumberOfProcessIds = newNumberOfProcessIds;

    MACRO_PARALLEL_SET_OBJECT_BODY(Communicator, parallel_communicator, communicator);
}

//-----------------------------------------------------------------------------
int parallel_process_group::GetLocalProcessId()
{
    if (Communicator)
    {
        return this->FindProcessId(Communicator->GetLocalProcessId());
    }
    else
    {
        return -1;
    }
}

//-----------------------------------------------------------------------------
int parallel_process_group::FindProcessId(int processId)
{
    for (int i = 0; i < this->NumberOfProcessIds; i++)
    {
        if (this->ProcessIds[i] == processId)
        {
            return i;
        }
    }
    return -1;
}

//-----------------------------------------------------------------------------
int parallel_process_group::AddProcessId(int processId)
{
    int loc = this->FindProcessId(processId);
    if (loc < 0)
    {
        loc                   = this->NumberOfProcessIds++;
        this->ProcessIds[loc] = processId;
        // this->Modified();
    }
    return loc;
}

//-----------------------------------------------------------------------------
int parallel_process_group::RemoveProcessId(int processId)
{
    int loc = this->FindProcessId(processId);
    if (loc < 0)
    {
        return 0;
    }

    this->NumberOfProcessIds--;
    for (int i = loc; i < this->NumberOfProcessIds; i++)
    {
        this->ProcessIds[i] = this->ProcessIds[i + 1];
    }
    // this->Modified();
    return 1;
}

//-----------------------------------------------------------------------------
void parallel_process_group::RemoveAllProcessIds()
{
    if (this->NumberOfProcessIds > 0)
    {
        this->NumberOfProcessIds = 0;
        // this->Modified();
    }
}

//-----------------------------------------------------------------------------
void parallel_process_group::Copy(parallel_process_group* group)
{
    this->SetCommunicator(group->Communicator);
    this->NumberOfProcessIds = group->NumberOfProcessIds;
    for (int i = 0; i < this->NumberOfProcessIds; i++)
    {
        this->ProcessIds[i] = group->ProcessIds[i];
    }
}
}  // namespace parallel_communicator