/**
 * @class   xsigmaMPI4PyCommunicator
 * @brief   Class for bridging MPI4Py with xsigmaMPICommunicator.
 *
 *
 * This class can be used to convert between XSIGMA and MPI4Py parallel_communicators.
 *
 * @sa
 * xsigmaMPICommunicator
 */

#ifndef xsigmaMPI4PyCommunicator_h
#define xsigmaMPI4PyCommunicator_h
#if !defined(__XSIGMA_WRAP__) || defined(__XSIGMA_WRAP_PYTHON__)

#include "Core/common/macros.h"
#include "Core/memory/base_object.h"
#include "ParallelMPI4PyModule.h"  // For export macro
#include "xsigmaPython.h"          // For PyObject*; must be first

namespace xsigma
{
class xsigmaMPICommunicator;

class PARALLELMPI4PY_EXPORT xsigmaMPI4PyCommunicator : public base_object
{
public:
    MACRO_CORE_TYPE_BASE(xsigmaMPI4PyCommunicator, base_object);

    static xsigmaMPI4PyCommunicator* New();
    xsigmaMPI4PyCommunicator();

    /**
     * Convert a XSIGMA parallel_communicator into an mpi4py parallel_communicator.
     */
    static PyObject* ConvertToPython(xsigmaMPICommunicator* comm);

    /**
     * Convert an mpi4py parallel_communicator into a XSIGMA parallel_communicator.
     */
    static xsigmaMPICommunicator* ConvertToXSIGMA(PyObject* comm);

private:
    xsigmaMPI4PyCommunicator(const xsigmaMPI4PyCommunicator&) = delete;
    void operator=(const xsigmaMPI4PyCommunicator&)           = delete;
};
}  // namespace xsigma
#endif
#endif
