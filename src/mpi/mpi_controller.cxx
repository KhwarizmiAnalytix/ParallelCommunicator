
#include "mpi_controller.h"

#include <cassert>

#include <memory>

#include "mpi_handles.h"

namespace parallel_communicator
{
int  mpi_controller::Initialized                           = 0;
char mpi_controller::ProcessorName[MPI_MAX_PROCESSOR_NAME] = "";
int  mpi_controller::UseSsendForRMI                        = 0;

MACRO_CORE_STANDARD_NEW(mpi_controller);

//----------------------------------------------------------------------------
mpi_controller::mpi_controller()
{
    // If MPI was already initialized obtain rank and size.
    if (mpi_controller::Initialized)
    {
        this->InitializeCommunicator(mpi_communicator::GetWorldCommunicator());
        // Copy mpi_controller::WorldRMICommunicataor which is created when
        // MPI is initialized
        mpi_communicator* comm = mpi_communicator::New();
        comm->CopyFrom(mpi_controller::WorldRMICommunicator);
        this->RMICommunicator = comm;
    }
}

//----------------------------------------------------------------------------
mpi_controller::~mpi_controller()
{
    this->SetCommunicator(0);
    if (this->RMICommunicator)
    {
        this->RMICommunicator->Delete();
    }
}

mpi_communicator* mpi_controller::WorldRMICommunicator = 0;

//----------------------------------------------------------------------------
void mpi_controller::TriggerRMIInternal(
    int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate)
{
    mpi_communicator* mpiComm   = mpi_communicator::SafeDownCast(this->RMICommunicator);
    int               use_ssend = mpiComm->GetUseSsend();
    if (mpi_controller::UseSsendForRMI == 1 && use_ssend == 0)
    {
        mpiComm->SetUseSsend(1);
    }

    this->Superclass::TriggerRMIInternal(remoteProcessId, arg, argLength, rmiTag, propagate);

    if (mpi_controller::UseSsendForRMI == 1 && use_ssend == 0)
    {
        mpiComm->SetUseSsend(0);
    }
}

//----------------------------------------------------------------------------
void mpi_controller::Initialize()
{
    this->Initialize(0, 0, 1);
}

//----------------------------------------------------------------------------
void mpi_controller::Initialize(int* argc, char*** argv, int initializedExternally)
{
    if (mpi_controller::Initialized)
    {
        MACRO_LOG_WARNING("Already initialized.");
        return;
    }

    // Can be done once in the program.
    mpi_controller::Initialized = 1;
    if (initializedExternally == 0)
    {
        MPI_Init(argc, argv);
    }
    this->InitializeCommunicator(mpi_communicator::GetWorldCommunicator());

    int tmp;
    MPI_Get_processor_name(ProcessorName, &tmp);
    // Make a copy of MPI_COMM_WORLD creating a new context.
    // This is used in the creating of the parallel_communicators after
    // Initialize() has been called. It has to be done here
    // because for this to work, all processes have to call
    // MPI_Comm_dup and this is the only method which is
    // guaranteed to be called by all processes.
    mpi_controller::WorldRMICommunicator = mpi_communicator::New();
    mpi_controller::WorldRMICommunicator->Duplicate((mpi_communicator*)parallel_communicator_);
    this->RMICommunicator = mpi_controller::WorldRMICommunicator;
    // Since we use Delete to get rid of the reference, we should use nullptr to register.
    this->RMICommunicator->Register(nullptr);

    this->Modified();
}

const char* mpi_controller::GetProcessorName()
{
    return ProcessorName;
}

// Good-bye world
// There should be no MPI calls after this.
// (Except maybe MPI_XXX_free()) unless finalized externally.
void mpi_controller::Finalize(int finalizedExternally)
{
    if (mpi_controller::Initialized)
    {
        mpi_controller::WorldRMICommunicator->Delete();
        mpi_controller::WorldRMICommunicator = 0;
        mpi_communicator::WorldCommunicator->Delete();
        mpi_communicator::WorldCommunicator = 0;
        this->SetCommunicator(0);
        if (this->RMICommunicator)
        {
            this->RMICommunicator->Delete();
            this->RMICommunicator = 0;
        }
        if (finalizedExternally == 0)
        {
            MPI_Finalize();
        }
        mpi_controller::Initialized = 0;
        this->Modified();
    }
}

// Called by SetCommunicator and constructor. It frees but does
// not set RMIHandle (which should not be set by using MPI_Comm_dup
// during construction).
void mpi_controller::InitializeCommunicator(mpi_communicator* comm)
{
    if (parallel_communicator_ != comm)
    {
        if (parallel_communicator_ != 0)
        {
            parallel_communicator_->UnRegister(this);
        }
        parallel_communicator_ = comm;
        if (parallel_communicator_ != 0)
        {
            parallel_communicator_->Register(this);
        }

        this->Modified();
    }
}

// Delete the previous RMI parallel_communicator and creates a new one
// by duplicating the user parallel_communicator.
void mpi_controller::InitializeRMICommunicator()
{
    if (this->RMICommunicator)
    {
        this->RMICommunicator->Delete();
        this->RMICommunicator = 0;
    }
    if (parallel_communicator_)
    {
        this->RMICommunicator = mpi_communicator::New();
        ((mpi_communicator*)this->RMICommunicator)
            ->Duplicate((mpi_communicator*)parallel_communicator_);
    }
}

void mpi_controller::SetCommunicator(mpi_communicator* comm)
{
    this->InitializeCommunicator(comm);
    this->InitializeRMICommunicator();
}

//----------------------------------------------------------------------------
// Execute the method set as the SingleMethod.
void mpi_controller::SingleMethodExecute()
{
    if (!mpi_controller::Initialized)
    {
        MACRO_LOG_WARNING("MPI has to be initialized first.");
        return;
    }

    if (this->GetLocalProcessId() < this->GetNumberOfProcesses())
    {
        if (this->SingleMethod)
        {
            parallel_multi_process_controller::SetGlobalController(this);
            (this->SingleMethod)(this, this->SingleData);
        }
        else
        {
            MACRO_LOG_WARNING("SingleMethod not set.");
        }
    }
}

//----------------------------------------------------------------------------
// Execute the methods set as the MultipleMethods.
void mpi_controller::MultipleMethodExecute()
{
    if (!mpi_controller::Initialized)
    {
        MACRO_LOG_WARNING("MPI has to be initialized first.");
        return;
    }

    int i = this->GetLocalProcessId();

    if (i < this->GetNumberOfProcesses())
    {
        parallel_processFunctionType multipleMethod;
        void*                        multipleData;
        this->GetMultipleMethod(i, multipleMethod, multipleData);
        if (multipleMethod)
        {
            parallel_multi_process_controller::SetGlobalController(this);
            (multipleMethod)(this, multipleData);
        }
        else
        {
            MACRO_LOG_WARNING("MultipleMethod " << i << " not set.");
        }
    }
}

char* mpi_controller::ErrorString(int err)
{
    char* buffer = new char[MPI_MAX_ERROR_STRING];
    int   resLen;
    MPI_Error_string(err, buffer, &resLen);
    return buffer;
}

//-----------------------------------------------------------------------------
mpi_controller* mpi_controller::CreateSubController(parallel_process_group* group)
{
    std::shared_ptr<mpi_communicator> subcomm(
        mpi_communicator::New(), detail::release<mpi_communicator>);

    if (!subcomm->Initialize(group))
    {
        return nullptr;
    }

    // MPI is kind of funny in that in order to create a parallel_communicator from a
    // subgroup of another parallel_communicator, it is a collective operation involving
    // all of the processes in the original parallel_communicator, not just those belonging
    // to the group.  In any process not part of the group, the parallel_communicator is
    // created with MPI_COMM_NULL.  Check for that and return nullptr ourselves,
    // which is not really an error condition.
    if (*(subcomm->GetMPIComm()->Handle) == MPI_COMM_NULL)
    {
        return nullptr;
    }

    mpi_controller* controller = mpi_controller::New();
    controller->SetCommunicator(subcomm.get());
    return controller;
}

//-----------------------------------------------------------------------------
mpi_controller* mpi_controller::PartitionController(int localColor, int localKey)
{
    std::shared_ptr<mpi_communicator> subcomm(
        mpi_communicator::New(), detail::release<mpi_communicator>);

    if (!subcomm->SplitInitialize(parallel_communicator_, localColor, localKey))
    {
        return nullptr;
    }

    mpi_controller* controller = mpi_controller::New();
    controller->SetCommunicator(subcomm.get());
    return controller;
}

//-----------------------------------------------------------------------------
int mpi_controller::WaitSome(
    const int count, mpi_communicator::Request rqsts[], std::vector<int>& completed)
{
    assert("pre: completed array is nullptr!" && (completed.empty()));

    // Allocate set of completed requests
    completed.reserve(1);
    completed.push_back(count);

    // Downcast to MPI parallel_communicator
    mpi_communicator* myMPICommunicator = (mpi_communicator*)parallel_communicator_;

    // Delegate to MPI parallel_communicator
    int N  = 0;
    int rc = myMPICommunicator->WaitSome(count, rqsts, N, &completed[0]);
    assert("post: Number of completed requests must N > 0" && (N > 0) && (N < (count - 1)));
    completed.resize(N);

    return (rc);
}

//-----------------------------------------------------------------------------
bool mpi_controller::TestAll(const int count, mpi_communicator::Request requests[])
{
    int flag = 0;

    // Downcast to MPI parallel_communicator
    mpi_communicator* myMPICommunicator = (mpi_communicator*)parallel_communicator_;

    myMPICommunicator->TestAll(count, requests, flag);
    if (flag)
    {
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
bool mpi_controller::TestAny(const int count, mpi_communicator::Request requests[], int& idx)
{
    int flag = 0;

    // Downcast to MPI parallel_communicator
    mpi_communicator* myMPICommunicator = (mpi_communicator*)parallel_communicator_;

    myMPICommunicator->TestAny(count, requests, idx, flag);
    if (flag)
    {
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
bool mpi_controller::TestSome(
    const int count, mpi_communicator::Request requests[], std::vector<int>& completed)
{
    assert("pre: completed array is nullptr" && (completed.empty()));

    // Allocate set of completed requests
    completed.reserve(1);
    completed.push_back(count);

    // Downcast to MPI parallel_communicator
    mpi_communicator* myMPICommunicator = (mpi_communicator*)parallel_communicator_;

    int N = 0;
    myMPICommunicator->TestSome(count, requests, N, &completed[0]);
    assert("post: Number of completed requests must N > 0" && (N > 0) && (N < (count - 1)));

    if (N > 0)
    {
        completed.resize(N);
        return true;
    }
    else
    {
        completed.resize(0);
        return false;
    }
}
}  // namespace parallel_communicator
