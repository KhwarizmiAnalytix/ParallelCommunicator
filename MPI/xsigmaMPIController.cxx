
#include "xsigmaMPIController.h"

#include <cassert>

#include "Core/memory/smart_ptr.h"
#include "xsigmaMPI.h"

namespace xsigma
{
#define XSIGMA_CREATE(type, name) xsigma::smart_ptr<type> name = xsigma::smart_ptr<type>::New()

int  xsigmaMPIController::Initialized                           = 0;
char xsigmaMPIController::ProcessorName[MPI_MAX_PROCESSOR_NAME] = "";
int  xsigmaMPIController::UseSsendForRMI                        = 0;

MACRO_CORE_STANDARD_NEW(xsigmaMPIController);

//----------------------------------------------------------------------------
xsigmaMPIController::xsigmaMPIController()
{
    // If MPI was already initialized obtain rank and size.
    if (xsigmaMPIController::Initialized)
    {
        this->InitializeCommunicator(xsigmaMPICommunicator::GetWorldCommunicator());
        // Copy xsigmaMPIController::WorldRMICommunicataor which is created when
        // MPI is initialized
        xsigmaMPICommunicator* comm = xsigmaMPICommunicator::New();
        comm->CopyFrom(xsigmaMPIController::WorldRMICommunicator);
        this->RMICommunicator = comm;
    }
}

//----------------------------------------------------------------------------
xsigmaMPIController::~xsigmaMPIController()
{
    this->SetCommunicator(0);
    if (this->RMICommunicator)
    {
        this->RMICommunicator->Delete();
    }
}

xsigmaMPICommunicator* xsigmaMPIController::WorldRMICommunicator = 0;

//----------------------------------------------------------------------------
void xsigmaMPIController::TriggerRMIInternal(
    int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate)
{
    xsigmaMPICommunicator* mpiComm   = xsigmaMPICommunicator::SafeDownCast(this->RMICommunicator);
    int                    use_ssend = mpiComm->GetUseSsend();
    if (xsigmaMPIController::UseSsendForRMI == 1 && use_ssend == 0)
    {
        mpiComm->SetUseSsend(1);
    }

    this->Superclass::TriggerRMIInternal(remoteProcessId, arg, argLength, rmiTag, propagate);

    if (xsigmaMPIController::UseSsendForRMI == 1 && use_ssend == 0)
    {
        mpiComm->SetUseSsend(0);
    }
}

//----------------------------------------------------------------------------
void xsigmaMPIController::Initialize()
{
    this->Initialize(0, 0, 1);
}

//----------------------------------------------------------------------------
void xsigmaMPIController::Initialize(int* argc, char*** argv, int initializedExternally)
{
    if (xsigmaMPIController::Initialized)
    {
        XSIGMA_LOG_WARNING("Already initialized.");
        return;
    }

    // Can be done once in the program.
    xsigmaMPIController::Initialized = 1;
    if (initializedExternally == 0)
    {
        MPI_Init(argc, argv);
    }
    this->InitializeCommunicator(xsigmaMPICommunicator::GetWorldCommunicator());

    int tmp;
    MPI_Get_processor_name(ProcessorName, &tmp);
    // Make a copy of MPI_COMM_WORLD creating a new context.
    // This is used in the creating of the parallel_communicators after
    // Initialize() has been called. It has to be done here
    // because for this to work, all processes have to call
    // MPI_Comm_dup and this is the only method which is
    // guaranteed to be called by all processes.
    xsigmaMPIController::WorldRMICommunicator = xsigmaMPICommunicator::New();
    xsigmaMPIController::WorldRMICommunicator->Duplicate(
        (xsigmaMPICommunicator*)parallel_communicator_);
    this->RMICommunicator = xsigmaMPIController::WorldRMICommunicator;
    // Since we use Delete to get rid of the reference, we should use nullptr to register.
    this->RMICommunicator->Register(nullptr);

    this->Modified();
}

const char* xsigmaMPIController::GetProcessorName()
{
    return ProcessorName;
}

// Good-bye world
// There should be no MPI calls after this.
// (Except maybe MPI_XXX_free()) unless finalized externally.
void xsigmaMPIController::Finalize(int finalizedExternally)
{
    if (xsigmaMPIController::Initialized)
    {
        xsigmaMPIController::WorldRMICommunicator->Delete();
        xsigmaMPIController::WorldRMICommunicator = 0;
        xsigmaMPICommunicator::WorldCommunicator->Delete();
        xsigmaMPICommunicator::WorldCommunicator = 0;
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
        xsigmaMPIController::Initialized = 0;
        this->Modified();
    }
}

// Called by SetCommunicator and constructor. It frees but does
// not set RMIHandle (which should not be set by using MPI_Comm_dup
// during construction).
void xsigmaMPIController::InitializeCommunicator(xsigmaMPICommunicator* comm)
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
void xsigmaMPIController::InitializeRMICommunicator()
{
    if (this->RMICommunicator)
    {
        this->RMICommunicator->Delete();
        this->RMICommunicator = 0;
    }
    if (parallel_communicator_)
    {
        this->RMICommunicator = xsigmaMPICommunicator::New();
        ((xsigmaMPICommunicator*)this->RMICommunicator)
            ->Duplicate((xsigmaMPICommunicator*)parallel_communicator_);
    }
}

void xsigmaMPIController::SetCommunicator(xsigmaMPICommunicator* comm)
{
    this->InitializeCommunicator(comm);
    this->InitializeRMICommunicator();
}

//----------------------------------------------------------------------------
// Execute the method set as the SingleMethod.
void xsigmaMPIController::SingleMethodExecute()
{
    if (!xsigmaMPIController::Initialized)
    {
        XSIGMA_LOG_WARNING("MPI has to be initialized first.");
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
            XSIGMA_LOG_WARNING("SingleMethod not set.");
        }
    }
}

//----------------------------------------------------------------------------
// Execute the methods set as the MultipleMethods.
void xsigmaMPIController::MultipleMethodExecute()
{
    if (!xsigmaMPIController::Initialized)
    {
        XSIGMA_LOG_WARNING("MPI has to be initialized first.");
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
            XSIGMA_LOG_WARNING("MultipleMethod " << i << " not set.");
        }
    }
}

char* xsigmaMPIController::ErrorString(int err)
{
    char* buffer = new char[MPI_MAX_ERROR_STRING];
    int   resLen;
    MPI_Error_string(err, buffer, &resLen);
    return buffer;
}

//-----------------------------------------------------------------------------
xsigmaMPIController* xsigmaMPIController::CreateSubController(parallel_process_group* group)
{
    XSIGMA_CREATE(xsigmaMPICommunicator, subcomm);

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

    xsigmaMPIController* controller = xsigmaMPIController::New();
    controller->SetCommunicator(subcomm);
    return controller;
}

//-----------------------------------------------------------------------------
xsigmaMPIController* xsigmaMPIController::PartitionController(int localColor, int localKey)
{
    XSIGMA_CREATE(xsigmaMPICommunicator, subcomm);

    if (!subcomm->SplitInitialize(parallel_communicator_, localColor, localKey))
    {
        return nullptr;
    }

    xsigmaMPIController* controller = xsigmaMPIController::New();
    controller->SetCommunicator(subcomm);
    return controller;
}

//-----------------------------------------------------------------------------
int xsigmaMPIController::WaitSome(
    const int count, xsigmaMPICommunicator::Request rqsts[], std::vector<int>& completed)
{
    assert("pre: completed array is nullptr!" && (completed.empty()));

    // Allocate set of completed requests
    completed.reserve(1);
    completed.push_back(count);

    // Downcast to MPI parallel_communicator
    xsigmaMPICommunicator* myMPICommunicator = (xsigmaMPICommunicator*)parallel_communicator_;

    // Delegate to MPI parallel_communicator
    int N  = 0;
    int rc = myMPICommunicator->WaitSome(count, rqsts, N, &completed[0]);
    assert("post: Number of completed requests must N > 0" && (N > 0) && (N < (count - 1)));
    completed.resize(N);

    return (rc);
}

//-----------------------------------------------------------------------------
bool xsigmaMPIController::TestAll(const int count, xsigmaMPICommunicator::Request requests[])
{
    int flag = 0;

    // Downcast to MPI parallel_communicator
    xsigmaMPICommunicator* myMPICommunicator = (xsigmaMPICommunicator*)parallel_communicator_;

    myMPICommunicator->TestAll(count, requests, flag);
    if (flag)
    {
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
bool xsigmaMPIController::TestAny(
    const int count, xsigmaMPICommunicator::Request requests[], int& idx)
{
    int flag = 0;

    // Downcast to MPI parallel_communicator
    xsigmaMPICommunicator* myMPICommunicator = (xsigmaMPICommunicator*)parallel_communicator_;

    myMPICommunicator->TestAny(count, requests, idx, flag);
    if (flag)
    {
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
bool xsigmaMPIController::TestSome(
    const int count, xsigmaMPICommunicator::Request requests[], std::vector<int>& completed)
{
    assert("pre: completed array is nullptr" && (completed.empty()));

    // Allocate set of completed requests
    completed.reserve(1);
    completed.push_back(count);

    // Downcast to MPI parallel_communicator
    xsigmaMPICommunicator* myMPICommunicator = (xsigmaMPICommunicator*)parallel_communicator_;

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
}  // namespace xsigma
