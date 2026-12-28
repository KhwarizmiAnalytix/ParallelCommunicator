// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_dummy_communicator.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_dummy_communicator);

//-----------------------------------------------------------------------------
parallel_dummy_communicator::parallel_dummy_communicator()
{
    this->max_number_of_processes_ = 1;
}
}  // namespace parallel_communicator