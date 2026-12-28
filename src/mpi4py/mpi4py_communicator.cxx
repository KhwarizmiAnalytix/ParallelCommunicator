// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "mpi4py_communicator.h"

#include <mpi4py/mpi4py.h>

#include "macros.h"
#include "mpi_communicator.h"
#include "mpi_handles.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(mpi4py_communicator);

//----------------------------------------------------------------------------
mpi4py_communicator::mpi4py_communicator() {}

//----------------------------------------------------------------------------
PyObject* mpi4py_communicator::convert_to_python(mpi_communicator* comm)
{
    // Import mpi4py if it does not exist.
    if (!PyMPIComm_New)
    {
        if (import_mpi4py() < 0)
        {
            Py_RETURN_NONE;
        }
    }

    if (!comm || !comm->GetMPIComm())
    {
        Py_RETURN_NONE;
    }

    return PyMPIComm_New(*comm->GetMPIComm()->GetHandle());
}

//----------------------------------------------------------------------------
mpi_communicator* mpi4py_communicator::convert_from_python(PyObject* comm)
{
    // Import mpi4py if it does not exist.
    if (!PyMPIComm_Get)
    {
        if (import_mpi4py() < 0)
        {
            return nullptr;
        }
    }

    if (!comm || !PyObject_TypeCheck(comm, &PyMPIComm_Type))
    {
        return nullptr;
    }

    MPI_Comm*                    mpiComm      = PyMPIComm_Get(comm);
    mpi_communicator*            communicator = mpi_communicator::New();
    mpi_communicator_opaque_comm opaqueComm(mpiComm);
    if (!communicator->InitializeExternal(&opaqueComm))
    {
        communicator->Delete();
        return nullptr;
    }

    return communicator;
}
}  // namespace parallel_communicator