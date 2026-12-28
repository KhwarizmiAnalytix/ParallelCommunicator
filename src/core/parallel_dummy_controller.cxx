// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_dummy_controller.h"

#include "parallel_dummy_communicator.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_dummy_controller);

MACRO_PARALLEL_CXX_SET_OBJECT(
    parallel_dummy_controller, Communicator, parallel_communicator_, parallel_communicator);
MACRO_PARALLEL_CXX_SET_OBJECT(
    parallel_dummy_controller, RMICommunicator, RMICommunicator, parallel_communicator);

//----------------------------------------------------------------------------
parallel_dummy_controller::parallel_dummy_controller()
{
    parallel_communicator_ = parallel_dummy_communicator::New();
    this->RMICommunicator  = parallel_dummy_communicator::New();
}

parallel_dummy_controller::~parallel_dummy_controller()
{
    this->SetRMICommunicator(nullptr);
    this->SetCommunicator(nullptr);
}

//-----------------------------------------------------------------------------
void parallel_dummy_controller::SingleMethodExecute()
{
    if (this->SingleMethod)
    {
        // Should we set the global controller here?  I'm going to say no since
        // we are not really a parallel job or at the very least not the global
        // controller.

        (this->SingleMethod)(this, this->SingleData);
    }
    else
    {
        MACRO_LOG_WARNING("SingleMethod not set.");
    }
}

//-----------------------------------------------------------------------------
void parallel_dummy_controller::MultipleMethodExecute()
{
    int i = this->GetLocalProcessId();

    parallel_processFunctionType multipleMethod;
    void*                        multipleData;
    this->GetMultipleMethod(i, multipleMethod, multipleData);
    if (multipleMethod)
    {
        // Should we set the global controller here?  I'm going to say no since
        // we are not really a parallel job or at the very least not the global
        // controller.

        (multipleMethod)(this, multipleData);
    }
    else
    {
        MACRO_LOG_WARNING("MultipleMethod " << i << " not set.");
    }
}
}  // namespace parallel_communicator