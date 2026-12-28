// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   mpi_communicator
 * @brief   Class for creating user defined MPI parallel_communicators.
 *
 *
 * This class can be used to create user defined MPI parallel_communicators.
 * The actual creation (with MPI_Comm_create) occurs in Initialize
 * which takes as arguments a super-parallel_communicator and a group of
 * process ids. The new parallel_communicator is created by including the
 * processes contained in the group. The global parallel_communicator
 * (equivalent to MPI_COMM_WORLD) can be obtained using the class
 * method GetWorldCommunicator. It is important to note that
 * this parallel_communicator should not be used on the processes not contained
 * in the group. For example, if the group contains processes 0 and 1,
 * controller->SetCommunicator(parallel_communicator) would cause an MPI error
 * on any other process.
 *
 * @sa
 * mpi_controller parallel_process_group
 */

#ifndef mpi_communicator_h
#define mpi_communicator_h

#include "parallel_communicator.h"
#include "parallel_macros.h"

namespace parallel_communicator
{
class mpi_controller;
class parallel_process_group;

class mpi_communicator_opaque_comm;
class mpi_communicator_opaque_request;
class mpi_communicator_receive_data_info;

#define PARALLEL_COMMUNICATOR_LIBRARY_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_MPI

class PARALLEL_COMMUNICATOR_API mpi_communicator : public parallel_communicator
{
public:
    class PARALLEL_COMMUNICATOR_API Request
    {
    public:
        Request();
        Request(const Request&);
        ~Request();
        Request&                         operator=(const Request&);
        int                              Test();
        void                             Cancel();
        void                             Wait();
        mpi_communicator_opaque_request* Req;
    };

    MACRO_CORE_TYPE(mpi_communicator, parallel_communicator);

    /**
     * Creates an empty parallel_communicator.
     */
    static mpi_communicator* New();

    /**
     * Returns the singleton which behaves as the global
     * parallel_communicator (MPI_COMM_WORLD)
     */
    static mpi_communicator* GetWorldCommunicator();

    /**
     * Used to initialize the parallel_communicator (i.e. create the underlying MPI_Comm).
     * The group must be associated with a valid mpi_communicator.
     */
    int Initialize(parallel_process_group* group);

    /**
     * Used to initialize the parallel_communicator (i.e. create the underlying MPI_Comm)
     * using MPI_Comm_split on the given parallel_communicator. Return values are 1 for success
     * and 0 otherwise.
     */
    int SplitInitialize(parallel_communicator* oldcomm, int color, int key);

    //@{
    /**
     * Performs the actual communication.  You will usually use the convenience
     * Send functions defined in the superclass. Return values are 1 for success
     * and 0 otherwise.
     */
    virtual int SendVoidArray(
        const void* data, int64_t length, int type, int remoteProcessId, int tag) override;
    virtual int ReceiveVoidArray(
        void* data, int64_t length, int type, int remoteProcessId, int tag) override;
    //@}

    //@{
    /**
     * This method sends data to another process (non-blocking).
     * Tag eliminates ambiguity when multiple sends or receives
     * exist in the same process. The last argument,
     * mpi_communicator::Request& req can later be used (with
     * req.Test() ) to test the success of the message. Return values are 1
     * for success and 0 otherwise.
     */
    int NoBlockSend(const int* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockSend(
        const unsigned long* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockSend(const char* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockSend(
        const unsigned char* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockSend(const float* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockSend(const double* data, int length, int remoteProcessId, int tag, Request& req);
#ifdef USE_64BIT_IDS
    int NoBlockSend(const int64_t* data, int length, int remoteProcessId, int tag, Request& req);
#endif
    //@}

    //@{
    /**
     * This method receives data from a corresponding send (non-blocking).
     * The last argument,
     * mpi_communicator::Request& req can later be used (with
     * req.Test() ) to test the success of the message. Return values
     * are 1 for success and 0 otherwise.
     */
    int NoBlockReceive(int* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockReceive(unsigned long* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockReceive(char* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockReceive(unsigned char* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockReceive(float* data, int length, int remoteProcessId, int tag, Request& req);
    int NoBlockReceive(double* data, int length, int remoteProcessId, int tag, Request& req);
#ifdef USE_64BIT_IDS
    int NoBlockReceive(int64_t* data, int length, int remoteProcessId, int tag, Request& req);
#endif
    //@}

    //@{
    /**
     * More efficient implementations of collective operations that use
     * the equivalent MPI commands. Return values are 1 for success
     * and 0 otherwise.
     */
    virtual void Barrier() override;
    virtual int BroadcastVoidArray(void* data, int64_t length, int type, int srcProcessId) override;
    virtual int GatherVoidArray(const void* sendBuffer,
        void*                               recvBuffer,
        int64_t                             length,
        int                                 type,
        int                                 destProcessId) override;
    virtual int GatherVVoidArray(const void* sendBuffer,
        void*                                recvBuffer,
        int64_t                              sendLength,
        int64_t*                             recvLengths,
        int64_t*                             offsets,
        int                                  type,
        int                                  destProcessId) override;
    virtual int ScatterVoidArray(const void* sendBuffer,
        void*                                recvBuffer,
        int64_t                              length,
        int                                  type,
        int                                  srcProcessId) override;
    virtual int ScatterVVoidArray(const void* sendBuffer,
        void*                                 recvBuffer,
        int64_t*                              sendLengths,
        int64_t*                              offsets,
        int64_t                               recvLength,
        int                                   type,
        int                                   srcProcessId) override;
    virtual int AllGatherVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type) override;
    virtual int AllGatherVVoidArray(const void* sendBuffer,
        void*                                   recvBuffer,
        int64_t                                 sendLength,
        int64_t*                                recvLengths,
        int64_t*                                offsets,
        int                                     type) override;
    virtual int ReduceVoidArray(const void* sendBuffer,
        void*                               recvBuffer,
        int64_t                             length,
        int                                 type,
        int                                 operation,
        int                                 destProcessId) override;
    virtual int ReduceVoidArray(const void* sendBuffer,
        void*                               recvBuffer,
        int64_t                             length,
        int                                 type,
        Operation*                          operation,
        int                                 destProcessId) override;
    virtual int AllReduceVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation) override;
    virtual int AllReduceVoidArray(const void* sendBuffer,
        void*                                  recvBuffer,
        int64_t                                length,
        int                                    type,
        Operation*                             operation) override;
    //@}

    //@{
    /**
     * Nonblocking test for a message.  Inputs are: source -- the source rank
     * or ANY_SOURCE; tag -- the tag value.  Outputs are:
     * flag -- True if a message matches; actualSource -- the rank
     * sending the message (useful if ANY_SOURCE is used) if flag is True
     * and actualSource isn't nullptr; size -- the length of the message in
     * bytes if flag is true (only set if size isn't nullptr). The return
     * value is 1 for success and 0 otherwise.
     */
    int Iprobe(int source, int tag, int* flag, int* actualSource);
    int Iprobe(int source, int tag, int* flag, int* actualSource, int* type, int* size);
    int Iprobe(int source, int tag, int* flag, int* actualSource, unsigned long* type, int* size);
    int Iprobe(int source, int tag, int* flag, int* actualSource, const char* type, int* size);
    int Iprobe(int source, int tag, int* flag, int* actualSource, float* type, int* size);
    int Iprobe(int source, int tag, int* flag, int* actualSource, double* type, int* size);
    //@}

    /**
     * Given the request objects of a set of non-blocking operations
     * (send and/or receive) this method blocks until all requests are complete.
     */
    int WaitAll(const int count, Request requests[]);

    /**
     * Blocks until *one* of the specified requests in the given request array
     * completes. Upon return, the index in the array of the completed request
     * object is returned through the argument list.
     */
    int WaitAny(const int count, Request requests[], int& idx) MACRO_SIZEHINT(requests, count);

    /**
     * Blocks until *one or more* of the specified requests in the given request
     * request array completes. Upon return, the list of handles that have
     * completed is stored in the completed int_array.
     */
    int WaitSome(const int count, Request requests[], int& NCompleted, int* completed)
        MACRO_SIZEHINT(requests, count);

    /**
     * Checks if the given communication request objects are complete. Upon
     * return, flag evaluates to true iff *all* of the communication request
     * objects are complete.
     */
    int TestAll(const int count, Request requests[], int& flag) MACRO_SIZEHINT(requests, count);

    /**
     * Check if at least *one* of the specified requests has completed.
     */
    int TestAny(const int count, Request requests[], int& idx, int& flag)
        MACRO_SIZEHINT(requests, count);

    /**
     * Checks the status of *all* the given request communication object handles.
     * Upon return, NCompleted holds the count of requests that have completed
     * and the indices of the completed requests, w.r.t. the requests array is
     * given the by the pre-allocated completed array.
     */
    int TestSome(const int count, Request requests[], int& NCompleted, int* completed)
        MACRO_SIZEHINT(requests, count);

    friend class mpi_controller;

    mpi_communicator_opaque_comm* GetMPIComm() { return this->MPIComm; }

    int InitializeExternal(mpi_communicator_opaque_comm* comm);

    static char* Allocate(size_t size);
    static void  Free(char* ptr);

    //@{
    /**
     * When set to 1, all MPI_Send calls are replaced by MPI_Ssend calls.
     * Default is 0.
     */
    MACRO_CORE_SET_CLAMP(UseSsend, int, 0, 1);
    MACRO_CORE_GET(UseSsend, int);
    MACRO_PARALLEL_SET_BOOLEAN(UseSsend, int);
    //@}

    /**
     * Copies all the attributes of source, deleting previously
     * stored data. The MPI parallel_communicator handle is also copied.
     * Normally, this should not be needed. It is used during
     * the construction of a new parallel_communicator for copying the
     * world parallel_communicator, keeping the same context.
     */
    void CopyFrom(mpi_communicator* source);

protected:
    mpi_communicator();
    ~mpi_communicator();

    // Obtain size and rank setting number_of_processes_ and LocalProcessId Should
    // not be called if the current parallel_communicator does not include this process
    int InitializeNumberOfProcesses();

    //@{
    /**
     * KeepHandle is normally off. This means that the MPI
     * parallel_communicator handle will be freed at the destruction
     * of the object. However, if the handle was copied from
     * another object (via CopyFrom() not Duplicate()), this
     * has to be turned on otherwise the handle will be freed
     * multiple times causing MPI failure. The alternative to
     * this is using reference counting but it is unnecessarily
     * complicated for this case.
     */
    MACRO_CORE_SET(KeepHandle, int);
    MACRO_PARALLEL_SET_BOOLEAN(KeepHandle, int);
    //@}

    static mpi_communicator* WorldCommunicator;

    void InitializeCopy(mpi_communicator* source);

    /**
     * Copies all the attributes of source, deleting previously
     * stored data EXCEPT the MPI parallel_communicator handle which is
     * duplicated with MPI_Comm_dup(). Therefore, although the
     * processes in the parallel_communicator remain the same, a new context
     * is created. This prevents the two parallel_communicators from
     * interfering with each other during message send/receives even
     * if the tags are the same.
     */
    void Duplicate(mpi_communicator* source);

    /**
     * Implementation for receive data.
     */
    virtual int ReceiveDataInternal(char*   data,
        int                                 length,
        int                                 sizeoftype,
        int                                 remoteProcessId,
        int                                 tag,
        mpi_communicator_receive_data_info* info,
        int                                 useCopy,
        int&                                senderId);

    mpi_communicator_opaque_comm* MPIComm;

    int Initialized;
    int KeepHandle;

    int        LastSenderId;
    int        UseSsend;
    static int CheckForMPIError(int err);

private:
    mpi_communicator(const mpi_communicator&) = delete;
    void operator=(const mpi_communicator&)   = delete;
};
}  // namespace parallel_communicator
#endif
