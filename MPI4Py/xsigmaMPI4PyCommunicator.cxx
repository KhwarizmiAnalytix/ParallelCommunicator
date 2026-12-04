
#include "xsigmaMPI4PyCommunicator.h"

#include <mpi4py/mpi4py.h>

#include "Core/common/macros.h"
#include "xsigmaMPI.h"
#include "xsigmaMPICommunicator.h"

namespace xsigma
{
MACRO_CORE_STANDARD_NEW(xsigmaMPI4PyCommunicator);

//----------------------------------------------------------------------------
xsigmaMPI4PyCommunicator::xsigmaMPI4PyCommunicator() {}

//----------------------------------------------------------------------------
PyObject* xsigmaMPI4PyCommunicator::ConvertToPython(xsigmaMPICommunicator* comm)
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
xsigmaMPICommunicator* xsigmaMPI4PyCommunicator::ConvertToXSIGMA(PyObject* comm)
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

    MPI_Comm*                       mpiComm    = PyMPIComm_Get(comm);
    xsigmaMPICommunicator*          xsigmaComm = xsigmaMPICommunicator::New();
    xsigmaMPICommunicatorOpaqueComm opaqueComm(mpiComm);
    if (!xsigmaComm->InitializeExternal(&opaqueComm))
    {
        xsigmaComm->Delete();
        return nullptr;
    }

    return xsigmaComm;
}
}  // namespace xsigma