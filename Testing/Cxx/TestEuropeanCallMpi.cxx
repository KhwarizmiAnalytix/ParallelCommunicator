// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: MIT

#include "EuropeanCallCheck.h"
#include "mpi/mpi_runtime.h"

#include <iostream>

int TestEuropeanCallMpi(int argc, char* argv[])
{
    auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
    if (!runtime)
    {
        std::cerr << "mpi_runtime::create failed\n";
        return 1;
    }
    return CheckEuropeanCallPrice(runtime->world());
}
