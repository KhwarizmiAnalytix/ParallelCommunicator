// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

// This will be the default.
#include "parallel_multi_process_controller.h"

#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "parallel_dummy_controller.h"
#include "parallel_process.h"
#include "parallel_process_group.h"
#include "parallel_sub_communicator.h"

#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
#if defined(_WIN32) && !defined(__CYGWIN__)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#endif
#include "grpc_rmi_transport.h"
#endif

namespace parallel_communicator
{
//-----------------------------------------------------------------------------
// Stores internal members that cannot or should not be exposed in the header
// file (for example, because they use templated types).
class parallel_multi_process_controller::internal
{
public:
    std::unordered_map<int, parallel_processFunctionType> MultipleMethod;
    std::unordered_map<int, void*>                        MultipleData;

    class rmi_callback
    {
    public:
        unsigned long Id;
        rmi_function  Function;
        void*         LocalArgument;
    };

    typedef std::vector<rmi_callback> RMICallbackVector;

    // key == tag, value == vector of rmi_callback instances.
    typedef std::unordered_map<int, RMICallbackVector> RMICallbackMap;
    RMICallbackMap                                     RMICallbacks;

#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    std::shared_ptr<grpc_rmi_transport> transport;
#endif
};

#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
namespace
{
struct world_rmi_state
{
    std::shared_ptr<grpc_rmi_transport> transport;
};

world_rmi_state& world_rmi()
{
    static world_rmi_state state;
    return state;
}
}  // namespace
#endif

//----------------------------------------------------------------------------
// An RMI function that will break the "ProcessRMIs" loop.
static void controller_break_rmi(
    void* localArg, void* remoteArg, int remoteArgLength, int MACRO_UNUSED(remoteId))
{
    (void)remoteArg;
    (void)remoteArgLength;
    parallel_multi_process_controller* controller =
        static_cast<parallel_multi_process_controller*>(localArg);
    controller->SetBreakFlag(1);
}

// ----------------------------------------------------------------------------
// Single method used when launching a single process.
static void controller_run(parallel_multi_process_controller* c, void* arg)
{
    parallel_process* p = reinterpret_cast<parallel_process*>(arg);
    p->SetController(c);
    p->Execute();
}

//----------------------------------------------------------------------------
parallel_multi_process_controller::parallel_multi_process_controller()
{
    this->Internal = new internal;

    this->RMICount = 1;

    this->SingleMethod = nullptr;
    this->SingleData   = nullptr;

    parallel_communicator_ = nullptr;
    this->RMICommunicator  = nullptr;

    this->BreakFlag     = 0;
    this->ForceDeepCopy = 1;

    this->BroadcastTriggerRMI = false;

    // Define an rmi internally to exit from the processing loop.
    this->AddRMI(controller_break_rmi, this, BREAK_RMI_TAG);
}

//----------------------------------------------------------------------------
// This is an old comment that I do not know is true:
// (We need to have a "GetNetReferenceCount" to avoid memory leaks.)
parallel_multi_process_controller::~parallel_multi_process_controller()
{
    delete this->Internal;
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::SetNumberOfProcesses(int num)
{
    if (parallel_communicator_)
    {
        parallel_communicator_->SetNumberOfProcesses(num);
    }
    else
    {
        MACRO_THROW("Communicator not set.");
    }
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::GetNumberOfProcesses()
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->GetNumberOfProcesses();
    }
    else
    {
        MACRO_THROW("Communicator not set.");
        return 0;
    }
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::GetLocalProcessId()
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->GetLocalProcessId();
    }
    else
    {
        MACRO_THROW("Communicator not set.");
        return -1;
    }
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::SetSingleMethod(parallel_processFunctionType f, void* data)
{
    this->SingleMethod = f;
    this->SingleData   = data;
}

// ----------------------------------------------------------------------------
void parallel_multi_process_controller::SetSingleProcessObject(parallel_process* p)
{
    this->SetSingleMethod(controller_run, p);
}

//----------------------------------------------------------------------------
// Set one of the user defined methods that will be run on number_of_processes_
// processes when MultipleMethodExecute is called. This method should be
// called with index = 0, 1, ..,  number_of_processes_-1 to set up all the
// required user defined methods
void parallel_multi_process_controller::SetMultipleMethod(
    int index, parallel_processFunctionType f, void* data)
{
    // You can only set the method for 0 through number_of_processes_-1
    if (index >= this->GetNumberOfProcesses())
    {
        MACRO_THROW("Can't set method " << index << " with a processes count of "
                                        << this->GetNumberOfProcesses());
    }
    else
    {
        this->Internal->MultipleMethod[index] = f;
        this->Internal->MultipleData[index]   = data;
    }
}

//-----------------------------------------------------------------------------
void parallel_multi_process_controller::GetMultipleMethod(
    int index, parallel_processFunctionType& func, void*& data)
{
    if (this->Internal->MultipleMethod.find(index) != this->Internal->MultipleMethod.end())
    {
        func = this->Internal->MultipleMethod[index];
        data = this->Internal->MultipleData[index];
    }
    else
    {
        func = nullptr;
        data = nullptr;
    }
}

//-----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_multi_process_controller::CreateSubController(
    parallel_process_group* group)
{
    if (group->GetCommunicator() != parallel_communicator_)
    {
        MACRO_THROW("Invalid group for creating a sub controller.");
        return nullptr;
    }

    if (group->FindProcessId(this->GetLocalProcessId()) < 0)
    {
        // The group does not contain this process.  Just return nullptr.
        return nullptr;
    }

    parallel_sub_communicator* subcomm = parallel_sub_communicator::New();
    subcomm->SetGroup(group);

    // We only need a basic implementation of parallel_multi_process_controller for the
    // subgroup, so we just use parallel_dummy_controller here.  It's a bit of a misnomer
    // and may lead to confusion, but I think it's better than creating yet
    // another class we have to maintain.
    parallel_dummy_controller* subcontroller = parallel_dummy_controller::New();
    subcontroller->SetCommunicator(subcomm);
    subcontroller->SetRMICommunicator(subcomm);

    // subcomm->Delete();

    return subcontroller;
}

//-----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_multi_process_controller::PartitionController(
    int localColor, int localKey)
{
    parallel_multi_process_controller* subController = nullptr;

    int numProc = this->GetNumberOfProcesses();

    std::vector<int> allColors(numProc);
    this->AllGather(&localColor, &allColors[0], 1);

    std::vector<int> allKeys(numProc);
    this->AllGather(&localKey, &allKeys[0], 1);

    std::vector<bool> inPartition;
    inPartition.assign(numProc, false);

    for (int i = 0; i < numProc; i++)
    {
        if (inPartition[i])
        {
            continue;
        }
        int            targetColor = allColors[i];
        std::list<int> partitionIds;  // Make sorted list, then put in group.
        for (int j = i; j < numProc; j++)
        {
            if (allColors[j] != targetColor)
            {
                continue;
            }
            inPartition[j]                = true;
            std::list<int>::iterator iter = partitionIds.begin();
            while ((iter != partitionIds.end()) && (allKeys[*iter] <= allKeys[j]))
            {
                ++iter;
            }
            partitionIds.insert(iter, j);
        }
        // Copy list into process group.
        std::shared_ptr<parallel_process_group> group(
            parallel_process_group::New(), detail::release<parallel_process_group>);
        group->Initialize(this);
        group->RemoveAllProcessIds();
        for (std::list<int>::iterator iter = partitionIds.begin(); iter != partitionIds.end();
            ++iter)
        {
            group->AddProcessId(*iter);
        }
        // Use group to create controller.
        parallel_multi_process_controller* sc = this->CreateSubController(group.get());
        if (sc)
        {
            subController = sc;
        }
    }

    return subController;
}

//----------------------------------------------------------------------------
unsigned long parallel_multi_process_controller::AddRMICallback(
    rmi_function callback, void* localArg, int tag)
{
    internal::rmi_callback callbackInfo;
    callbackInfo.Id            = this->RMICount++;
    callbackInfo.Function      = callback;
    callbackInfo.LocalArgument = localArg;
    this->Internal->RMICallbacks[tag].push_back(callbackInfo);
    return callbackInfo.Id;
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::RemoveAllRMICallbacks(int tag)
{
    internal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(tag);
    if (iter != this->Internal->RMICallbacks.end())
    {
        this->Internal->RMICallbacks.erase(iter);
    }
}

//----------------------------------------------------------------------------
bool parallel_multi_process_controller::RemoveRMICallback(unsigned long id)
{
    internal::RMICallbackMap::iterator iterMap;
    for (iterMap = this->Internal->RMICallbacks.begin();
        iterMap != this->Internal->RMICallbacks.end();
        ++iterMap)
    {
        internal::RMICallbackVector::iterator iterVec;
        for (iterVec = iterMap->second.begin(); iterVec != iterMap->second.end(); ++iterVec)
        {
            if (iterVec->Id == id)
            {
                iterMap->second.erase(iterVec);
                return true;
            }
        }
    }
    return false;
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::RemoveFirstRMI(int tag)
{
    internal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(tag);
    if (iter != this->Internal->RMICallbacks.end())
    {
        if (iter->second.begin() != iter->second.end())
        {
            iter->second.erase(iter->second.begin());
            return 1;
        }
    }
    return 0;
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::RemoveRMI(unsigned long id)
{
    return this->RemoveRMICallback(id) ? 1 : 0;
}

//----------------------------------------------------------------------------
unsigned long parallel_multi_process_controller::AddRMI(rmi_function f, void* localArg, int tag)
{
    // Remove any previously registered RMI handler for the tag.
    this->RemoveAllRMICallbacks(tag);
    return this->AddRMICallback(f, localArg, tag);
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::TriggerRMIOnAllChildren(
    void* arg, int argLength, int rmiTag)
{
    if (this->BroadcastTriggerRMI)
    {
        this->BroadcastTriggerRMIOnAllChildren(arg, argLength, rmiTag);
    }  // END if use broadcast method
    else
    {
        int myid     = this->GetLocalProcessId();
        int childid  = 2 * myid + 1;
        int numProcs = this->GetNumberOfProcesses();
        if (numProcs > childid)
        {
            this->TriggerRMIInternal(childid, arg, argLength, rmiTag, true);
        }
        childid++;
        if (numProcs > childid)
        {
            this->TriggerRMIInternal(childid, arg, argLength, rmiTag, true);
        }
    }  // END else
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::TriggerRMI(
    int remoteProcessId, void* arg, int argLength, int rmiTag)
{
    if (this->BroadcastTriggerRMI)
    {
        MACRO_THROW("TriggerRMI should not be called when BroadcastTriggerRMI is ON");
    }

    // Deal with sending RMI to ourself here for now.
    if (remoteProcessId == this->GetLocalProcessId())
    {
        this->ProcessRMI(remoteProcessId, arg, argLength, rmiTag);
        return;
    }

    this->TriggerRMIInternal(remoteProcessId, arg, argLength, rmiTag, false);
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::BroadcastTriggerRMIOnAllChildren(
    void* arg, int argLength, int rmiTag)
{
    // Rank 0 calls this. Every other rank is waiting in ProcessRMIs.
    const int me  = this->GetLocalProcessId();
    const int num = this->GetNumberOfProcesses();
    for (int rank = 0; rank < num; ++rank)
    {
        if (rank == me)
        {
            continue;
        }
        this->TriggerRMIInternal(rank, arg, argLength, rmiTag, false);
    }
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::BroadcastProcessRMIs(int reportErrors, int dont_loop)
{
    return this->service_rmi(reportErrors, dont_loop);
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::TriggerRMIInternal(
    int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate)
{
#ifndef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    (void)remoteProcessId;
    (void)arg;
    (void)argLength;
    (void)rmiTag;
    (void)propagate;
    MACRO_THROW(
        "Remote method invocation uses gRPC. Configure with PARALLEL_COMMUNICATOR_ENABLE_GRPC=ON.");
#else
    if (!this->Internal->transport)
    {
        MACRO_THROW("RMI transport is not connected. Call listen_rmi and connect_rmi.");
    }
    if (argLength < 0)
    {
        MACRO_THROW("RMI argument length is negative.");
    }
    this->Internal->transport->invoke(
        remoteProcessId, rmiTag, arg, argLength, propagate, this->GetLocalProcessId());
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::TriggerBreakRMIs()
{
    int idx, num;

    if (this->BroadcastTriggerRMI == 1)
    {
        this->BroadcastTriggerRMIOnAllChildren(nullptr, 0, BREAK_RMI_TAG);
        return;
    }

    if (this->GetLocalProcessId() != 0)
    {
        MACRO_THROW("Break should be triggered from process 0.");
        return;
    }

    num = this->GetNumberOfProcesses();
    for (idx = 1; idx < num; ++idx)
    {
        this->TriggerRMI(idx, nullptr, 0, BREAK_RMI_TAG);
    }
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::ProcessRMIs()
{
    return this->ProcessRMIs(1, 0);
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::ProcessRMIs(int reportErrors, int dont_loop)
{
    return this->service_rmi(reportErrors, dont_loop);
}

//----------------------------------------------------------------------------
#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
// gRPC's resolver does not use mDNS, so a name such as host.local is not
// dialable. Publish an IPv4 address, preferring one that is not loopback.
std::string dialable_rmi_host(const std::string& host)
{
    in_addr parsed = {};
    if (!host.empty() && inet_pton(AF_INET, host.c_str(), &parsed) == 1)
    {
        return host;
    }

    addrinfo hints     = {};
    hints.ai_family    = AF_INET;
    hints.ai_socktype  = SOCK_STREAM;
    addrinfo*   result = nullptr;
    const char* query  = host.empty() ? nullptr : host.c_str();
    std::string chosen = "127.0.0.1";
    if (getaddrinfo(query, nullptr, &hints, &result) == 0)
    {
        for (addrinfo* it = result; it != nullptr; it = it->ai_next)
        {
            if (it->ai_family != AF_INET || it->ai_addr == nullptr)
            {
                continue;
            }
            char        text[INET_ADDRSTRLEN] = {};
            const auto* address               = reinterpret_cast<sockaddr_in*>(it->ai_addr);
            if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text)) == nullptr)
            {
                continue;
            }
            chosen = text;
            if (chosen != "127.0.0.1")
            {
                break;
            }
        }
        freeaddrinfo(result);
    }
    return chosen;
}
#endif

std::string parallel_multi_process_controller::listen_rmi(const char* advertise_host)
{
#ifndef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    (void)advertise_host;
    MACRO_THROW(
        "Remote method invocation uses gRPC. Configure with PARALLEL_COMMUNICATOR_ENABLE_GRPC=ON.");
    return {};
#else
    if (!this->Internal->transport)
    {
        this->Internal->transport = std::make_shared<grpc_rmi_transport>();
    }
    std::string host;
    if (advertise_host != nullptr && advertise_host[0] != '\0')
    {
        host = advertise_host;
    }
    else
    {
        char buffer[256] = {};
        if (::gethostname(buffer, sizeof(buffer) - 1) != 0 || buffer[0] == '\0')
        {
            host.clear();
        }
        else
        {
            host = buffer;
        }
    }
    return this->Internal->transport->listen(dialable_rmi_host(std::move(host)));
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::connect_rmi(
    const std::vector<std::string>& endpoints, int local_rank)
{
#ifndef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    (void)endpoints;
    (void)local_rank;
    MACRO_THROW(
        "Remote method invocation uses gRPC. Configure with PARALLEL_COMMUNICATOR_ENABLE_GRPC=ON.");
#else
    if (!this->Internal->transport)
    {
        MACRO_THROW("RMI transport is not listening. Call listen_rmi first.");
    }
    this->Internal->transport->connect(endpoints, local_rank);
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::publish_world_rmi()
{
#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    world_rmi().transport = this->Internal->transport;
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::adopt_world_rmi()
{
#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    this->Internal->transport = world_rmi().transport;
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::reset_world_rmi()
{
#ifdef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    if (world_rmi().transport)
    {
        world_rmi().transport->shutdown();
        world_rmi().transport.reset();
    }
    if (this->Internal->transport)
    {
        this->Internal->transport->shutdown();
        this->Internal->transport.reset();
    }
#endif
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::service_rmi(int report_errors, int dont_loop)
{
#ifndef PARALLEL_COMMUNICATOR_ENABLE_GRPC
    (void)dont_loop;
    if (report_errors)
    {
        MACRO_THROW("Remote method invocation uses gRPC. Configure with "
                    "PARALLEL_COMMUNICATOR_ENABLE_GRPC=ON.");
    }
    return RMI_TAG_ERROR;
#else
    if (!this->Internal->transport)
    {
        if (report_errors)
        {
            MACRO_THROW("RMI transport is not connected. Call listen_rmi and connect_rmi.");
        }
        return RMI_TAG_ERROR;
    }

    int error = RMI_NO_ERROR;
    do
    {
        grpc_rmi_transport::invocation invocation;
        grpc_rmi_transport::ticket     ticket;
        if (!this->Internal->transport->wait(invocation, ticket))
        {
            if (report_errors)
            {
                MACRO_THROW("Could not receive RMI trigger message.");
            }
            error = RMI_TAG_ERROR;
            break;
        }

        struct finish_on_exit
        {
            grpc_rmi_transport::ticket& ticket;
            int                         status = 1;
            ~finish_on_exit() { this->ticket.finish(this->status); }
        } guard{ticket};

        unsigned char* arg = invocation.argument.empty() ? nullptr : invocation.argument.data();
        const int      arg_length = static_cast<int>(invocation.argument.size());
        if (invocation.propagate && this->GetNumberOfProcesses() > 3)
        {
            this->TriggerRMIOnAllChildren(arg, arg_length, invocation.tag);
        }
        this->ProcessRMI(invocation.source_rank, arg, arg_length, invocation.tag);
        guard.status = 0;  // cppcheck-suppress unreadVariable

        if (this->BreakFlag)
        {
            this->BreakFlag = 0;
            return error;
        }
    } while (!dont_loop);

    return error;
#endif
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::ProcessRMI(
    int remoteProcessId, void* arg, int argLength, int rmiTag)
{
    // we build the list of callbacks to call and then invoke them to handle the
    // case where the callback removes the callback.
    std::vector<internal::rmi_callback> callbacks;

    internal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(rmiTag);
    if (iter != this->Internal->RMICallbacks.end())
    {
        internal::RMICallbackVector::iterator iterVec;
        for (iterVec = iter->second.begin(); iterVec != iter->second.end(); ++iterVec)
        {
            if (iterVec->Function)
            {
                callbacks.push_back(*iterVec);
            }
        }
    }

    if (callbacks.empty())
    {
        MACRO_THROW(
            "Process " << this->GetLocalProcessId() << " Could not find RMI with tag " << rmiTag);
    }

    std::vector<internal::rmi_callback>::iterator citer;
    for (citer = callbacks.begin(); citer != callbacks.end(); ++citer)
    {
        (*citer->Function)(citer->LocalArgument, arg, argLength, remoteProcessId);
    }
}
//============================================================================
// The intent is to give access to a processes controller from a static method.

static parallel_multi_process_controller* global_multi_process_controller = nullptr;

//----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_multi_process_controller::GetGlobalController()
{
    if (global_multi_process_controller == nullptr)
    {
        return nullptr;
    }

    return global_multi_process_controller->GetLocalController();
}

//----------------------------------------------------------------------------
// This can be overridden in the subclass to translate controllers.
parallel_multi_process_controller* parallel_multi_process_controller::GetLocalController()
{
    return global_multi_process_controller;
}

//----------------------------------------------------------------------------
// This can be overridden in the subclass to translate controllers.
void parallel_multi_process_controller::SetGlobalController(
    parallel_multi_process_controller* controller)
{
    global_multi_process_controller = controller;
}
}  // namespace parallel_communicator