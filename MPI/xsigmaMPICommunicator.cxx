#include "xsigmaMPICommunicator.h"

#include "Core/memory/smart_ptr.h"
#include "parallel_process_group.h"
#include "xsigmaMPI.h"
#include "xsigmaMPIController.h"

namespace xsigma
{
#define XSIGMA_CREATE(type, name) xsigma::smart_ptr<type> name = xsigma::smart_ptr<type>::New()

#include <cassert>
#include <vector>

static inline void xsigmaMPICommunicatorDebugBarrier(MPI_Comm* handle)
{
    // If NDEBUG is defined, do nothing.
#ifdef NDEBUG
    (void)handle;  // to avoid warning about unused parameter
#else
    MPI_Barrier(*handle);
#endif
}

MACRO_CORE_STANDARD_NEW(xsigmaMPICommunicator);

xsigmaMPICommunicator* xsigmaMPICommunicator::WorldCommunicator = 0;

xsigmaMPICommunicatorOpaqueComm::xsigmaMPICommunicatorOpaqueComm(MPI_Comm* handle)
{
    this->Handle = handle;
}

MPI_Comm* xsigmaMPICommunicatorOpaqueComm::GetHandle()
{
    return this->Handle;
}

//-----------------------------------------------------------------------------
// This MPI error handler basically does the same thing as the default error
// handler, but also provides a convenient place to attach a debugger
// breakpoint.
extern "C" void xsigmaMPICommunicatorMPIErrorHandler(MPI_Comm* comm, int* errorcode, ...)
{
    char ErrorMessage[MPI_MAX_ERROR_STRING];
    int  len;
    MPI_Error_string(*errorcode, ErrorMessage, &len);
    XSIGMA_LOG_WARNING(
        "MPI had an error" << endl
                           << "------------------------------------------------" << endl
                           << ErrorMessage << endl
                           << "------------------------------------------------");
    MPI_Abort(*comm, *errorcode);
}

//----------------------------------------------------------------------------
// I wish I could think of a better way to convert a XSIGMA type enum to an MPI
// type enum and back.

// Make sure MPI_LONG_LONG and MPI_UNSIGNED_LONG_LONG are defined, if at all
// possible.
#ifndef MPI_LONG_LONG
#ifdef MPI_LONG_LONG_INT
// lampi only has MPI_LONG_LONG_INT, not MPI_LONG_LONG
#define MPI_LONG_LONG MPI_LONG_LONG_INT
#endif
#endif

#ifndef MPI_UNSIGNED_LONG_LONG
#ifdef MPI_UNSIGNED_LONG_LONG_INT
#define MPI_UNSIGNED_LONG_LONG MPI_UNSIGNED_LONG_LONG_INT
#elif defined(MPI_LONG_LONG)
// mpich does not have an unsigned long long.  Just using signed should
// be OK.  Everything uses 2's complement nowadays, right?
#define MPI_UNSIGNED_LONG_LONG MPI_LONG_LONG
#endif
#endif

inline MPI_Datatype xsigmaMPICommunicatorGetMPIType(int xsigmaType)
{
    switch (xsigmaType)
    {
    case XSIGMA_CHAR:
        return MPI_CHAR;
#ifdef MPI_SIGNED_CHAR
    case XSIGMA_SIGNED_CHAR:
        return MPI_SIGNED_CHAR;
#else
    case XSIGMA_SIGNED_CHAR:
        return MPI_CHAR;
#endif
    case XSIGMA_UNSIGNED_CHAR:
        return MPI_UNSIGNED_CHAR;
    case XSIGMA_SHORT:
        return MPI_SHORT;
    case XSIGMA_UNSIGNED_SHORT:
        return MPI_UNSIGNED_SHORT;
    case XSIGMA_INT:
        return MPI_INT;
    case XSIGMA_UNSIGNED_INT:
        return MPI_UNSIGNED;
    case XSIGMA_LONG:
        return MPI_LONG;
    case XSIGMA_UNSIGNED_LONG:
        return MPI_UNSIGNED_LONG;
    case XSIGMA_FLOAT:
        return MPI_FLOAT;
    case XSIGMA_DOUBLE:
        return MPI_DOUBLE;

#ifdef __XSIGMA_USE_64BIT_IDS__
#if XSIGMA_SIZEOF_LONG == 8
    case XSIGMA_ID_TYPE:
        return MPI_LONG;
#elif defined(MPI_LONG_LONG)
    case XSIGMA_ID_TYPE:
        return MPI_LONG_LONG;
#else
    case XSIGMA_ID_TYPE:
        XSIGMA_LOG_WARNING(
            "This systems MPI doesn't seem to support 64 bit ids and you have 64 bit IDs turned "
            "on. Please seek assistance on the XSIGMA Discourse.");
        return MPI_LONG;
#endif
#else   // __XSIGMA_USE_64BIT_IDS__
    case XSIGMA_ID_TYPE:
        return MPI_INT;
#endif  // __XSIGMA_USE_64BIT_IDS__

#ifdef MPI_LONG_LONG
    case XSIGMA_LONG_LONG:
        return MPI_LONG_LONG;
    case XSIGMA_UNSIGNED_LONG_LONG:
        return MPI_UNSIGNED_LONG_LONG;
#endif

    default:
        XSIGMA_LOG_WARNING("Could not find a supported MPI type for XSIGMA type " << xsigmaType);
        return MPI_BYTE;
    }
}

inline int xsigmaMPICommunicatorGetXSIGMAType(MPI_Datatype type)
{
    if (type == MPI_FLOAT)
        return XSIGMA_FLOAT;
    if (type == MPI_DOUBLE)
        return XSIGMA_DOUBLE;
    if (type == MPI_BYTE)
        return XSIGMA_CHAR;
    if (type == MPI_CHAR)
        return XSIGMA_CHAR;
    if (type == MPI_UNSIGNED_CHAR)
        return XSIGMA_UNSIGNED_CHAR;
#ifdef MPI_SIGNED_CHAR
    if (type == MPI_SIGNED_CHAR)
        return XSIGMA_SIGNED_CHAR;
#endif
    if (type == MPI_SHORT)
        return XSIGMA_SHORT;
    if (type == MPI_UNSIGNED_SHORT)
        return XSIGMA_UNSIGNED_SHORT;
    if (type == MPI_INT)
        return XSIGMA_INT;
    if (type == MPI_UNSIGNED)
        return XSIGMA_UNSIGNED_INT;
    if (type == MPI_LONG)
        return XSIGMA_LONG;
    if (type == MPI_UNSIGNED_LONG)
        return XSIGMA_UNSIGNED_LONG;
#ifdef MPI_LONG_LONG
    if (type == MPI_LONG_LONG)
        return XSIGMA_LONG_LONG;
#endif
#ifdef MPI_UNSIGNED_LONG_LONG
    if (type == MPI_UNSIGNED_LONG_LONG)
        return XSIGMA_UNSIGNED_LONG_LONG;
#endif

    XSIGMA_LOG_WARNING("Received unrecognized MPI type.");
    return XSIGMA_CHAR;
}

inline int xsigmaMPICommunicatorCheckSize(int64_t length)
{
    if (length > std::numeric_limits<int>::max())
    {
        XSIGMA_LOG_WARNING(
            "This operation not yet supported for more than " << std::numeric_limits<int>::max()
                                                              << " objects");
        return 0;
    }
    else
    {
        return 1;
    }
}

//----------------------------------------------------------------------------
template <class T>
int xsigmaMPICommunicatorSendData(
    const T*     data,
    int          length,
    int          sizeoftype,
    int          remoteProcessId,
    int          tag,
    MPI_Datatype datatype,
    MPI_Comm*    Handle,
    int          useCopy,
    int          useSsend)
{
    if (useCopy)
    {
        int retVal;

        char* tmpData = xsigmaMPICommunicator::Allocate(length * sizeoftype);
        memcpy(tmpData, data, length * sizeoftype);
        if (useSsend)
        {
            retVal = MPI_Ssend(tmpData, length, datatype, remoteProcessId, tag, *(Handle));
        }
        else
        {
            retVal = MPI_Send(tmpData, length, datatype, remoteProcessId, tag, *(Handle));
        }
        xsigmaMPICommunicator::Free(tmpData);
        return retVal;
    }
    else
    {
        if (useSsend)
        {
            return MPI_Ssend(
                const_cast<T*>(data), length, datatype, remoteProcessId, tag, *(Handle));
        }
        else
        {
            return MPI_Send(
                const_cast<T*>(data), length, datatype, remoteProcessId, tag, *(Handle));
        }
    }
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::ReceiveDataInternal(
    char*                                 data,
    int                                   length,
    int                                   sizeoftype,
    int                                   remoteProcessId,
    int                                   tag,
    xsigmaMPICommunicatorReceiveDataInfo* info,
    int                                   useCopy,
    int&                                  senderId)
{
    if (remoteProcessId == parallel_multi_process_controller::ANY_SOURCE)
    {
        remoteProcessId = MPI_ANY_SOURCE;
    }

    int retVal;

    if (useCopy)
    {
        char* tmpData = xsigmaMPICommunicator::Allocate(length * sizeoftype);
        retVal        = MPI_Recv(
            tmpData,
            length,
            info->DataType,
            remoteProcessId,
            tag,
            *(info->Handle),
            &(info->Status));
        memcpy(data, tmpData, length * sizeoftype);
        xsigmaMPICommunicator::Free(tmpData);
    }
    else
    {
        retVal = MPI_Recv(
            data, length, info->DataType, remoteProcessId, tag, *(info->Handle), &(info->Status));
    }

    if (retVal == MPI_SUCCESS)
    {
        senderId = info->Status.MPI_SOURCE;
    }
    return retVal;
}

//----------------------------------------------------------------------------
template <class T>
int xsigmaMPICommunicatorNoBlockSendData(
    const T*                        data,
    int                             length,
    int                             remoteProcessId,
    int                             tag,
    MPI_Datatype                    datatype,
    xsigmaMPICommunicator::Request& req,
    MPI_Comm*                       Handle)
{
    return MPI_Isend(
        const_cast<T*>(data), length, datatype, remoteProcessId, tag, *(Handle), &req.Req->Handle);
}
//----------------------------------------------------------------------------
template <class T>
int xsigmaMPICommunicatorNoBlockReceiveData(
    T*                              data,
    int                             length,
    int                             remoteProcessId,
    int                             tag,
    MPI_Datatype                    datatype,
    xsigmaMPICommunicator::Request& req,
    MPI_Comm*                       Handle)
{
    if (remoteProcessId == parallel_multi_process_controller::ANY_SOURCE)
    {
        remoteProcessId = MPI_ANY_SOURCE;
    }

    return MPI_Irecv(data, length, datatype, remoteProcessId, tag, *(Handle), &req.Req->Handle);
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicatorReduceData(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    MPI_Op      operation,
    int         destProcessId,
    MPI_Comm*   comm)
{
    if (!xsigmaMPICommunicatorCheckSize(length))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    return MPI_Reduce(
        const_cast<void*>(sendBuffer),
        recvBuffer,
        length,
        mpiType,
        operation,
        destProcessId,
        *comm);
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicatorAllReduceData(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    MPI_Op      operation,
    MPI_Comm*   comm)
{
    if (!xsigmaMPICommunicatorCheckSize(length))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    return MPI_Allreduce(
        const_cast<void*>(sendBuffer), recvBuffer, length, mpiType, operation, *comm);
}

//----------------------------------------------------------------------------
int xsigmaMPICommunicatorIprobe(
    int          source,
    int          tag,
    int*         flag,
    int*         actualSource,
    MPI_Datatype datatype,
    int*         size,
    MPI_Comm*    handle)
{
    if (source == parallel_multi_process_controller::ANY_SOURCE)
    {
        source = MPI_ANY_SOURCE;
    }
    MPI_Status status;
    int        retVal = MPI_Iprobe(source, tag, *handle, flag, &status);
    if (retVal == MPI_SUCCESS && *flag == 1)
    {
        if (actualSource)
        {
            *actualSource = status.MPI_SOURCE;
        }
        if (size)
        {
            return MPI_Get_count(&status, datatype, size);
        }
    }
    return retVal;
}

//-----------------------------------------------------------------------------
// Method for converting an MPI operation to a
// parallel_multi_process_controller::Operation.
// MPIAPI is defined in the microsoft mpi.h which decorates
// with the __stdcall decoration.
static parallel_communicator::Operation* CurrentOperation;
#ifdef MPIAPI
extern "C" void MPIAPI
xsigmaMPICommunicatorUserFunction(void* invec, void* inoutvec, int* len, MPI_Datatype* datatype)
#else
extern "C" void xsigmaMPICommunicatorUserFunction(
    void* invec, void* inoutvec, int* len, MPI_Datatype* datatype)
#endif
{
    int xsigmaType = xsigmaMPICommunicatorGetXSIGMAType(*datatype);
    CurrentOperation->Function(invec, inoutvec, *len, xsigmaType);
}

//----------------------------------------------------------------------------
// Return the world parallel_communicator (i.e. MPI_COMM_WORLD).
// Create one if necessary (singleton).
xsigmaMPICommunicator* xsigmaMPICommunicator::GetWorldCommunicator()
{
    int err, size;

    if (xsigmaMPICommunicator::WorldCommunicator == 0)
    {
        // Install an error handler
        MPI_Errhandler errhandler;
#if (MPI_VERSION > 2) || ((MPI_VERSION == 2) && (MPI_SUBVERSION >= 0))
        MPI_Comm_create_errhandler(xsigmaMPICommunicatorMPIErrorHandler, &errhandler);
        MPI_Comm_set_errhandler(MPI_COMM_WORLD, errhandler);
#else
        MPI_Errhandler_create(xsigmaMPICommunicatorMPIErrorHandler, &errhandler);
        MPI_Errhandler_set(MPI_COMM_WORLD, errhandler);
#endif
        MPI_Errhandler_free(&errhandler);

        xsigmaMPICommunicator* comm = xsigmaMPICommunicator::New();
        comm->MPIComm->Handle       = new MPI_Comm;
        *(comm->MPIComm->Handle)    = MPI_COMM_WORLD;
        if ((err = MPI_Comm_size(MPI_COMM_WORLD, &size)) != MPI_SUCCESS)
        {
            char* msg = xsigmaMPIController::ErrorString(err);
            XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
            delete[] msg;
            delete comm->MPIComm->Handle;
            comm->MPIComm = 0;
            comm->Delete();
            return 0;
        }
        comm->InitializeNumberOfProcesses();
        comm->Initialized = 1;
        comm->KeepHandleOn();
        xsigmaMPICommunicator::WorldCommunicator = comm;
    }
    return xsigmaMPICommunicator::WorldCommunicator;
}

//----------------------------------------------------------------------------
xsigmaMPICommunicator::xsigmaMPICommunicator()
{
    this->MPIComm      = new xsigmaMPICommunicatorOpaqueComm;
    this->Initialized  = 0;
    this->KeepHandle   = 0;
    this->LastSenderId = -1;
    this->UseSsend     = 0;
}

//----------------------------------------------------------------------------
xsigmaMPICommunicator::~xsigmaMPICommunicator()
{
    // Free the handle if required and asked for.
    if (this->MPIComm)
    {
        if (this->MPIComm->Handle && !this->KeepHandle)
        {
            if (*(this->MPIComm->Handle) != MPI_COMM_NULL)
            {
                MPI_Comm_free(this->MPIComm->Handle);
            }
        }
        delete this->MPIComm->Handle;
        delete this->MPIComm;
    }
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Initialize(parallel_process_group* group)
{
    if (this->Initialized)
    {
        return 0;
    }

    xsigmaMPICommunicator* mpiComm = xsigmaMPICommunicator::SafeDownCast(group->GetCommunicator());
    if (!mpiComm)
    {
        XSIGMA_THROW("The group is not attached to an MPI parallel_communicator!");
        return 0;
    }

    // If mpiComm has been initialized, it is guaranteed (unless the MPI calls
    // return an error somewhere) to have valid Communicator.
    if (!mpiComm->Initialized)
    {
        XSIGMA_LOG_WARNING("The parallel_communicator passed has not been initialized!");
        return 0;
    }

    if (group->GetNumberOfProcessIds() == 0)
    {
        // Based on interpreting the MPI documentation it doesn't seem like a
        // requirement but in practical terms it doesn't seem to make sense
        // to create an MPI parallel_communicator with 0 processes. Also, some
        // implementations of MPI crash if this is the case.
        XSIGMA_LOG_WARNING("The group doesn't contain any process ids!");
        return 0;
    }

    this->KeepHandleOff();

    // Select the new processes
    int  nProcIds = group->GetNumberOfProcessIds();
    int* ranks    = new int[nProcIds];
    for (int i = 0; i < nProcIds; i++)
    {
        ranks[i] = group->GetProcessId(i);
    }

    MPI_Group superGroup;
    MPI_Group subGroup;

    // Get the super group
    int err;
    if ((err = MPI_Comm_group(*(mpiComm->MPIComm->Handle), &superGroup)) != MPI_SUCCESS)
    {
        delete[] ranks;
        MPI_Group_free(&superGroup);

        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;

        return 0;
    }

    // Create a new group by including the process ids in group
    if ((err = MPI_Group_incl(superGroup, nProcIds, ranks, &subGroup)) != MPI_SUCCESS)
    {
        delete[] ranks;
        MPI_Group_free(&superGroup);
        MPI_Group_free(&subGroup);

        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;

        return 0;
    }

    delete[] ranks;
    MPI_Group_free(&superGroup);

    this->MPIComm->Handle = new MPI_Comm;
    // Create the parallel_communicator from the group
    if ((err = MPI_Comm_create(*(mpiComm->MPIComm->Handle), subGroup, this->MPIComm->Handle)) !=
        MPI_SUCCESS)
    {
        MPI_Group_free(&subGroup);
        delete this->MPIComm->Handle;
        this->MPIComm->Handle = 0;

        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;

        return 0;
    }

    MPI_Group_free(&subGroup);

    // MPI is kind of funny in that in order to create a parallel_communicator from a
    // subgroup of another parallel_communicator, it is a collective operation involving
    // all of the processes in the original parallel_communicator, not just those belonging
    // to the group.  In any process not part of the group, the parallel_communicator is
    // created with MPI_COMM_NULL.  Check for that and only finish initialization
    // when the controller is not MPI_COMM_NULL.
    if (*(this->MPIComm->Handle) != MPI_COMM_NULL)
    {
        this->InitializeNumberOfProcesses();
        this->Initialized = 1;
    }

    this->Modified();

    return 1;
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::SplitInitialize(parallel_communicator* oldcomm, int color, int key)
{
    if (this->Initialized)
        return 0;

    xsigmaMPICommunicator* mpiComm = xsigmaMPICommunicator::SafeDownCast(oldcomm);
    if (!mpiComm)
    {
        XSIGMA_THROW("Split parallel_communicator must be an MPI parallel_communicator.");
        return 0;
    }

    // If mpiComm has been initialized, it is guaranteed (unless the MPI calls
    // return an error somewhere) to have valid Communicator.
    if (!mpiComm->Initialized)
    {
        XSIGMA_LOG_WARNING("The parallel_communicator passed has not been initialized!");
        return 0;
    }

    this->KeepHandleOff();

    this->MPIComm->Handle = new MPI_Comm;
    int err;
    if ((err = MPI_Comm_split(*(mpiComm->MPIComm->Handle), color, key, this->MPIComm->Handle)) !=
        MPI_SUCCESS)
    {
        delete this->MPIComm->Handle;
        this->MPIComm->Handle = 0;

        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;

        return 0;
    }

    this->InitializeNumberOfProcesses();
    this->Initialized = 1;

    this->Modified();

    return 1;
}

int xsigmaMPICommunicator::InitializeExternal(xsigmaMPICommunicatorOpaqueComm* comm)
{
    this->KeepHandleOn();

    delete this->MPIComm->Handle;
    this->MPIComm->Handle = new MPI_Comm(*(comm->GetHandle()));
    this->InitializeNumberOfProcesses();
    this->Initialized = 1;

    this->Modified();

    return 1;
}

//----------------------------------------------------------------------------
// Start the copying process
void xsigmaMPICommunicator::InitializeCopy(xsigmaMPICommunicator* source)
{
    if (!source)
    {
        return;
    }

    if (this->MPIComm->Handle && !this->KeepHandle)
    {
        MPI_Comm_free(this->MPIComm->Handle);
    }
    delete this->MPIComm->Handle;
    this->MPIComm->Handle = 0;

    this->local_process_id_    = source->local_process_id_;
    this->number_of_processes_ = source->number_of_processes_;

    this->Initialized = source->Initialized;
    this->Modified();
}

//-----------------------------------------------------------------------------
// Set the number of processes and maximum number of processes
// to the size obtained from MPI.
int xsigmaMPICommunicator::InitializeNumberOfProcesses()
{
    int err;

    this->Modified();

    if ((err = MPI_Comm_size(*(this->MPIComm->Handle), &(this->max_number_of_processes_))) !=
        MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;
        return 0;
    }

    this->number_of_processes_ = this->max_number_of_processes_;

    if ((err = MPI_Comm_rank(*(this->MPIComm->Handle), &(this->local_process_id_))) != MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_THROW("MPI error occurred: " << msg);
        delete[] msg;
        return 0;
    }
    return 1;
}

//----------------------------------------------------------------------------
// Copy the MPI handle
void xsigmaMPICommunicator::CopyFrom(xsigmaMPICommunicator* source)
{
    this->InitializeCopy(source);

    if (source->MPIComm->Handle)
    {
        this->KeepHandleOn();
        this->MPIComm->Handle    = new MPI_Comm;
        *(this->MPIComm->Handle) = *(source->MPIComm->Handle);
    }
}

//----------------------------------------------------------------------------
// Duplicate the MPI handle
void xsigmaMPICommunicator::Duplicate(xsigmaMPICommunicator* source)
{
    this->InitializeCopy(source);

    this->KeepHandleOff();

    if (source->MPIComm->Handle)
    {
        this->MPIComm->Handle = new MPI_Comm;
        int err;
        if ((err = MPI_Comm_dup(*(source->MPIComm->Handle), this->MPIComm->Handle)) != MPI_SUCCESS)
        {
            char* msg = xsigmaMPIController::ErrorString(err);
            XSIGMA_THROW("MPI error occurred: " << msg);
            delete[] msg;
        }
    }
}

//----------------------------------------------------------------------------
char* xsigmaMPICommunicator::Allocate(size_t size)
{
#ifdef MPIPROALLOC
    char* ptr;
    MPI_Alloc_mem(size, NULL, &ptr);
    return ptr;
#else
    return new char[size];
#endif
}

//----------------------------------------------------------------------------
void xsigmaMPICommunicator::Free(char* ptr)
{
#ifdef MPIPROALLOC
    MPI_Free_mem(ptr);
#else
    delete[] ptr;
#endif
}

//----------------------------------------------------------------------------
int xsigmaMPICommunicator::CheckForMPIError(int err)
{
    if (err == MPI_SUCCESS)
    {
        return 1;
    }
    else
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
        delete[] msg;
        return 0;
    }
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::SendVoidArray(
    const void* data, int64_t length, int type, int remoteProcessId, int tag)
{
    const char*  byteData = static_cast<const char*>(data);
    MPI_Datatype mpiType  = xsigmaMPICommunicatorGetMPIType(type);
    int          sizeOfType;
    switch (type)
    {
        MACRO_PARALLEL_TEMPLATE(sizeOfType = sizeof(XSIGMA_TT));
    default:
        XSIGMA_LOG_WARNING("Invalid data type " << type);
        sizeOfType = 1;
        break;
    }

    int maxSend = std::numeric_limits<int>::max();
    while (length >= maxSend)
    {
        if (CheckForMPIError(xsigmaMPICommunicatorSendData(
                byteData,
                maxSend,
                sizeOfType,
                remoteProcessId,
                tag,
                mpiType,
                this->MPIComm->Handle,
                parallel_communicator::use_copy_,
                this->UseSsend)) == 0)
        {
            // Failed to send.
            return 0;
        }
        byteData += maxSend * sizeOfType;
        length -= maxSend;
    }
    return CheckForMPIError(xsigmaMPICommunicatorSendData(
        byteData,
        length,
        sizeOfType,
        remoteProcessId,
        tag,
        mpiType,
        this->MPIComm->Handle,
        parallel_communicator::use_copy_,
        this->UseSsend));
}

//-----------------------------------------------------------------------------
inline int64_t xsigmaMPICommunicatorMin(int64_t a, int64_t b)
{
    return (a > b) ? b : a;
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::ReceiveVoidArray(
    void* data, int64_t maxlength, int type, int remoteProcessId, int tag)
{
    this->count_          = 0;
    char*        byteData = static_cast<char*>(data);
    MPI_Datatype mpiType  = xsigmaMPICommunicatorGetMPIType(type);
    int          sizeOfType;
    switch (type)
    {
        MACRO_PARALLEL_TEMPLATE(sizeOfType = sizeof(XSIGMA_TT));
    default:
        XSIGMA_LOG_WARNING("Invalid data type " << type);
        sizeOfType = 1;
        break;
    }

    // maxReceive is the maximum size of data that can be fetched in a one atomic
    // receive. If when sending the data-length >= maxReceive, then the sender
    // splits it into multiple packets of at most maxReceive size each.  (Note
    // that when the sending exactly maxReceive length message, it is split into 2
    // packets of sizes maxReceive and 0 respectively).
    int                                  maxReceive = std::numeric_limits<int>::max();
    xsigmaMPICommunicatorReceiveDataInfo info;
    info.Handle   = this->MPIComm->Handle;
    info.DataType = mpiType;
    while (CheckForMPIError(this->ReceiveDataInternal(
               byteData,
               xsigmaMPICommunicatorMin(maxlength, maxReceive),
               sizeOfType,
               remoteProcessId,
               tag,
               &info,
               parallel_communicator::use_copy_,
               this->LastSenderId)) != 0)
    {
        remoteProcessId = this->LastSenderId;

        int words_received = 0;
        if (CheckForMPIError(MPI_Get_count(&info.Status, mpiType, &words_received)) == 0)
        {
            // Failed.
            return 0;
        }
        this->count_ += words_received;
        byteData += words_received * sizeOfType;
        maxlength -= words_received;
        if (words_received < maxReceive)
        {
            // words_received in this packet is exactly equal to maxReceive, then it
            // means that the sender is sending at least one more packet for this
            // message. Otherwise, we have received all the packets for this message
            // and we no longer need to iterate.
            return 1;
        }
    }
    return 0;
}

//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const int* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_INT, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const unsigned long* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_UNSIGNED_LONG, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const char* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_CHAR, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const unsigned char* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_UNSIGNED_CHAR, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const float* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_FLOAT, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const double* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data, length, remoteProcessId, tag, MPI_DOUBLE, req, this->MPIComm->Handle));
}
#ifdef __XSIGMA_USE_64BIT_IDS__
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockSend(
    const int64_t* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockSendData(
        data,
        length,
        remoteProcessId,
        tag,
        xsigmaMPICommunicatorGetMPIType(XSIGMA_ID_TYPE),
        req,
        this->MPIComm->Handle));
}
#endif

//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    int* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_INT, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    unsigned long* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_UNSIGNED_LONG, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    char* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_CHAR, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    unsigned char* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_UNSIGNED_CHAR, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    float* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_FLOAT, req, this->MPIComm->Handle));
}
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    double* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data, length, remoteProcessId, tag, MPI_DOUBLE, req, this->MPIComm->Handle));
}
#ifdef __XSIGMA_USE_64BIT_IDS__
//----------------------------------------------------------------------------
int xsigmaMPICommunicator::NoBlockReceive(
    int64_t* data, int length, int remoteProcessId, int tag, Request& req)
{
    return CheckForMPIError(xsigmaMPICommunicatorNoBlockReceiveData(
        data,
        length,
        remoteProcessId,
        tag,
        xsigmaMPICommunicatorGetMPIType(XSIGMA_ID_TYPE),
        req,
        this->MPIComm->Handle));
}
#endif

//----------------------------------------------------------------------------
xsigmaMPICommunicator::Request::Request()
{
    this->Req = new xsigmaMPICommunicatorOpaqueRequest;
}

//----------------------------------------------------------------------------
xsigmaMPICommunicator::Request::Request(const xsigmaMPICommunicator::Request& src)
{
    this->Req         = new xsigmaMPICommunicatorOpaqueRequest;
    this->Req->Handle = src.Req->Handle;
}

//----------------------------------------------------------------------------
xsigmaMPICommunicator::Request& xsigmaMPICommunicator::Request::operator=(
    const xsigmaMPICommunicator::Request& src)
{
    if (this == &src)
    {
        return *this;
    }
    this->Req->Handle = src.Req->Handle;
    return *this;
}

//----------------------------------------------------------------------------
xsigmaMPICommunicator::Request::~Request()
{
    delete this->Req;
}

//----------------------------------------------------------------------------
int xsigmaMPICommunicator::Request::Test()
{
    MPI_Status status;
    int        retVal;

    int err = MPI_Test(&this->Req->Handle, &retVal, &status);

    if (err == MPI_SUCCESS)
    {
        return retVal;
    }
    else
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
        delete[] msg;
        return 0;
    }
}

//----------------------------------------------------------------------------
void xsigmaMPICommunicator::Request::Wait()
{
    MPI_Status status;

    int err = MPI_Wait(&this->Req->Handle, &status);

    if (err != MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
        delete[] msg;
    }
}

//----------------------------------------------------------------------------
void xsigmaMPICommunicator::Request::Cancel()
{
    int err = MPI_Cancel(&this->Req->Handle);

    if (err != MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
        delete[] msg;
    }

    err = MPI_Request_free(&this->Req->Handle);

    if (err != MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        XSIGMA_LOG_WARNING("MPI error occurred: " << msg);
        delete[] msg;
    }
}

//-----------------------------------------------------------------------------
void xsigmaMPICommunicator::Barrier()
{
    CheckForMPIError(MPI_Barrier(*this->MPIComm->Handle));
}

//----------------------------------------------------------------------------
int xsigmaMPICommunicator::BroadcastVoidArray(void* data, int64_t length, int type, int root)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    if (!xsigmaMPICommunicatorCheckSize(length))
        return 0;
    return CheckForMPIError(MPI_Bcast(
        data, length, xsigmaMPICommunicatorGetMPIType(type), root, *this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::GatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int destProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    int numProc;
    MPI_Comm_size(*this->MPIComm->Handle, &numProc);
    if (!xsigmaMPICommunicatorCheckSize(length * numProc))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    return CheckForMPIError(MPI_Gather(
        const_cast<void*>(sendBuffer),
        length,
        mpiType,
        recvBuffer,
        length,
        mpiType,
        destProcessId,
        *this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::GatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type,
    int         destProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    if (!xsigmaMPICommunicatorCheckSize(sendLength))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    // We have to jump through several hoops to make sure int64_t arrays
    // become int arrays.
    int rank;
    MPI_Comm_rank(*this->MPIComm->Handle, &rank);
    if (rank == destProcessId)
    {
        int numProc;
        MPI_Comm_size(*this->MPIComm->Handle, &numProc);
#if defined(OPEN_MPI) && (OMPI_MAJOR_VERSION <= 1) && (OMPI_MINOR_VERSION <= 2)
        // I found a bug in OpenMPI 1.2 and earlier where MPI_Gatherv sometimes
        // fails with only one process.  I am told that they will fix it in a later
        // version, but here is a workaround for now.
        if (numProc == 1)
        {
            switch (type)
            {
                MACRO_CORE_TEMPLATE(std::copy(
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer),
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer) + sendLength,
                    reinterpret_cast<XSIGMA_TT*>(recvBuffer) + offsets[0]));
            }
            return 1;
        }
#endif  // OPEN_MPI
        std::vector<int> mpiRecvLengths, mpiOffsets;
        mpiRecvLengths.resize(numProc);
        mpiOffsets.resize(numProc);
        for (int i = 0; i < numProc; i++)
        {
            if (!xsigmaMPICommunicatorCheckSize(recvLengths[i] + offsets[i]))
            {
                return 0;
            }
            mpiRecvLengths[i] = recvLengths[i];
            mpiOffsets[i]     = offsets[i];
        }
        return CheckForMPIError(MPI_Gatherv(
            const_cast<void*>(sendBuffer),
            sendLength,
            mpiType,
            recvBuffer,
            &mpiRecvLengths[0],
            &mpiOffsets[0],
            mpiType,
            destProcessId,
            *this->MPIComm->Handle));
    }
    else
    {
        return CheckForMPIError(MPI_Gatherv(
            const_cast<void*>(sendBuffer),
            sendLength,
            mpiType,
            NULL,
            NULL,
            NULL,
            mpiType,
            destProcessId,
            *this->MPIComm->Handle));
    }
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::ScatterVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int srcProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    if (!xsigmaMPICommunicatorCheckSize(length))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    return CheckForMPIError(MPI_Scatter(
        const_cast<void*>(sendBuffer),
        length,
        mpiType,
        recvBuffer,
        length,
        mpiType,
        srcProcessId,
        *this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::ScatterVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t*    sendLengths,
    int64_t*    offsets,
    int64_t     recvLength,
    int         type,
    int         srcProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    if (!xsigmaMPICommunicatorCheckSize(recvLength))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    // We have to jump through several hoops to make sure int64_t arrays
    // become int arrays.
    int rank;
    MPI_Comm_rank(*this->MPIComm->Handle, &rank);
    if (rank == srcProcessId)
    {
        int numProc;
        MPI_Comm_size(*this->MPIComm->Handle, &numProc);
#if defined(OPEN_MPI) && (OMPI_MAJOR_VERSION <= 1) && (OMPI_MINOR_VERSION <= 2)
        // I found a bug in OpenMPI 1.2 and earlier where MPI_Scatterv sometimes
        // fails with only one process.  I am told that they will fix it in a later
        // version, but here is a workaround for now.
        if (numProc == 1)
        {
            switch (type)
            {
                MACRO_CORE_TEMPLATE(std::copy(
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer) + offsets[0],
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer) + offsets[0] + sendLengths[0],
                    reinterpret_cast<XSIGMA_TT*>(recvBuffer)));
            }
            return 1;
        }
#endif  // OPEN_MPI
        std::vector<int> mpiSendLengths, mpiOffsets;
        mpiSendLengths.resize(numProc);
        mpiOffsets.resize(numProc);
        for (int i = 0; i < numProc; i++)
        {
            if (!xsigmaMPICommunicatorCheckSize(sendLengths[i] + offsets[i]))
            {
                return 0;
            }
            mpiSendLengths[i] = sendLengths[i];
            mpiOffsets[i]     = offsets[i];
        }
        return CheckForMPIError(MPI_Scatterv(
            const_cast<void*>(sendBuffer),
            &mpiSendLengths[0],
            &mpiOffsets[0],
            mpiType,
            recvBuffer,
            recvLength,
            mpiType,
            srcProcessId,
            *this->MPIComm->Handle));
    }
    else
    {
        return CheckForMPIError(MPI_Scatterv(
            NULL,
            NULL,
            NULL,
            mpiType,
            recvBuffer,
            recvLength,
            mpiType,
            srcProcessId,
            *this->MPIComm->Handle));
    }
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::AllGatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    int numProc;
    MPI_Comm_size(*this->MPIComm->Handle, &numProc);
    if (!xsigmaMPICommunicatorCheckSize(length * numProc))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    return CheckForMPIError(MPI_Allgather(
        const_cast<void*>(sendBuffer),
        length,
        mpiType,
        recvBuffer,
        length,
        mpiType,
        *this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::AllGatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    if (!xsigmaMPICommunicatorCheckSize(sendLength))
        return 0;
    MPI_Datatype mpiType = xsigmaMPICommunicatorGetMPIType(type);
    // We have to jump through several hoops to make sure int64_t arrays
    // become int arrays.
    int numProc;
    MPI_Comm_size(*this->MPIComm->Handle, &numProc);
#if defined(OPEN_MPI) && (OMPI_MAJOR_VERSION <= 1) && (OMPI_MINOR_VERSION <= 2)
    // I found a bug in OpenMPI 1.2 and earlier where MPI_Allgatherv sometimes
    // fails with only one process.  I am told that they will fix it in a later
    // version, but here is a workaround for now.
    if (numProc == 1)
    {
        switch (type)
        {
            MACRO_CORE_TEMPLATE(std::copy(
                reinterpret_cast<const XSIGMA_TT*>(sendBuffer),
                reinterpret_cast<const XSIGMA_TT*>(sendBuffer) + sendLength,
                reinterpret_cast<XSIGMA_TT*>(recvBuffer) + offsets[0]));
        }
        return 1;
    }

    // I found another bug with Allgatherv where it sometimes fails to send data
    // to all processes when one process is sending nothing.  That is not
    // sufficient and I have not figured out what else needs to occur (although
    // the TestMPIController test's random tries eventually catches it if you
    // run it a bunch).  I sent a report to the OpenMPI mailing list.  Hopefully
    // they will have it fixed in a future version.
    for (int i = 0; i < this->number_of_processes_; i++)
    {
        if (recvLengths[i] < 1)
        {
            this->Superclass::AllGatherVVoidArray(
                sendBuffer, recvBuffer, sendLength, recvLengths, offsets, type);
        }
    }
#endif  // OPEN_MPI
    std::vector<int> mpiRecvLengths, mpiOffsets;
    mpiRecvLengths.resize(numProc);
    mpiOffsets.resize(numProc);
    for (int i = 0; i < numProc; i++)
    {
        if (!xsigmaMPICommunicatorCheckSize(recvLengths[i] + offsets[i]))
        {
            return 0;
        }
        mpiRecvLengths[i] = recvLengths[i];
        mpiOffsets[i]     = offsets[i];
    }
    return CheckForMPIError(MPI_Allgatherv(
        const_cast<void*>(sendBuffer),
        sendLength,
        mpiType,
        recvBuffer,
        &mpiRecvLengths[0],
        &mpiOffsets[0],
        mpiType,
        *this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    int         operation,
    int         destProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    MPI_Op mpiOp;
    switch (operation)
    {
    case MAX_OP:
        mpiOp = MPI_MAX;
        break;
    case MIN_OP:
        mpiOp = MPI_MIN;
        break;
    case SUM_OP:
        mpiOp = MPI_SUM;
        break;
    case PRODUCT_OP:
        mpiOp = MPI_PROD;
        break;
    case LOGICAL_AND_OP:
        mpiOp = MPI_LAND;
        break;
    case BITWISE_AND_OP:
        mpiOp = MPI_BAND;
        break;
    case LOGICAL_OR_OP:
        mpiOp = MPI_LOR;
        break;
    case BITWISE_OR_OP:
        mpiOp = MPI_BOR;
        break;
    case LOGICAL_XOR_OP:
        mpiOp = MPI_LXOR;
        break;
    case BITWISE_XOR_OP:
        mpiOp = MPI_BXOR;
        break;
    default:
        XSIGMA_LOG_WARNING("Operation number " << operation << " not supported.");
        return 0;
    }
    return CheckForMPIError(xsigmaMPICommunicatorReduceData(
        sendBuffer, recvBuffer, length, type, mpiOp, destProcessId, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    Operation*  operation,
    int         destProcessId)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    MPI_Op mpiOp;
    MPI_Op_create(xsigmaMPICommunicatorUserFunction, operation->Commutative(), &mpiOp);
    // Setting a static global variable like this is not thread safe, but I
    // cannot think of another alternative.
    CurrentOperation = operation;

    int res;
    res = CheckForMPIError(xsigmaMPICommunicatorReduceData(
        sendBuffer, recvBuffer, length, type, mpiOp, destProcessId, this->MPIComm->Handle));

    MPI_Op_free(&mpiOp);

    return res;
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    MPI_Op mpiOp;
    switch (operation)
    {
    case MAX_OP:
        mpiOp = MPI_MAX;
        break;
    case MIN_OP:
        mpiOp = MPI_MIN;
        break;
    case SUM_OP:
        mpiOp = MPI_SUM;
        break;
    case PRODUCT_OP:
        mpiOp = MPI_PROD;
        break;
    case LOGICAL_AND_OP:
        mpiOp = MPI_LAND;
        break;
    case BITWISE_AND_OP:
        mpiOp = MPI_BAND;
        break;
    case LOGICAL_OR_OP:
        mpiOp = MPI_LOR;
        break;
    case BITWISE_OR_OP:
        mpiOp = MPI_BOR;
        break;
    case LOGICAL_XOR_OP:
        mpiOp = MPI_LXOR;
        break;
    case BITWISE_XOR_OP:
        mpiOp = MPI_BXOR;
        break;
    default:
        XSIGMA_LOG_WARNING("Operation number " << operation << " not supported.");
        return 0;
    }
    return CheckForMPIError(xsigmaMPICommunicatorAllReduceData(
        sendBuffer, recvBuffer, length, type, mpiOp, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, Operation* operation)
{
    xsigmaMPICommunicatorDebugBarrier(this->MPIComm->Handle);
    MPI_Op mpiOp;
    MPI_Op_create(xsigmaMPICommunicatorUserFunction, operation->Commutative(), &mpiOp);
    // Setting a static global variable like this is not thread safe, but I
    // cannot think of another alternative.
    CurrentOperation = operation;

    int res;
    res = CheckForMPIError(xsigmaMPICommunicatorAllReduceData(
        sendBuffer, recvBuffer, length, type, mpiOp, this->MPIComm->Handle));

    MPI_Op_free(&mpiOp);

    return res;
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::WaitAll(const int count, Request requests[])
{
    if (count < 1)
    {
        return -1;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Waitall(count, r, MPI_STATUSES_IGNORE));
    delete[] r;
    return rc;
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::WaitAny(const int count, Request requests[], int& idx)
{
    if (count < 1)
    {
        return 0;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Waitany(count, r, &idx, MPI_STATUS_IGNORE));
    assert("post: index from MPI_Waitany is out-of-bounds!" && (idx >= 0) && (idx < count));
    delete[] r;
    return (rc);
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::WaitSome(
    const int count, Request requests[], int& NCompleted, int* completed)
{
    if (count < 1)
    {
        return 0;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Waitsome(count, r, &NCompleted, completed, MPI_STATUSES_IGNORE));
    delete[] r;
    return (rc);
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::TestAll(
    const int count, xsigmaMPICommunicator::Request requests[], int& flag)
{
    if (count < 1)
    {
        flag = 0;
        return 0;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Testall(count, r, &flag, MPI_STATUSES_IGNORE));
    delete[] r;
    return (rc);
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::TestAny(
    const int count, xsigmaMPICommunicator::Request requests[], int& idx, int& flag)
{
    if (count < 1)
    {
        flag = 0;
        return 0;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Testany(count, r, &idx, &flag, MPI_STATUS_IGNORE));
    delete[] r;
    return (rc);
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::TestSome(
    const int count, Request requests[], int& NCompleted, int* completed)
{
    if (count < 1)
    {
        NCompleted = 0;
        return 0;
    }

    MPI_Request* r = new MPI_Request[count];
    for (int i = 0; i < count; ++i)
    {
        r[i] = requests[i].Req->Handle;
    }

    int rc = CheckForMPIError(MPI_Testsome(count, r, &NCompleted, completed, MPI_STATUSES_IGNORE));
    delete[] r;
    return (rc);
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(int source, int tag, int* flag, int* actualSource)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_INT, NULL, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(
    int source, int tag, int* flag, int* actualSource, int* XSIGMA_UNUSED(type), int* size)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_INT, size, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(
    int            source,
    int            tag,
    int*           flag,
    int*           actualSource,
    unsigned long* XSIGMA_UNUSED(type),
    int*           size)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_UNSIGNED_LONG, size, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(
    int source, int tag, int* flag, int* actualSource, const char* XSIGMA_UNUSED(type), int* size)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_CHAR, size, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(
    int source, int tag, int* flag, int* actualSource, float* XSIGMA_UNUSED(type), int* size)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_FLOAT, size, this->MPIComm->Handle));
}

//-----------------------------------------------------------------------------
int xsigmaMPICommunicator::Iprobe(
    int source, int tag, int* flag, int* actualSource, double* XSIGMA_UNUSED(type), int* size)
{
    return CheckForMPIError(xsigmaMPICommunicatorIprobe(
        source, tag, flag, actualSource, MPI_DOUBLE, size, this->MPIComm->Handle));
}
}  // namespace xsigma
