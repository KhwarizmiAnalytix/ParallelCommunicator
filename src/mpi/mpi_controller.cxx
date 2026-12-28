// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "mpi_controller.h"

#include <cassert>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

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
        this->adopt_world_rmi();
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
    this->connect_world_rmi();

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
        this->reset_world_rmi();
        if (mpi_controller::WorldRMICommunicator)
        {
            mpi_controller::WorldRMICommunicator->Delete();
            mpi_controller::WorldRMICommunicator = nullptr;
        }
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

// The gRPC service replaces the duplicated RMI communicator.
void mpi_controller::InitializeRMICommunicator() {}

void mpi_controller::connect_world_rmi()
{
#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    const char*       host      = ProcessorName[0] != '\0' ? ProcessorName : nullptr;
    const std::string endpoint  = this->listen_rmi(host);
    constexpr int     kCapacity = 256;
    if (endpoint.size() >= static_cast<std::size_t>(kCapacity))
    {
        MACRO_THROW("RMI endpoint does not fit in the exchange buffer.");
    }

    char mine[kCapacity] = {};
    std::memcpy(mine, endpoint.data(), endpoint.size());

    const int         size = this->GetNumberOfProcesses();
    std::vector<char> gathered(
        static_cast<std::size_t>(kCapacity) * static_cast<std::size_t>(size));
    mpi_communicator* mpi_comm = mpi_communicator::SafeDownCast(parallel_communicator_);
    if (mpi_comm == nullptr || mpi_comm->GetMPIComm() == nullptr ||
        mpi_comm->GetMPIComm()->GetHandle() == nullptr)
    {
        MACRO_THROW("Could not exchange RMI endpoints.");
    }
    if (MPI_Allgather(mine,
            kCapacity,
            MPI_CHAR,
            gathered.data(),
            kCapacity,
            MPI_CHAR,
            *mpi_comm->GetMPIComm()->GetHandle()) != MPI_SUCCESS)
    {
        MACRO_THROW("Could not exchange RMI endpoints.");
    }

    std::vector<std::string> endpoints;
    endpoints.reserve(static_cast<std::size_t>(size));
    for (int rank = 0; rank < size; ++rank)
    {
        const char* at = gathered.data() + static_cast<std::size_t>(rank) * kCapacity;
        endpoints.emplace_back(at);
    }
    this->connect_rmi(endpoints, this->GetLocalProcessId());
    this->publish_world_rmi();
#else
    // Remote triggers throw until the library is built with gRPC.
#endif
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
    mpi_communicator* myMPICommunicator = static_cast<mpi_communicator*>(parallel_communicator_);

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
    mpi_communicator* myMPICommunicator = static_cast<mpi_communicator*>(parallel_communicator_);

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
    mpi_communicator* myMPICommunicator = static_cast<mpi_communicator*>(parallel_communicator_);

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
    mpi_communicator* myMPICommunicator = static_cast<mpi_communicator*>(parallel_communicator_);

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
