// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "mpi/mpi_runtime.h"

#include "mpi_controller.h"

namespace parallel_communicator
{

std::unique_ptr<mpi_runtime> mpi_runtime::create(int* argc, char*** argv)
{
    return std::unique_ptr<mpi_runtime>(new mpi_runtime(argc, argv, false));
}

std::unique_ptr<mpi_runtime> mpi_runtime::create_external(int* argc, char*** argv)
{
    return std::unique_ptr<mpi_runtime>(new mpi_runtime(argc, argv, true));
}

mpi_runtime::mpi_runtime(int* argc, char*** argv, bool external)
    : controller_(mpi_controller::New(), detail::release<mpi_controller>), external_(external)
{
    if (external_)
    {
        controller_->Initialize(argc, argv, 1);
    }
    else
    {
        controller_->Initialize(argc, argv);
    }
    facade_ = std::make_unique<mpi_facade_communicator>(
        controller_->GetCommunicator(), controller_.get());
}

mpi_runtime::~mpi_runtime()
{
    facade_.reset();
    if (external_)
    {
        controller_->Finalize(1);
    }
    else
    {
        controller_->Finalize();
    }
}

}  // namespace parallel_communicator
