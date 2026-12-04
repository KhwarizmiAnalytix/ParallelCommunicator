#ifndef xsigmaMPI_h
#define xsigmaMPI_h
#ifndef __XSIGMA_WRAP__

#ifndef USE_STDARG
#define USE_STDARG
#include "ParallelMPIModule.h"  // For export macro
#include "xsigma_mpi.h"
#undef USE_STDARG
#else
#include "xsigma_mpi.h"
#endif

namespace xsigma
{
class PARALLELMPI_EXPORT xsigmaMPICommunicatorOpaqueComm
{
public:
    xsigmaMPICommunicatorOpaqueComm(MPI_Comm* handle = 0);

    MPI_Comm* GetHandle();

    friend class xsigmaMPICommunicator;
    friend class xsigmaMPIController;

protected:
    MPI_Comm* Handle;
};

class PARALLELMPI_EXPORT xsigmaMPICommunicatorReceiveDataInfo
{
public:
    xsigmaMPICommunicatorReceiveDataInfo() { this->Handle = 0; }
    MPI_Datatype DataType;
    MPI_Status   Status;
    MPI_Comm*    Handle;
};

class PARALLELMPI_EXPORT xsigmaMPIOpaqueFileHandle
{
public:
    xsigmaMPIOpaqueFileHandle() : Handle(MPI_FILE_NULL) {}
    MPI_File Handle;
};

//-----------------------------------------------------------------------------
class xsigmaMPICommunicatorOpaqueRequest
{
public:
    MPI_Request Handle;
};
}  // namespace xsigma
#endif
#endif  // xsigmaMPI_h
// XSIGMA-HeaderTest-Exclude: xsigmaMPI.h
