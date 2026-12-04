
// This will be the default.
#include "parallel_multi_process_controller.h"

#include <list>
#include <unordered_map>
#include <vector>

#include "Core/memory/aligned_allocator.h"
#include "Core/memory/weak_ptr.h"
#include "Core/util/byte_swap.h"
#include "bounding_box.h"
#include "parallel_dummy_controller.h"
#include "parallel_process.h"
#include "parallel_process_group.h"
#include "parallel_sub_communicator.h"

namespace xsigma
{
//-----------------------------------------------------------------------------
// Stores internal members that cannot or should not be exposed in the header
// file (for example, because they use templated types).
class parallel_multi_process_controller::xsigmaInternal
{
public:
    std::unordered_map<int, parallel_processFunctionType> MultipleMethod;
    std::unordered_map<int, void*>                        MultipleData;

    class xsigmaRMICallback
    {
    public:
        unsigned long         Id;
        xsigmaRMIFunctionType Function;
        void*                 LocalArgument;
    };

    typedef std::vector<xsigmaRMICallback> RMICallbackVector;

    // key == tag, value == vector of xsigmaRMICallback instances.
    typedef std::unordered_map<int, RMICallbackVector> RMICallbackMap;
    RMICallbackMap                                     RMICallbacks;
};

//----------------------------------------------------------------------------
// An RMI function that will break the "ProcessRMIs" loop.
static void xsigmaMultiProcessControllerBreakRMI(
    void* localArg, void* remoteArg, int remoteArgLength, int XSIGMA_UNUSED(remoteId))
{
    (void)remoteArg;
    (void)remoteArgLength;
    parallel_multi_process_controller* controller = (parallel_multi_process_controller*)(localArg);
    controller->SetBreakFlag(1);
}

// ----------------------------------------------------------------------------
// Single method used when launching a single process.
static void xsigmaMultiProcessControllerRun(parallel_multi_process_controller* c, void* arg)
{
    parallel_process* p = reinterpret_cast<parallel_process*>(arg);
    p->SetController(c);
    p->Execute();
}

//----------------------------------------------------------------------------
parallel_multi_process_controller::parallel_multi_process_controller()
{
    this->Internal = new xsigmaInternal;

    this->RMICount = 1;

    this->SingleMethod = nullptr;
    this->SingleData   = nullptr;

    parallel_communicator_ = nullptr;
    this->RMICommunicator  = nullptr;

    this->BreakFlag     = 0;
    this->ForceDeepCopy = 1;

    this->BroadcastTriggerRMI = false;

    // Define an rmi internally to exit from the processing loop.
    this->AddRMI(xsigmaMultiProcessControllerBreakRMI, this, BREAK_RMI_TAG);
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
        XSIGMA_THROW("Communicator not set.");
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
        XSIGMA_THROW("Communicator not set.");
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
        XSIGMA_THROW("Communicator not set.");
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
    this->SetSingleMethod(xsigmaMultiProcessControllerRun, p);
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
        XSIGMA_THROW(
            "Can't set method " << index << " with a processes count of "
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
        XSIGMA_THROW("Invalid group for creating a sub controller.");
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
            continue;
        int            targetColor = allColors[i];
        std::list<int> partitionIds;  // Make sorted list, then put in group.
        for (int j = i; j < numProc; j++)
        {
            if (allColors[j] != targetColor)
                continue;
            inPartition[j]                = true;
            std::list<int>::iterator iter = partitionIds.begin();
            while ((iter != partitionIds.end()) && (allKeys[*iter] <= allKeys[j]))
            {
                ++iter;
            }
            partitionIds.insert(iter, j);
        }
        // Copy list into process group.
        memory_new<parallel_process_group> group;
        group->Initialize(this);
        group->RemoveAllProcessIds();
        for (std::list<int>::iterator iter = partitionIds.begin(); iter != partitionIds.end();
             ++iter)
        {
            group->AddProcessId(*iter);
        }
        // Use group to create controller.
        parallel_multi_process_controller* sc = this->CreateSubController(group);
        if (sc)
        {
            subController = sc;
        }
    }

    return subController;
}

//----------------------------------------------------------------------------
unsigned long parallel_multi_process_controller::AddRMICallback(
    xsigmaRMIFunctionType callback, void* localArg, int tag)
{
    xsigmaInternal::xsigmaRMICallback callbackInfo;
    callbackInfo.Id            = this->RMICount++;
    callbackInfo.Function      = callback;
    callbackInfo.LocalArgument = localArg;
    this->Internal->RMICallbacks[tag].push_back(callbackInfo);
    return callbackInfo.Id;
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::RemoveAllRMICallbacks(int tag)
{
    xsigmaInternal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(tag);
    if (iter != this->Internal->RMICallbacks.end())
    {
        this->Internal->RMICallbacks.erase(iter);
    }
}

//----------------------------------------------------------------------------
bool parallel_multi_process_controller::RemoveRMICallback(unsigned long id)
{
    xsigmaInternal::RMICallbackMap::iterator iterMap;
    for (iterMap = this->Internal->RMICallbacks.begin();
         iterMap != this->Internal->RMICallbacks.end();
         ++iterMap)
    {
        xsigmaInternal::RMICallbackVector::iterator iterVec;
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
    xsigmaInternal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(tag);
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
unsigned long parallel_multi_process_controller::AddRMI(
    xsigmaRMIFunctionType f, void* localArg, int tag)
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
        XSIGMA_THROW("TriggerRMI should not be called when BroadcastTriggerRMI is ON");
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
    // This is called by the root process, namely rank 0. The satellite ranks
    // call BroadcastProcessRMIs().

    int triggerMessage[128];
    triggerMessage[0] = rmiTag;
    triggerMessage[1] = argLength;

    // Note: We don't need to set the local process ID & propagate

    // We send the header in Little Endian order.
    byte_swap::SwapLERange(triggerMessage, 2);

    // If possible, send the data over a single broadcast
    int buffer_size = sizeof(int) * (126 /*128-2*/);
    if ((argLength >= 0) && (argLength < buffer_size))
    {
        if (argLength > 0)
        {
            memcpy(&triggerMessage[2], arg, argLength);
        }
        this->RMICommunicator->Broadcast(triggerMessage, 128, 0);
    }
    else
    {
        this->RMICommunicator->Broadcast(triggerMessage, 128, 0);
        this->RMICommunicator->Broadcast(reinterpret_cast<unsigned char*>(arg), argLength, 0);
    }
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::BroadcastProcessRMIs(
    XSIGMA_UNUSED int reportErrors, int dont_loop)
{
    int            triggerMessage[128];
    int            rmiTag;
    int            argLength;
    unsigned char* arg   = nullptr;
    int            error = RMI_NO_ERROR;

    // this->InvokeEvent(xsigma::command::StartEvent);

    do
    {
        this->RMICommunicator->Broadcast(triggerMessage, 128, 0);

#ifdef XSIGMA_WORDS_BIGENDIAN
        // Header is sent in little-endian form. We need to convert it to big
        // endian.
        byte_swap::SwapLERange(triggerMessage, 2);
#endif

        rmiTag    = triggerMessage[0];
        argLength = triggerMessage[1];

        if (argLength > 0)
        {
            arg             = new unsigned char[argLength];
            int buffer_size = sizeof(int) * (126 /*128-2*/);

            if (argLength < buffer_size)
            {
                memcpy(arg, &triggerMessage[2], argLength);
            }  // END if message is inline
            else
            {
                this->RMICommunicator->Broadcast(arg, argLength, 0);
            }  // END else message was not inline

        }  // END if non-null arguments

        this->ProcessRMI(0 /*we broadcast from rank 0*/, arg, argLength, rmiTag);

        delete[] arg;
        arg = nullptr;

        // check for break
        if (this->BreakFlag)
        {
            this->BreakFlag = 0;
            // this->InvokeEvent(xsigma::command::EndEvent);
            return error;
        }

    } while (!dont_loop);

    // this->InvokeEvent(xsigma::command::EndEvent);
    return error;
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::TriggerRMIInternal(
    int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate)
{
    int triggerMessage[128];
    triggerMessage[0] = rmiTag;
    triggerMessage[1] = argLength;

    // It is important for the remote process to know what process invoked it.
    // Multiple processes might try to invoke the method at the same time.
    // The remote method will know where to get additional args.
    triggerMessage[2] = this->GetLocalProcessId();

    // Pass the propagate flag.
    triggerMessage[3] = propagate ? 1 : 0;

    // We send the header in Little Endian order.
    byte_swap::SwapLERange(triggerMessage, 4);

    // If the message is small, we will try to get the message sent over using a
    // single Send(), rather than two. This helps speed up communication
    // significantly, since sending multiple small messages is generally slower
    // than sending a single large message.
    if (argLength >= 0 && static_cast<unsigned int>(argLength) < sizeof(int) * (128 - 4))
    {
        if (argLength > 0)
        {
            memcpy(&triggerMessage[4], arg, argLength);
        }
        int num_bytes = static_cast<int>(4 * sizeof(int)) + argLength;
        this->RMICommunicator->Send(
            reinterpret_cast<unsigned char*>(triggerMessage), num_bytes, remoteProcessId, RMI_TAG);
    }
    else
    {
        this->RMICommunicator->Send(
            reinterpret_cast<unsigned char*>(triggerMessage),
            static_cast<int>(4 * sizeof(int)),
            remoteProcessId,
            RMI_TAG);
        if (argLength > 0)
        {
            this->RMICommunicator->Send((char*)arg, argLength, remoteProcessId, RMI_ARG_TAG);
        }
    }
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
        XSIGMA_THROW("Break should be triggered from process 0.");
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
    if (this->BroadcastTriggerRMI)
    {
        return this->BroadcastProcessRMIs(reportErrors, dont_loop);
    }

    // this->InvokeEvent(xsigma::command::StartEvent);
    int            triggerMessage[128];
    unsigned char* arg   = nullptr;
    int            error = RMI_NO_ERROR;

    do
    {
        if (!this->RMICommunicator->Receive(
                reinterpret_cast<unsigned char*>(triggerMessage),
                static_cast<int64_t>(128 * sizeof(int)),
                ANY_SOURCE,
                RMI_TAG) ||
            this->RMICommunicator->GetCount() < static_cast<int>(4 * sizeof(int)))
        {
            if (reportErrors)
            {
                XSIGMA_THROW("Could not receive RMI trigger message.");
            }
            error = RMI_TAG_ERROR;
            break;
        }
#ifdef XSIGMA_WORDS_BIGENDIAN
        // Header is sent in little-endian form. We need to convert it to big
        // endian.
        byte_swap::SwapLERange(triggerMessage, 4);
#endif

        if (triggerMessage[1] > 0)
        {
            arg = new unsigned char[triggerMessage[1]];
            // If the message length is small enough, the TriggerRMIInternal() call
            // packs the message data inline. So depending on the message length we
            // use the inline data or make a second receive to fetch the data.
            if (static_cast<unsigned int>(triggerMessage[1]) < sizeof(int) * (128 - 4))
            {
                int num_bytes = static_cast<int>(4 * sizeof(int)) + triggerMessage[1];
                if (this->RMICommunicator->GetCount() != num_bytes)
                {
                    if (reportErrors)
                    {
                        XSIGMA_THROW("Could not receive the RMI argument in its entirety.");
                    }
                    error = RMI_ARG_ERROR;
                    break;
                }
                memcpy(arg, &triggerMessage[4], triggerMessage[1]);
            }
            else
            {
                if (!this->RMICommunicator->Receive(
                        (char*)(arg), triggerMessage[1], triggerMessage[2], RMI_ARG_TAG) ||
                    this->RMICommunicator->GetCount() != triggerMessage[1])
                {
                    if (reportErrors)
                    {
                        XSIGMA_THROW("Could not receive RMI argument.");
                    }
                    error = RMI_ARG_ERROR;
                    break;
                }
            }
        }
        if (triggerMessage[3] == 1 && this->GetNumberOfProcesses() > 3)  // propagate==true
        {
            this->TriggerRMIOnAllChildren(arg, triggerMessage[1], triggerMessage[0]);
        }
        this->ProcessRMI(triggerMessage[2], arg, triggerMessage[1], triggerMessage[0]);
        delete[] arg;
        arg = nullptr;

        // check for break
        if (this->BreakFlag)
        {
            this->BreakFlag = 0;
            // this->InvokeEvent(xsigma::command::EndEvent);
            return error;
        }
    } while (!dont_loop);

    // this->InvokeEvent(xsigma::command::EndEvent);
    return error;
}

//----------------------------------------------------------------------------
void parallel_multi_process_controller::ProcessRMI(
    int remoteProcessId, void* arg, int argLength, int rmiTag)
{
    // we build the list of callbacks to call and then invoke them to handle the
    // case where the callback removes the callback.
    std::vector<xsigmaInternal::xsigmaRMICallback> callbacks;

    xsigmaInternal::RMICallbackMap::iterator iter = this->Internal->RMICallbacks.find(rmiTag);
    if (iter != this->Internal->RMICallbacks.end())
    {
        xsigmaInternal::RMICallbackVector::iterator iterVec;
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
        XSIGMA_THROW(
            "Process " << this->GetLocalProcessId() << " Could not find RMI with tag " << rmiTag);
    }

    std::vector<xsigmaInternal::xsigmaRMICallback>::iterator citer;
    for (citer = callbacks.begin(); citer != callbacks.end(); ++citer)
    {
        (*citer->Function)(citer->LocalArgument, arg, argLength, remoteProcessId);
    }
}
//----------------------------------------------------------------------------
int parallel_multi_process_controller::Reduce(
    const bounding_box& sendBuffer, bounding_box& recvBuffer, int destProcessId)
{
    if (this->GetNumberOfProcesses() <= 1)
    {
        recvBuffer = sendBuffer;
        return 1;
    }

    double send_min[3] = {
        std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max()};
    double send_max[3] = {
        std::numeric_limits<double>::min(),
        std::numeric_limits<double>::min(),
        std::numeric_limits<double>::min()};
    if (sendBuffer.IsValid())
    {
        sendBuffer.GetMinPoint(send_min);
        sendBuffer.GetMaxPoint(send_max);
    }
    double recv_min[3], recv_max[3];
    if (this->Reduce(send_min, recv_min, 3, parallel_communicator::MIN_OP, destProcessId) &&
        this->Reduce(send_max, recv_max, 3, parallel_communicator::MAX_OP, destProcessId))
    {
        if (this->GetLocalProcessId() == destProcessId)
        {
            const double bds[6] = {
                recv_min[0], recv_max[0], recv_min[1], recv_max[1], recv_min[2], recv_max[2]};
            recvBuffer.SetBounds(bds);
        }
        return 1;
    }
    return 0;
}

//----------------------------------------------------------------------------
int parallel_multi_process_controller::AllReduce(
    const bounding_box& sendBuffer, bounding_box& recvBuffer)
{
    if (this->GetNumberOfProcesses() <= 1)
    {
        recvBuffer = sendBuffer;
        return 1;
    }

    double send_min[3] = {
        std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max()};
    double send_max[3] = {
        std::numeric_limits<double>::min(),
        std::numeric_limits<double>::min(),
        std::numeric_limits<double>::min()};
    if (sendBuffer.IsValid())
    {
        sendBuffer.GetMinPoint(send_min);
        sendBuffer.GetMaxPoint(send_max);
    }
    double recv_min[3], recv_max[3];
    if (this->AllReduce(send_min, recv_min, 3, parallel_communicator::MIN_OP) &&
        this->AllReduce(send_max, recv_max, 3, parallel_communicator::MAX_OP))
    {
        const double bds[6] = {
            recv_min[0], recv_max[0], recv_min[1], recv_max[1], recv_min[2], recv_max[2]};
        recvBuffer.SetBounds(bds);
        return 1;
    }
    return 0;
}

//============================================================================
// The intent is to give access to a processes controller from a static method.

static xsigma::weak_ptr<parallel_multi_process_controller> XSIGMA_GLOBAL_MULTI_PROCESS_CONTROLLER;

//----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_multi_process_controller::GetGlobalController()
{
    if (XSIGMA_GLOBAL_MULTI_PROCESS_CONTROLLER == nullptr)
    {
        return nullptr;
    }

    return XSIGMA_GLOBAL_MULTI_PROCESS_CONTROLLER->GetLocalController();
}

//----------------------------------------------------------------------------
// This can be overridden in the subclass to translate controllers.
parallel_multi_process_controller* parallel_multi_process_controller::GetLocalController()
{
    return XSIGMA_GLOBAL_MULTI_PROCESS_CONTROLLER;
}

//----------------------------------------------------------------------------
// This can be overridden in the subclass to translate controllers.
void parallel_multi_process_controller::SetGlobalController(
    parallel_multi_process_controller* controller)
{
    XSIGMA_GLOBAL_MULTI_PROCESS_CONTROLLER = controller;
}
}  // namespace xsigma