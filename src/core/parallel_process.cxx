// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_process.h"

#include "parallel_multi_process_controller.h"

namespace parallel_communicator
{
// ----------------------------------------------------------------------------
parallel_process::parallel_process()
{
    this->Controller  = nullptr;
    this->ReturnValue = 0;
}

// ----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_process::GetController()
{
    return this->Controller;
}

// ----------------------------------------------------------------------------
void parallel_process::SetController(parallel_multi_process_controller* aController)
{
    this->Controller = aController;
}

// ----------------------------------------------------------------------------
int parallel_process::GetReturnValue()
{
    return this->ReturnValue;
}
}  // namespace parallel_communicator