// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_multi_process_controller
 * @brief   Multiprocessing communication superclass
 *
 * parallel_multi_process_controller is used to control multiple processes
 * in a distributed computing environment. It has
 * methods for executing single/multiple method(s) on multiple processors,
 * triggering registered callbacks (Remote Methods) (AddRMI(), TriggerRMI())
 * and communication. Please note that the communication is done using
 * the parallel_communicator which is accessible to the user. Therefore it is
 * possible to get the parallel_communicator with GetCommunicator() and use
 * it to send and receive data. This is the encouraged communication method.
 * Remote method invocation does not use that communicator. Each rank
 * listens with listen_rmi() and connects with connect_rmi(). A trigger is
 * one gRPC call, and it returns after the destination has run the callback.
 * mpi_controller exchanges the host:port strings on the user communicator
 * during Initialize and then uses gRPC for the calls themselves.
 *
 * There are two trigger shapes. TriggerRMIOnAllChildren walks a binary tree
 * from rank 0. When BroadcastTriggerRMI is set, the root fans the same call
 * out to every other rank. Every rank on one controller must use the same
 * shape. Mixing the two shapes is not correct behavior. The channel has no
 * TLS. Build with PARALLEL_COMMUNICATOR_ENABLE_GRPC to enable it.
 *
 * @sa
 * mpi_controller
 * parallel_communicator mpi_communicator
 */

#ifndef parallel_multi_process_controller_h
#define parallel_multi_process_controller_h

#include <cstdint>
#include <string>
#include <vector>

#include "exception.h"
#include "parallel_communicator.h"  // Needed for direct access to parallel_communicator
#include "parallel_macros.h"

namespace parallel_communicator
{
class parallel_multi_process_controller;
class parallel_multi_process_stream;
class parallel_process_group;
class parallel_process;

// The type of function that gets called when new processes are initiated.
typedef void (*parallel_processFunctionType)(
    parallel_multi_process_controller* controller, void* userData);

// The type of function that gets called when an RMI is triggered.
typedef void (*rmi_function)(
    void* localArg, void* remoteArg, int remoteArgLength, int remoteProcessId);

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_multi_process_controller
{
public:
    MACRO_OBJECT_LIFETIME(parallel_multi_process_controller);

    /**
     * This method is for setting up the processes.
     * If a subclass needs to initialize process communication (i.e. MPI)
     * it would over ride this method.
     */
    virtual void Initialize(int* MACRO_UNUSED(argc), char*** MACRO_UNUSED(argv)) = 0;

    /**
     * This method is for setting up the processes.
     * If a subclass needs to initialize process communication (i.e. MPI)
     * it would over ride this method.  Provided for initialization outside this package.
     */
    virtual void Initialize(
        int* MACRO_UNUSED(argc), char*** MACRO_UNUSED(argv), int initializedExternally) = 0;

    /**
     * This method is for cleaning up.
     * If a subclass needs to clean up process communication (i.e. MPI)
     * it would over ride this method.
     */
    virtual void Finalize() = 0;

    /**
     * This method is for cleaning up.
     * If a subclass needs to clean up process communication (i.e. MPI)
     * it would over ride this method.  Provided for finalization outside this package.
     */
    virtual void Finalize(int finalizedExternally) = 0;

    //@{
    /**
     * Set the number of processes you will be using.  This defaults
     * to the maximum number available.  If you set this to a value
     * higher than the default, you will get an error.
     */
    void SetNumberOfProcesses(int num);
    int  GetNumberOfProcesses();
    //@}

    /**
     * Set the SingleMethod to f() and the UserData of the
     * for the method to be executed by all of the processes
     * when SingleMethodExecute is called.  All the processes will
     * start by calling this function.
     */
    void SetSingleMethod(parallel_processFunctionType, void* data);

    /**
     * Object-oriented flavor of SetSingleMethod(). Instead of passing
     * some function pointer and user data, a parallel_process object is passed
     * where the method to execute is Execute() and the data the object itself.
     */
    void SetSingleProcessObject(parallel_process* p);

    /**
     * Execute the SingleMethod (as define by SetSingleMethod) using
     * this->number_of_processes_ processes.  This will only return when
     * all the processes finish executing their methods.
     */
    virtual void SingleMethodExecute() = 0;

    /**
     * Set the MultipleMethod to f() and the UserData of the
     * for the method to be executed by the process index
     * when MultipleMethodExecute is called.  This is for having each
     * process start with a different function and data argument.
     */
    void SetMultipleMethod(int index, parallel_processFunctionType, void* data);

    /**
     * Execute the MultipleMethods (as define by calling SetMultipleMethod
     * for each of the required this->number_of_processes_ methods) using
     * this->number_of_processes_ processes.
     */
    virtual void MultipleMethodExecute() = 0;

    /**
     * Tells you which process [0, NumProcess) you are in.
     */
    virtual int GetLocalProcessId();

    /**
     * This convenience method returns the controller associated with the
     * local process.  It returns nullptr until the processes are spawned.
     * It is better if you hang on to the controller passed as an argument to the
     * SingleMethod or MultipleMethod functions.
     */
    static parallel_multi_process_controller* GetGlobalController();

    /**
     * Creates a new controller with the processes specified by the given group.
     * The new controller will already be initialized for you.  You are
     * responsible for deleting the controller once you are done.  It is invalid
     * to pass this method a group with a different parallel_communicator than is used by
     * this controller.  This operation is collective across all processes
     * defined in the group.  It is undefined what will happen if the group is not
     * the same on all processes.  This method must be called by all processes in
     * the controller regardless of whether they are in the group.  nullptr is
     * returned on all process not in the group.
     */
    virtual parallel_multi_process_controller* CreateSubController(parallel_process_group* group);

    /**
     * Partitions this controller based on a coloring.  That is, each process
     * passes in a color.  All processes with the same color are grouped into the
     * same partition.  The processes are ordered by their self-assigned key.
     * Lower keys have lower process ids.  Ties are broken by the current process
     * ids.  (For example, if all the keys are 0, then the resulting processes
     * will be ordered in the same way.)  This method returns a new controller to
     * each process that represents the local partition.  This is basically the
     * same operation as MPI_Comm_split.
     */
    virtual parallel_multi_process_controller* PartitionController(int localColor, int localKey);

    //------------------ RMIs --------------------

    /**
     * Register remote method invocation in the receiving process
     * which makes the call.  It must have a unique tag as an RMI id.
     * The rmi_function has several arguments: localArg (same as passed in),
     * remoteArg, remoteArgLength (memory passed by process triggering the RMI),
     * remoteProcessId.
     * Since only one callback can be registered per tag, this method will remove
     * any previously registered callback for the given tag.
     * Returns a unique Id for the RMI registration which can be used to
     * unregister the callback. RemoveRMI() should be preferred over
     * RemoveFirstRMI() since it avoid accidental removal of callbacks.
     */
    virtual unsigned long AddRMI(rmi_function, void* localArg, int tag);

    /**
     * Remove the first RMI matching the tag.
     */
    virtual int RemoveFirstRMI(int tag);

    /**
     * Remove the RMI matching the id. The id is the same id returned by
     * AddRMI().
     */
    virtual int RemoveRMI(unsigned long id);

    /**
     * Take an RMI away.
     */
    virtual void RemoveRMI(rmi_function f, void* arg, int tag)
    {
        (void)f;
        (void)arg;
        (void)tag;
        MACRO_THROW("RemoveRMI Not Implemented Yet");
    };

    /**
     * These methods are a part of the newer API to add multiple rmi callbacks.
     * When the RMI is triggered, all the callbacks are called
     * Adds a new callback for an RMI. Returns the identifier for the callback.
     */
    virtual unsigned long AddRMICallback(rmi_function, void* localArg, int tag);

    /**
     * These methods are a part of the newer API to add multiple rmi callbacks.
     * When the RMI is triggered, all the callbacks are called
     * Removes all callbacks for the tag.
     */
    virtual void RemoveAllRMICallbacks(int tag);

    /**
     * Remove a callback. Returns true is the remove was successful.
     */
    virtual bool RemoveRMICallback(unsigned long id);

    /**
     * A method to trigger a method invocation in another process.
     */
    void TriggerRMI(int remoteProcessId, void* arg, int argLength, int tag);

    /**
     * A convenience method.  Called on process 0 to break "ProcessRMIs" loop
     * on all other processes.
     */
    void TriggerBreakRMIs();

    /**
     * Binds the gRPC service that carries remote method invocation and
     * returns advertise_host:port. A hostname is published as an IPv4
     * address. The socket listens on all interfaces. Call connect_rmi
     * after every rank has a port.
     */
    std::string listen_rmi(const char* advertise_host = nullptr);

    /**
     * Connects this process to every rank. endpoints is indexed by rank
     * and local_rank is this process. listen_rmi must already have returned.
     * TriggerRMI to another rank waits until that rank's ProcessRMIs has
     * run the callback.
     */
    void connect_rmi(const std::vector<std::string>& endpoints, int local_rank);

    /**
     * Convenience method when the arg is a string.
     */
    void TriggerRMI(int remoteProcessId, const char* arg, int tag)
    {
        this->TriggerRMI(remoteProcessId, (void*)arg, static_cast<int>(strlen(arg)) + 1, tag);
    }

    /**
     * Convenience method when there is no argument.
     */
    void TriggerRMI(int remoteProcessId, int tag)
    {
        this->TriggerRMI(remoteProcessId, nullptr, 0, tag);
    }

    //@{
    /**
     * This is a convenicence method to trigger an RMI call on all the "children"
     * of the current node. The children of the current node can be determined by
     * drawing a binary tree starting at node 0 and then assigned nodes ids
     * incrementally in a breadth-first fashion from left to right. This is
     * designed to be used when trigger an RMI call on all satellites from the
     * root node.
     */
    void TriggerRMIOnAllChildren(void* arg, int argLength, int tag);
    void TriggerRMIOnAllChildren(const char* arg, int tag)
    {
        this->TriggerRMIOnAllChildren((void*)arg, static_cast<int>(strlen(arg)) + 1, tag);
    }
    void TriggerRMIOnAllChildren(int tag) { this->TriggerRMIOnAllChildren(nullptr, 0, tag); }
    void BroadcastTriggerRMIOnAllChildren(void* arg, int argLength, int tag);
    //@}

    //@{
    /**
     * Calling this method gives control to the controller to start
     * processing RMIs. Possible return values are:
     * RMI_NO_ERROR,
     * RMI_TAG_ERROR : rmi tag could not be received,
     * RMI_ARG_ERROR : rmi arg could not be received.
     * If reportErrors is false, no MACRO_THROW is called.
     * ProcessRMIs() calls ProcessRMIs(int) with reportErrors = 0.
     * If dont_loop is 1, this call just process one RMI message
     * and exits.
     */
    int ProcessRMIs(int reportErrors, int dont_loop = 0);
    int ProcessRMIs();
    int BroadcastProcessRMIs(int reportErrors, int dont_loop = 0);
    //@}

    //@{
    /**
     * Setting this flag to 1 will cause the ProcessRMIs loop to return.
     * Callers waiting in ProcessRMIs return as well.
     */
    MACRO_CORE_SET(BreakFlag, int);
    MACRO_CORE_GET(BreakFlag, int);
    //@}

    //@{
    /**
     * Setting this flag to 1 will cause the TriggerRMIOnAllChildren to use
     * a collective broadcast operation to communicate the RMI tag to the
     * satellites.
     */
    MACRO_CORE_SET(BroadcastTriggerRMI, bool);
    MACRO_CORE_GET(BroadcastTriggerRMI, bool);
    MACRO_PARALLEL_SET_BOOLEAN(BroadcastTriggerRMI, bool);
    //@}

    //@{
    /**
     * Returns the parallel_communicator associated with this controller.
     * A default parallel_communicator is created in constructor.
     */
    MACRO_PARALLEL_GET_OBJECT(parallel_communicator_, parallel_communicator);

    auto GetCommunicator() { return parallel_communicator_; }
    //@}

    /**
     * Accessor to some default tags.
     */
    static int GetBreakRMITag() { return BREAK_RMI_TAG; }
    static int GetRMITag() { return RMI_TAG; }
    static int GetRMIArgTag() { return RMI_ARG_TAG; }

    enum Errors : std::uint8_t
    {
        RMI_NO_ERROR,
        RMI_TAG_ERROR,
        RMI_ARG_ERROR
    };

    enum Consts : std::int8_t
    {
        ANY_SOURCE     = -1,
        INVALID_SOURCE = -2
    };

    enum Tags : std::uint8_t
    {
        RMI_TAG              = 1,
        RMI_ARG_TAG          = 2,
        BREAK_RMI_TAG        = 3,
        XML_WRITER_DATA_INFO = 4
    };

    /**
     * This method can be used to synchronize processes.
     */
    void Barrier();

    static void SetGlobalController(parallel_multi_process_controller* controller);

    //------------------ Communication --------------------

    //@{
    /**
     * This method sends data to another process.  Tag eliminates ambiguity
     * when multiple sends or receives exist in the same process.
     * It is recommended to use custom tag number over 100.
     * parallel_communicator reserves tags 10 through 16 for collectives.
     * BREAK_RMI_TAG (3) is the callback id of the built-in break handler,
     * not a message tag on this communicator.
     */
    int Send(const int* data, int64_t length, int remoteProcessId, int tag);
    int Send(const short* data, int64_t length, int remoteProcessId, int tag);
    int Send(const unsigned short* data, int64_t length, int remoteProcessId, int tag);
    int Send(const unsigned int* data, int64_t length, int remoteProcessId, int tag);
    int Send(const unsigned long* data, int64_t length, int remoteProcessId, int tag);
    int Send(const long* data, int64_t length, int remoteProcessId, int tag);
    int Send(const signed char* data, int64_t length, int remoteProcessId, int tag);
    int Send(const char* data, int64_t length, int remoteProcessId, int tag);
    int Send(const unsigned char* data, int64_t length, int remoteProcessId, int tag);
    int Send(const float* data, int64_t length, int remoteProcessId, int tag);
    int Send(const double* data, int64_t length, int remoteProcessId, int tag);
    int Send(const long long* data, int64_t length, int remoteProcessId, int tag);
    int Send(const unsigned long long* data, int64_t length, int remoteProcessId, int tag);

    // int Send(data_object* data, int remoteId, int tag);
    // int Send(data_array* data, int remoteId, int tag);
    //@}

    /**
     * Send a stream to another process. parallel_multi_process_stream makes it possible
     * to send data with arbitrary length and different base types to the other
     * process(es). Instead of making several Send() requests for each type of
     * arguments, it's generally more efficient to push the arguments into the
     * stream and the send the stream over.
     */
    int Send(const parallel_multi_process_stream& stream, int remoteId, int tag);

    //@{
    /**
     * This method receives data from a corresponding send. It blocks
     * until the receive is finished.  It calls methods in "data"
     * to communicate the sending data. In the overrloads that take in a \c
     * maxlength argument, this length is the maximum length of the message to
     * receive. If the maxlength is less than the length of the message sent by
     * the sender, an error will be flagged. Once a message is received, use the
     * GetCount() method to determine the actual size of the data received.
     */
    int Receive(int* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(unsigned int* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(short* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(unsigned short* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(long* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(unsigned long* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(char* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(unsigned char* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(signed char* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(float* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(double* data, int64_t maxlength, int remoteProcessId, int tag);
    int Receive(long long* data, int64_t maxLength, int remoteProcessId, int tag);
    int Receive(unsigned long long* data, int64_t maxLength, int remoteProcessId, int tag);

    // int Receive(data_object* data, int remoteId, int tag);
    // int Receive(data_array* data, int remoteId, int tag);
    //@}

    /**
     * Receive a stream from the other processes.
     */
    int Receive(parallel_multi_process_stream& stream, int remoteId, int tag);

    // data_object* ReceiveDataObject(int remoteId, int tag);

    /**
     * Returns the number of words received by the most recent Receive().
     * Note that this is not the number of bytes received, but the number of items
     * of the data-type received by the most recent Receive() eg. if
     * Receive(int*,..) was used, then this returns the number of ints received;
     * if Receive(double*,..) was used, then this returns the number of doubles
     * received etc. The return value is valid only after a successful Receive().
     */
    int64_t GetCount();

    //---------------------- Collective Operations ----------------------

    //@{
    /**
     * Broadcast sends the array in the process with id \c srcProcessId to all of
     * the other processes.  All processes must call these method with the same
     * arguments in order for it to complete.
     */
    int Broadcast(int* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(unsigned int* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(short* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(unsigned short* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(long* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(unsigned long* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(unsigned char* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(char* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(signed char* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(float* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(double* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(long long* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    int Broadcast(unsigned long long* data, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(data, length, srcProcessId);
    }
    /* int Broadcast(data_object* data, int srcProcessId)
     {
         return parallel_communicator_->Broadcast(data, srcProcessId);
     }
     int Broadcast(data_array* data, int srcProcessId)
     {
         return parallel_communicator_->Broadcast(data, srcProcessId);
     }*/
    //@}

    int Broadcast(parallel_multi_process_stream& stream, int srcProcessId)
    {
        return parallel_communicator_->Broadcast(stream, srcProcessId);
    }

    //@{
    /**
     * Gather collects arrays in the process with id \c destProcessId.  Each
     * process (including the destination) sends the contents of its send buffer
     * to the destination process.  The destination process receives the
     * messages and stores them in rank order.  The \c length argument
     * (which must be the same on all processes) is the length of the
     * sendBuffers.  The \c recvBuffer (on the destination process) must be of
     * length length*numProcesses.  Gather is the inverse operation of Scatter.
     */
    int Gather(const int* sendBuffer, int* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const short* sendBuffer, short* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const unsigned short* sendBuffer,
        unsigned short*              recvBuffer,
        int64_t                      length,
        int                          destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const long* sendBuffer, long* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const unsigned long* sendBuffer,
        unsigned long*              recvBuffer,
        int64_t                     length,
        int                         destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const unsigned char* sendBuffer,
        unsigned char*              recvBuffer,
        int64_t                     length,
        int                         destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const char* sendBuffer, char* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const float* sendBuffer, float* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const double* sendBuffer, double* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(
        const long long* sendBuffer, long long* recvBuffer, int64_t length, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }
    int Gather(const unsigned long long* sendBuffer,
        unsigned long long*              recvBuffer,
        int64_t                          length,
        int                              destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, length, destProcessId);
    }

    /*int Gather(data_array* sendBuffer, data_array* recvBuffer, int destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, destProcessId);
    }*/
    //@}

    /**
     * Gathers data_object (\c sendBuffer) from all ranks to the \c destProcessId.
     * @param[in] sendBuffer - data object to send from local process. Can be null if
     * not sending any data from the current process.
     * @param[out] recvBuffer - vector of data objects to receive data on the receiving
     * rank (identified by \c destProcessId). This may be
     * empty or filled with data object instances. If empty,
     * data objects will be created as needed. If not empty,
     * existing data object will be used.
     * @param[in] destProcessId - process id to gather on.
     * @return - 1 on success, 0 on failure.
     */
    /*int Gather(
        data_object*                                   sendBuffer,
        ::std::vector<smart_ptr<data_object>>& recvBuffer,
        int                                                destProcessId)
    {
        return parallel_communicator_->Gather(sendBuffer, recvBuffer, destProcessId);
    }*/

    //@{
    /**
     * GatherV is the vector variant of Gather.  It extends the functionality of
     * Gather by allowing a varying count of data from each process.
     * GatherV collects arrays in the process with id \c destProcessId.  Each
     * process (including the destination) sends the contents of its send buffer
     * to the destination process.  The destination process receives the
     * messages and stores them in rank order.  The \c sendLength argument
     * defines how much the local process sends to \c destProcessId and
     * \c recvLengths is an array containing the amount \c destProcessId
     * receives from each process, in rank order.
     */
    int GatherV(const int* sendBuffer,
        int*               recvBuffer,
        int64_t            sendLength,
        int64_t*           recvLengths,
        int64_t*           offsets,
        int                destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const unsigned int* sendBuffer,
        unsigned int*               recvBuffer,
        int64_t                     sendLength,
        int64_t*                    recvLengths,
        int64_t*                    offsets,
        int                         destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const short* sendBuffer,
        short*               recvBuffer,
        int64_t              sendLength,
        int64_t*             recvLengths,
        int64_t*             offsets,
        int                  destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const unsigned short* sendBuffer,
        unsigned short*               recvBuffer,
        int64_t                       sendLength,
        int64_t*                      recvLengths,
        int64_t*                      offsets,
        int                           destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const long* sendBuffer,
        long*               recvBuffer,
        int64_t             sendLength,
        int64_t*            recvLengths,
        int64_t*            offsets,
        int                 destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const unsigned long* sendBuffer,
        unsigned long*               recvBuffer,
        int64_t                      sendLength,
        int64_t*                     recvLengths,
        int64_t*                     offsets,
        int                          destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const unsigned char* sendBuffer,
        unsigned char*               recvBuffer,
        int64_t                      sendLength,
        int64_t*                     recvLengths,
        int64_t*                     offsets,
        int                          destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const char* sendBuffer,
        char*               recvBuffer,
        int64_t             sendLength,
        int64_t*            recvLengths,
        int64_t*            offsets,
        int                 destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const signed char* sendBuffer,
        signed char*               recvBuffer,
        int64_t                    sendLength,
        int64_t*                   recvLengths,
        int64_t*                   offsets,
        int                        destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const float* sendBuffer,
        float*               recvBuffer,
        int64_t              sendLength,
        int64_t*             recvLengths,
        int64_t*             offsets,
        int                  destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const double* sendBuffer,
        double*               recvBuffer,
        int64_t               sendLength,
        int64_t*              recvLengths,
        int64_t*              offsets,
        int                   destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const long long* sendBuffer,
        long long*               recvBuffer,
        int64_t                  sendLength,
        int64_t*                 recvLengths,
        int64_t*                 offsets,
        int                      destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    int GatherV(const unsigned long long* sendBuffer,
        unsigned long long*               recvBuffer,
        int64_t                           sendLength,
        int64_t*                          recvLengths,
        int64_t*                          offsets,
        int                               destProcessId)
    {
        return parallel_communicator_->GatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, destProcessId);
    }
    //@}

    /*int GatherV(
        data_array* sendBuffer,
        data_array* recvBuffer,
        int64_t*        recvLengths,
        int64_t*        offsets,
        int             destProcessId)
    {
        return parallel_communicator_->GatherV(sendBuffer, recvBuffer, recvLengths, offsets,
    destProcessId);
    }
    int GatherV(
        data_array*   sendBuffer,
        data_array*   recvBuffer,
        id_typeArray* recvLengths,
        id_typeArray* offsets,
        int               destProcessId)
    {
        return parallel_communicator_->GatherV(sendBuffer, recvBuffer, recvLengths, offsets,
    destProcessId);
    }*/

    //@{
    /**
     * This special form of GatherV will automatically determine \c recvLengths
     * and \c offsets to tightly pack the data in the \c recvBuffer in process
     * order.  It will also resize \c recvBuffer in order to accommodate the
     * incoming data (unlike the other GatherV variants).
     */
    /* int GatherV(data_array* sendBuffer, data_array* recvBuffer, int destProcessId)
     {
         return parallel_communicator_->GatherV(sendBuffer, recvBuffer, destProcessId);
     }
     int GatherV(
         data_object* sendData, smart_ptr<data_object>* recvData, int destProcessId)
     {
         return parallel_communicator_->GatherV(sendData, recvData, destProcessId);
     }*/
    //@}

    //@{
    /**
     * Scatter takes an array in the process with id \c srcProcessId and
     * distributes it.  Each process (including the source) receives a portion of
     * the send buffer.  Process 0 receives the first \c length values, process 1
     * receives the second \c length values, and so on.  Scatter is the inverse
     * operation of Gather.
     */
    int Scatter(const int* sendBuffer, int* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const short* sendBuffer, short* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const unsigned short* sendBuffer,
        unsigned short*               recvBuffer,
        int64_t                       length,
        int                           srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const long* sendBuffer, long* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const unsigned long* sendBuffer,
        unsigned long*               recvBuffer,
        int64_t                      length,
        int                          srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const unsigned char* sendBuffer,
        unsigned char*               recvBuffer,
        int64_t                      length,
        int                          srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const char* sendBuffer, char* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const float* sendBuffer, float* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const double* sendBuffer, double* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(
        const long long* sendBuffer, long long* recvBuffer, int64_t length, int srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    int Scatter(const unsigned long long* sendBuffer,
        unsigned long long*               recvBuffer,
        int64_t                           length,
        int                               srcProcessId)
    {
        return parallel_communicator_->Scatter(sendBuffer, recvBuffer, length, srcProcessId);
    }
    /* int Scatter(data_array* sendBuffer, data_array* recvBuffer, int srcProcessId)
     {
         return parallel_communicator_->Scatter(sendBuffer, recvBuffer, srcProcessId);
     }*/
    //@}

    //@{
    /**
     * ScatterV is the vector variant of Scatter.  It extends the functionality of
     * Scatter by allowing a varying count of data to each process.
     * ScatterV takes an array in the process with id \c srcProcessId and
     * distributes it.  Each process (including the source) receives a portion of
     * the send buffer defined by the \c sendLengths and \c offsets arrays.
     */
    int ScatterV(const int* sendBuffer,
        int*                recvBuffer,
        int64_t*            sendLengths,
        int64_t*            offsets,
        int64_t             recvLength,
        int                 srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const unsigned int* sendBuffer,
        unsigned int*                recvBuffer,
        int64_t*                     sendLengths,
        int64_t*                     offsets,
        int64_t                      recvLength,
        int                          srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const short* sendBuffer,
        short*                recvBuffer,
        int64_t*              sendLengths,
        int64_t*              offsets,
        int64_t               recvLength,
        int                   srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const unsigned short* sendBuffer,
        unsigned short*                recvBuffer,
        int64_t*                       sendLengths,
        int64_t*                       offsets,
        int64_t                        recvLength,
        int                            srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const long* sendBuffer,
        long*                recvBuffer,
        int64_t*             sendLengths,
        int64_t*             offsets,
        int64_t              recvLength,
        int                  srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const unsigned long* sendBuffer,
        unsigned long*                recvBuffer,
        int64_t*                      sendLengths,
        int64_t*                      offsets,
        int64_t                       recvLength,
        int                           srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const unsigned char* sendBuffer,
        unsigned char*                recvBuffer,
        int64_t*                      sendLengths,
        int64_t*                      offsets,
        int64_t                       recvLength,
        int                           srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const char* sendBuffer,
        char*                recvBuffer,
        int64_t*             sendLengths,
        int64_t*             offsets,
        int64_t              recvLength,
        int                  srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const signed char* sendBuffer,
        signed char*                recvBuffer,
        int64_t*                    sendLengths,
        int64_t*                    offsets,
        int64_t                     recvLength,
        int                         srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const float* sendBuffer,
        float*                recvBuffer,
        int64_t*              sendLengths,
        int64_t*              offsets,
        int64_t               recvLength,
        int                   srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const double* sendBuffer,
        double*                recvBuffer,
        int64_t*               sendLengths,
        int64_t*               offsets,
        int64_t                recvLength,
        int                    srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const long long* sendBuffer,
        long long*                recvBuffer,
        int64_t*                  sendLengths,
        int64_t*                  offsets,
        int64_t                   recvLength,
        int                       srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    int ScatterV(const unsigned long long* sendBuffer,
        unsigned long long*                recvBuffer,
        int64_t*                           sendLengths,
        int64_t*                           offsets,
        int64_t                            recvLength,
        int                                srcProcessId)
    {
        return parallel_communicator_->ScatterV(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, srcProcessId);
    }
    //@}

    //@{
    /**
     * Same as gather except that the result ends up on all processes.
     */
    int AllGather(const int* sendBuffer, int* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const short* sendBuffer, short* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const unsigned short* sendBuffer, unsigned short* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const long* sendBuffer, long* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const unsigned long* sendBuffer, unsigned long* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const unsigned char* sendBuffer, unsigned char* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const char* sendBuffer, char* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const signed char* sendBuffer, signed char* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const float* sendBuffer, float* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const double* sendBuffer, double* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(const long long* sendBuffer, long long* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    int AllGather(
        const unsigned long long* sendBuffer, unsigned long long* recvBuffer, int64_t length)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer, length);
    }
    /*int AllGather(data_array* sendBuffer, data_array* recvBuffer)
    {
        return parallel_communicator_->AllGather(sendBuffer, recvBuffer);
    }*/
    //@}

    //@{
    /**
     * Same as GatherV except that the result is placed in all processes.
     */
    int AllGatherV(const int* sendBuffer,
        int*                  recvBuffer,
        int64_t               sendLength,
        int64_t*              recvLengths,
        int64_t*              offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const unsigned int* sendBuffer,
        unsigned int*                  recvBuffer,
        int64_t                        sendLength,
        int64_t*                       recvLengths,
        int64_t*                       offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const short* sendBuffer,
        short*                  recvBuffer,
        int64_t                 sendLength,
        int64_t*                recvLengths,
        int64_t*                offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const unsigned short* sendBuffer,
        unsigned short*                  recvBuffer,
        int64_t                          sendLength,
        int64_t*                         recvLengths,
        int64_t*                         offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const long* sendBuffer,
        long*                  recvBuffer,
        int64_t                sendLength,
        int64_t*               recvLengths,
        int64_t*               offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const unsigned long* sendBuffer,
        unsigned long*                  recvBuffer,
        int64_t                         sendLength,
        int64_t*                        recvLengths,
        int64_t*                        offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const unsigned char* sendBuffer,
        unsigned char*                  recvBuffer,
        int64_t                         sendLength,
        int64_t*                        recvLengths,
        int64_t*                        offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const char* sendBuffer,
        char*                  recvBuffer,
        int64_t                sendLength,
        int64_t*               recvLengths,
        int64_t*               offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const signed char* sendBuffer,
        signed char*                  recvBuffer,
        int64_t                       sendLength,
        int64_t*                      recvLengths,
        int64_t*                      offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const float* sendBuffer,
        float*                  recvBuffer,
        int64_t                 sendLength,
        int64_t*                recvLengths,
        int64_t*                offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const double* sendBuffer,
        double*                  recvBuffer,
        int64_t                  sendLength,
        int64_t*                 recvLengths,
        int64_t*                 offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const long long* sendBuffer,
        long long*                  recvBuffer,
        int64_t                     sendLength,
        int64_t*                    recvLengths,
        int64_t*                    offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    int AllGatherV(const unsigned long long* sendBuffer,
        unsigned long long*                  recvBuffer,
        int64_t                              sendLength,
        int64_t*                             recvLengths,
        int64_t*                             offsets)
    {
        return parallel_communicator_->AllGatherV(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets);
    }
    /* int AllGatherV(
         data_array* sendBuffer,
         data_array* recvBuffer,
         int64_t*        recvLengths,
         int64_t*        offsets)
     {
         return parallel_communicator_->AllGatherV(sendBuffer, recvBuffer, recvLengths, offsets);
     }*/
    //@}

    /**
     * This special form of AllGatherV will automatically determine \c recvLengths
     * and \c offsets to tightly pack the data in the \c recvBuffer in process
     * order.  It will also resize \c recvBuffer in order to accommodate the
     * incoming data (unlike the other GatherV variants).
     */
    /*int AllGatherV(data_array* sendBuffer, data_array* recvBuffer)
    {
        return parallel_communicator_->AllGatherV(sendBuffer, recvBuffer);
    }*/

    //@{
    /**
     * Reduce an array to the given destination process.  This version of Reduce
     * takes an identifier defined in the
     * parallel_communicator::StandardOperations enum to define the operation.
     */
    int Reduce(
        const int* sendBuffer, int* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned int* sendBuffer,
        unsigned int*              recvBuffer,
        int64_t                    length,
        int                        operation,
        int                        destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const short* sendBuffer,
        short*              recvBuffer,
        int64_t             length,
        int                 operation,
        int                 destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned short* sendBuffer,
        unsigned short*              recvBuffer,
        int64_t                      length,
        int                          operation,
        int                          destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(
        const long* sendBuffer, long* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned long* sendBuffer,
        unsigned long*              recvBuffer,
        int64_t                     length,
        int                         operation,
        int                         destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned char* sendBuffer,
        unsigned char*              recvBuffer,
        int64_t                     length,
        int                         operation,
        int                         destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(
        const char* sendBuffer, char* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const signed char* sendBuffer,
        signed char*              recvBuffer,
        int64_t                   length,
        int                       operation,
        int                       destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const float* sendBuffer,
        float*              recvBuffer,
        int64_t             length,
        int                 operation,
        int                 destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const double* sendBuffer,
        double*              recvBuffer,
        int64_t              length,
        int                  operation,
        int                  destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const long long* sendBuffer,
        long long*              recvBuffer,
        int64_t                 length,
        int                     operation,
        int                     destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned long long* sendBuffer,
        unsigned long long*              recvBuffer,
        int64_t                          length,
        int                              operation,
        int                              destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    /*int Reduce(
        data_array* sendBuffer, data_array* recvBuffer, int operation, int destProcessId)
    {
        return parallel_communicator_->Reduce(sendBuffer, recvBuffer, operation, destProcessId);
    }*/
    //@}

    //@{
    /**
     * Reduce an array to the given destination process.  This version of Reduce
     * takes a custom operation as a subclass of parallel_communicator::Operation.
     */
    int Reduce(const int*                 sendBuffer,
        int*                              recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned int*        sendBuffer,
        unsigned int*                     recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const short*               sendBuffer,
        short*                            recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned short*      sendBuffer,
        unsigned short*                   recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const long*                sendBuffer,
        long*                             recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned long*       sendBuffer,
        unsigned long*                    recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned char*       sendBuffer,
        unsigned char*                    recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const char*                sendBuffer,
        char*                             recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const signed char*         sendBuffer,
        signed char*                      recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const float*               sendBuffer,
        float*                            recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const double*              sendBuffer,
        double*                           recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const long long*           sendBuffer,
        long long*                        recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    int Reduce(const unsigned long long*  sendBuffer,
        unsigned long long*               recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation,
        int                               destProcessId)
    {
        return parallel_communicator_->Reduce(
            sendBuffer, recvBuffer, length, operation, destProcessId);
    }
    /* int Reduce(
         data_array*               sendBuffer,
         data_array*               recvBuffer,
         parallel_communicator::Operation* operation,
         int                           destProcessId)
     {
         return parallel_communicator_->Reduce(sendBuffer, recvBuffer, operation, destProcessId);
     }*/
    //@}

    //@{
    /**
     * Same as Reduce except that the result is placed in all of the processes.
     */
    int AllReduce(const int* sendBuffer, int* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const short* sendBuffer, short* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(
        const unsigned short* sendBuffer, unsigned short* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const long* sendBuffer, long* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(
        const unsigned long* sendBuffer, unsigned long* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(
        const unsigned char* sendBuffer, unsigned char* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const char* sendBuffer, char* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const float* sendBuffer, float* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const double* sendBuffer, double* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const long long* sendBuffer, long long* recvBuffer, int64_t length, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned long long* sendBuffer,
        unsigned long long*                 recvBuffer,
        int64_t                             length,
        int                                 operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }

    /*int AllReduce(data_array* sendBuffer, data_array* recvBuffer, int operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, operation);
    }*/
    //@}

    int AllReduce(const int*              sendBuffer,
        int*                              recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned int*     sendBuffer,
        unsigned int*                     recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const short*            sendBuffer,
        short*                            recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned short*   sendBuffer,
        unsigned short*                   recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const long*             sendBuffer,
        long*                             recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned long*    sendBuffer,
        unsigned long*                    recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned char*    sendBuffer,
        unsigned char*                    recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const char*             sendBuffer,
        char*                             recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const signed char*      sendBuffer,
        signed char*                      recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const float*            sendBuffer,
        float*                            recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const double*           sendBuffer,
        double*                           recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const long long*        sendBuffer,
        long long*                        recvBuffer,
        int64_t                           length,
        parallel_communicator::Operation* operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }
    int AllReduce(const unsigned long long* sendBuffer,
        unsigned long long*                 recvBuffer,
        int64_t                             length,
        parallel_communicator::Operation*   operation)
    {
        return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, length, operation);
    }

    /* int AllReduce(
         data_array*               sendBuffer,
         data_array*               recvBuffer,
         parallel_communicator::Operation* operation)
     {
         return parallel_communicator_->AllReduce(sendBuffer, recvBuffer, operation);
     }*/

    // Internally implemented RMI to break the process loop.
protected:
    parallel_multi_process_controller();
    virtual ~parallel_multi_process_controller();

    /**
     * Implementation for TriggerRMI() provides subclasses an opportunity to
     * modify the behaviour eg. MPIController provides ability to use SSend
     * instead of Send.
     */
    virtual void TriggerRMIInternal(
        int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate);

    // Publish, adopt, or drop the process-wide gRPC service created by
    // mpi_controller::Initialize. Other controllers in this process share it.
    void publish_world_rmi();
    void adopt_world_rmi();
    void reset_world_rmi();

    parallel_processFunctionType SingleMethod;
    void*                        SingleData;

    void GetMultipleMethod(int index, parallel_processFunctionType& func, void*& data);

    // This is a flag that can be used by the ports to break
    // their update loop. (same as ProcessRMIs)
    int BreakFlag;

    void ProcessRMI(int remoteProcessId, void* arg, int argLength, int rmiTag);

    // This method implements "GetGlobalController".
    // It needs to be virtual and static.
    virtual parallel_multi_process_controller* GetLocalController();

    // This flag can force deep copies during send.
    int ForceDeepCopy;

    // When set, TriggerRMIOnAllChildren fans a gRPC call out to every other
    // rank. When clear, it walks the binary tree from rank 0.
    bool BroadcastTriggerRMI;

    // Note that since the parallel_communicators can be created differently
    // depending on the type of controller, the subclasses are
    // responsible of deleting them.
    parallel_communicator* parallel_communicator_;

    // No longer the RMI transport. Subclasses may still set it. Remote
    // method invocation does not read or write this pointer. The subclass
    // that allocates it still deletes it.
    parallel_communicator* RMICommunicator;

    int service_rmi(int report_errors, int dont_loop);

private:
    parallel_multi_process_controller(const parallel_multi_process_controller&) = delete;
    void operator=(const parallel_multi_process_controller&)                    = delete;

    unsigned long RMICount;
    class internal;
    internal* Internal;
};

// inline int parallel_multi_process_controller::Send(data_object* data, int remoteProcessId,
// int tag)
//{
//    if (parallel_communicator_)
//    {
//        return parallel_communicator_->Send(data, remoteProcessId, tag);
//    }
//    else
//    {
//        return 0;
//    }
//}
//
// inline int parallel_multi_process_controller::Send(data_array* data, int remoteProcessId, int
// tag)
//{
//    if (parallel_communicator_)
//    {
//        return parallel_communicator_->Send(data, remoteProcessId, tag);
//    }
//    else
//    {
//        return 0;
//    }
//}

inline int parallel_multi_process_controller::Send(
    const int* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const short* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const unsigned short* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const unsigned int* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const unsigned long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const signed char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const unsigned char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const float* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const double* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const long long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const unsigned long long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Send(
    const parallel_multi_process_stream& stream, int remoteId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Send(stream, remoteId, tag);
    }
    return 0;
}

// inline int parallel_multi_process_controller::Receive(data_object* data, int remoteProcessId,
// int tag)
//{
//    if (parallel_communicator_)
//    {
//        return parallel_communicator_->Receive(data, remoteProcessId, tag);
//    }
//    else
//    {
//        return 0;
//    }
//}
//
// inline data_object* parallel_multi_process_controller::ReceiveDataObject(int remoteProcessId,
// int tag)
//{
//    if (parallel_communicator_)
//    {
//        return parallel_communicator_->ReceiveDataObject(remoteProcessId, tag);
//    }
//    else
//    {
//        return nullptr;
//    }
//}
//
// inline int parallel_multi_process_controller::Receive(data_array* data, int remoteProcessId,
// int tag)
//{
//    if (parallel_communicator_)
//    {
//        return parallel_communicator_->Receive(data, remoteProcessId, tag);
//    }
//    else
//    {
//        return 0;
//    }
//}

inline int parallel_multi_process_controller::Receive(
    int* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    unsigned int* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    short* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    unsigned short* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    unsigned long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    unsigned char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    signed char* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    float* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    double* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    long long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    unsigned long long* data, int64_t length, int remoteProcessId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(data, length, remoteProcessId, tag);
    }
    else
    {
        return 0;
    }
}

inline int parallel_multi_process_controller::Receive(
    parallel_multi_process_stream& stream, int remoteId, int tag)
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->Receive(stream, remoteId, tag);
    }
    return 0;
}

inline void parallel_multi_process_controller::Barrier()
{
    if (parallel_communicator_)
    {
        parallel_communicator_->Barrier();
    }
}

inline int64_t parallel_multi_process_controller::GetCount()
{
    if (parallel_communicator_)
    {
        return parallel_communicator_->GetCount();
    }
    return 0;
}
}  // namespace parallel_communicator
#endif
