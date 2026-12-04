
#include "parallel_socket_controller.h"

#include "parallel_process_group.h"
#include "parallel_socket_communicator.h"

#if defined(_WIN32) && !defined(__CYGWIN__)
#define WINDOWS_FULL
#include "core_windows.h"
#define WSA_VERSION MAKEWORD(1, 1)
#endif

namespace parallel_communicator
{
int parallel_socket_controller::Initialized = 0;

MACRO_CORE_STANDARD_NEW(parallel_socket_controller);

//----------------------------------------------------------------------------
parallel_socket_controller::parallel_socket_controller()
{
    parallel_communicator_ = parallel_socket_communicator::New();
    this->RMICommunicator  = parallel_communicator_;
}

//----------------------------------------------------------------------------
parallel_socket_controller::~parallel_socket_controller()
{
    parallel_communicator_->Delete();
    parallel_communicator_ = this->RMICommunicator = nullptr;
}

//----------------------------------------------------------------------------
void parallel_socket_controller::Initialize(int*, char***)
{
    if (parallel_socket_controller::Initialized)
    {
        MACRO_LOG_WARNING("Already initialized.");
        return;
    }

#if defined(_WIN32) && !defined(__CYGWIN__)
    WSAData wsaData;
    if (WSAStartup(WSA_VERSION, &wsaData))
    {
        MACRO_THROW("Could not initialize sockets !");
    }
#endif
    parallel_socket_controller::Initialized = 1;
}

//----------------------------------------------------------------------------
void parallel_socket_controller::SetCommunicator(parallel_socket_communicator* comm)
{
    if (comm == parallel_communicator_)
    {
        return;
    }
    if (parallel_communicator_)
    {
        parallel_communicator_->UnRegister(this);
    }
    parallel_communicator_ = comm;
    this->RMICommunicator  = comm;
    if (comm)
    {
        comm->Register(this);
    }
}

//----------------------------------------------------------------------------
int parallel_socket_controller::WaitForConnection(int port)
{
    return parallel_socket_communicator::SafeDownCast(parallel_communicator_)
        ->WaitForConnection(port);
}

//----------------------------------------------------------------------------
void parallel_socket_controller::CloseConnection()
{
    parallel_socket_communicator::SafeDownCast(parallel_communicator_)->CloseConnection();
}

//----------------------------------------------------------------------------
int parallel_socket_controller::ConnectTo(const char* hostName, int port)
{
    return parallel_socket_communicator::SafeDownCast(parallel_communicator_)
        ->ConnectTo(hostName, port);
}

//----------------------------------------------------------------------------
int parallel_socket_controller::GetSwapBytesInReceivedData()
{
    return parallel_socket_communicator::SafeDownCast(parallel_communicator_)
        ->GetSwapBytesInReceivedData();
}

//-----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_socket_controller::CreateCompliantController()
{
    parallel_process_group* group = parallel_process_group::New();
    group->Initialize(parallel_communicator_);
    group->RemoveAllProcessIds();

    // This hack creates sub controllers with differing orders of the processes
    // that will map the ids to be unique on each process.
    if (parallel_socket_communicator::SafeDownCast(parallel_communicator_)->GetIsServer())
    {
        group->AddProcessId(1);
        group->AddProcessId(0);
    }
    else
    {
        group->AddProcessId(0);
        group->AddProcessId(1);
    }

    parallel_multi_process_controller* compliantController = this->CreateSubController(group);

    group->Delete();

    return compliantController;
}
}  // namespace parallel_communicator