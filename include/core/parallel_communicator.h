// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_communicator
 * @brief   Used to send/receive messages in a multiprocess environment.
 *
 * This is an abstract class which contains functionality for sending
 * and receiving inter-process messages. It contains methods for marshaling
 * an object into a string (currently used by the MPI parallel_communicator but
 * not the shared memory parallel_communicator).
 *
 * @warning
 * Communication between systems with different id_types is not
 * supported. All machines have to have the same int64_t.
 *
 * @sa
 * mpi_communicator
 */

#ifndef parallel_communicator_h
#define parallel_communicator_h

#include <cstdint>
#include <vector>  // needed for std::vector

#include "parallel_macros.h"
#include "type_traits.h"

namespace parallel_communicator
{
// class char_array;
// class data_array;
// class data_object;
// class data_set;
// class id_typeArray;
// class image_data;
// class multi_block_data_set;
class parallel_multi_process_stream;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_communicator
{
public:
    MACRO_OBJECT_LIFETIME(parallel_communicator);

    //@{
    /**
     * Set the number of processes you will be using.  This defaults
     * to the maximum number available.  If you set this to a value
     * higher than the default, you will get an error.
     */
    virtual void SetNumberOfProcesses(int num);

    auto GetNumberOfProcesses() { return number_of_processes_; }
    //@}

    //@{
    /**
     * Tells you which process [0, NumProcess) you are in.
     */
    auto GetLocalProcessId() { return local_process_id_; };
    //@}

    enum Tags : std::uint8_t
    {
        BROADCAST_TAG = 10,
        GATHER_TAG    = 11,
        GATHERV_TAG   = 12,
        SCATTER_TAG   = 13,
        SCATTERV_TAG  = 14,
        REDUCE_TAG    = 15,
        BARRIER_TAG   = 16
    };

    enum StandardOperations : std::uint8_t
    {
        MAX_OP,
        MIN_OP,
        SUM_OP,
        PRODUCT_OP,
        LOGICAL_AND_OP,
        BITWISE_AND_OP,
        LOGICAL_OR_OP,
        BITWISE_OR_OP,
        LOGICAL_XOR_OP,
        BITWISE_XOR_OP
    };

    /**
     * A custom operation to use in a reduce command.  Subclass this object to
     * provide your own operations.
     */
    class Operation
    {
    public:
        /**
         * Subclasses must overload this method, which performs the actual
         * operations.  The methods should first do a reinterpret cast of the arrays
         * to the type suggested by \c datatype (which will be one of the scalar type
         * identifiers like SCALAR_INT, etc.).  Both arrays are considered top be
         * length entries.  The method should perform the operation A*B (where * is
         * a placeholder for whatever operation is actually performed) and store the
         * result in B.  The operation is assumed to be associative.  Commutativity
         * is specified by the Commutative method.
         */
        virtual void Function(const void* A, void* B, int64_t length, int datatype) = 0;

        /**
         * Subclasses override this method to specify whether their operation
         * is commutative.  It should return 1 if commutative or 0 if not.
         */
        virtual int Commutative() = 0;

        virtual ~Operation() = default;
    };

    /**
     * This method sends a data object to a destination.
     * Tag eliminates ambiguity
     * and is used to match sends to receives.
     */
    // int Send(data_object* data, int remoteHandle, int tag);

    /**
     * This method sends a data array to a destination.
     * Tag eliminates ambiguity
     * and is used to match sends to receives.
     */
    // int Send(data_array* data, int remoteHandle, int tag);

    /**
     * Subclasses have to supply this method to send various arrays of data.
     * The \c type arg is one of the scalar type constants recognized by the
     * MACRO_PARALLEL_TEMPLATE (SCALAR_FLOAT, SCALAR_INT, etc.).  \c length is measured
     * in number of values (as opposed to number of bytes).
     */
    virtual int SendVoidArray(
        const void* data, int64_t length, int type, int remoteHandle, int tag) = 0;

    //@{
    /**
     * Convenience methods for sending data arrays.
     */
    int Send(const int* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_INT, remoteHandle, tag);
    }
    int Send(const unsigned int* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_UNSIGNED_INT, remoteHandle, tag);
    }
    int Send(const short* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_SHORT, remoteHandle, tag);
    }
    int Send(const unsigned short* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_UNSIGNED_SHORT, remoteHandle, tag);
    }
    int Send(const long* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_LONG, remoteHandle, tag);
    }
    int Send(const unsigned long* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_UNSIGNED_LONG, remoteHandle, tag);
    }
    int Send(const unsigned char* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_UNSIGNED_CHAR, remoteHandle, tag);
    }
    int Send(const char* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_CHAR, remoteHandle, tag);
    }
    int Send(const signed char* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_SIGNED_CHAR, remoteHandle, tag);
    }
    int Send(const float* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_FLOAT, remoteHandle, tag);
    }
    int Send(const double* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_DOUBLE, remoteHandle, tag);
    }
    int Send(const long long* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_LONG_LONG, remoteHandle, tag);
    }
    int Send(const unsigned long long* data, int64_t length, int remoteHandle, int tag)
    {
        return this->SendVoidArray(data, length, SCALAR_UNSIGNED_LONG_LONG, remoteHandle, tag);
    }
    //@}

    int Send(const parallel_multi_process_stream& stream, int remoteId, int tag);

    /**
     * This method receives a data object from a corresponding send. It blocks
     * until the receive is finished.
     */
    // int Receive(data_object* data, int remoteHandle, int tag);

    /**
     * The caller does not have to know the data type before this call is made.
     * It returns the newly created object.
     */
    // data_object* ReceiveDataObject(int remoteHandle, int tag);

    /**
     * This method receives a data array from a corresponding send. It blocks
     * until the receive is finished.
     */
    // int Receive(data_array* data, int remoteHandle, int tag);

    /**
     * Subclasses have to supply this method to receive various arrays of data.
     * The \c type arg is one of the scalar type constants recognized by the
     * MACRO_PARALLEL_TEMPLATE (SCALAR_FLOAT, SCALAR_INT, etc.).  \c maxlength is measured
     * in number of values (as opposed to number of bytes) and is the maxmum
     * length of the data to receive.  If the maxlength is less than the length
     * of the message sent by the sender, an error will be flagged. Once a
     * message is received, use the GetCount() method to determine the actual
     * size of the data received.
     */
    virtual int ReceiveVoidArray(
        void* data, int64_t maxlength, int type, int remoteHandle, int tag) = 0;

    //@{
    /**
     * Convenience methods for receiving data arrays.
     */
    int Receive(int* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_INT, remoteHandle, tag);
    }
    int Receive(unsigned int* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_UNSIGNED_INT, remoteHandle, tag);
    }
    int Receive(short* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_SHORT, remoteHandle, tag);
    }
    int Receive(unsigned short* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_UNSIGNED_SHORT, remoteHandle, tag);
    }
    int Receive(long* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_LONG, remoteHandle, tag);
    }
    int Receive(unsigned long* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_UNSIGNED_LONG, remoteHandle, tag);
    }
    int Receive(unsigned char* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_UNSIGNED_CHAR, remoteHandle, tag);
    }
    int Receive(char* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_CHAR, remoteHandle, tag);
    }
    int Receive(signed char* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_SIGNED_CHAR, remoteHandle, tag);
    }
    int Receive(float* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_FLOAT, remoteHandle, tag);
    }
    int Receive(double* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_DOUBLE, remoteHandle, tag);
    }
    int Receive(long long* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(data, maxlength, SCALAR_LONG_LONG, remoteHandle, tag);
    }
    int Receive(unsigned long long* data, int64_t maxlength, int remoteHandle, int tag)
    {
        return this->ReceiveVoidArray(
            data, maxlength, SCALAR_UNSIGNED_LONG_LONG, remoteHandle, tag);
    }
    //@}

    int Receive(parallel_multi_process_stream& stream, int remoteId, int tag);

    //@{
    /**
     * Returns the number of words received by the most recent Receive().
     * Note that this is not the number of bytes received, but the number of items
     * of the data-type received by the most recent Receive() eg. if
     * Receive(int*,..) was used, then this returns the number of ints received;
     * if Receive(double*,..) was used, then this returns the number of doubles
     * received etc. The return value is valid only after a successful Receive().
     */
    auto GetCount() { return count_; }
    //@}

    //---------------------- Collective Operations ----------------------

    /**
     * Will block the processes until all other processes reach the Barrier
     * function.
     */
    virtual void Barrier();

    //@{
    /**
     * Broadcast sends the array in the process with id \c srcProcessId to all of
     * the other processes.  All processes must call these method with the same
     * arguments in order for it to complete.
     */
    int Broadcast(int* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_INT, srcProcessId);
    }
    int Broadcast(unsigned int* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_UNSIGNED_INT, srcProcessId);
    }
    int Broadcast(short* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_SHORT, srcProcessId);
    }
    int Broadcast(unsigned short* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_UNSIGNED_SHORT, srcProcessId);
    }
    int Broadcast(long* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_LONG, srcProcessId);
    }
    int Broadcast(unsigned long* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_UNSIGNED_LONG, srcProcessId);
    }
    int Broadcast(unsigned char* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_UNSIGNED_CHAR, srcProcessId);
    }
    int Broadcast(char* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_CHAR, srcProcessId);
    }
    int Broadcast(signed char* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_SIGNED_CHAR, srcProcessId);
    }
    int Broadcast(float* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_FLOAT, srcProcessId);
    }
    int Broadcast(double* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_DOUBLE, srcProcessId);
    }
    int Broadcast(long long* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_LONG_LONG, srcProcessId);
    }
    int Broadcast(unsigned long long* data, int64_t length, int srcProcessId)
    {
        return this->BroadcastVoidArray(data, length, SCALAR_UNSIGNED_LONG_LONG, srcProcessId);
    }
    // int Broadcast(data_object* data, int srcProcessId);
    // int Broadcast(data_array* data, int srcProcessId);
    //@}

    int Broadcast(parallel_multi_process_stream& stream, int srcProcessId);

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
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT, destProcessId);
    }
    int Gather(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, destProcessId);
    }
    int Gather(const short* sendBuffer, short* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_SHORT, destProcessId);
    }
    int Gather(const unsigned short* sendBuffer,
        unsigned short*              recvBuffer,
        int64_t                      length,
        int                          destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, destProcessId);
    }
    int Gather(const long* sendBuffer, long* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_LONG, destProcessId);
    }
    int Gather(const unsigned long* sendBuffer,
        unsigned long*              recvBuffer,
        int64_t                     length,
        int                         destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, destProcessId);
    }
    int Gather(const unsigned char* sendBuffer,
        unsigned char*              recvBuffer,
        int64_t                     length,
        int                         destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, destProcessId);
    }
    int Gather(const char* sendBuffer, char* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_CHAR, destProcessId);
    }
    int Gather(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, destProcessId);
    }
    int Gather(const float* sendBuffer, float* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_FLOAT, destProcessId);
    }
    int Gather(const double* sendBuffer, double* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_DOUBLE, destProcessId);
    }
    int Gather(
        const long long* sendBuffer, long long* recvBuffer, int64_t length, int destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, destProcessId);
    }
    int Gather(const unsigned long long* sendBuffer,
        unsigned long long*              recvBuffer,
        int64_t                          length,
        int                              destProcessId)
    {
        return this->GatherVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, destProcessId);
    }
    // int Gather(data_array* sendBuffer, data_array* recvBuffer, int destProcessId);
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
    // int Gather(
    //  data_object*                                  sendBuffer,
    // std::vector<smart_ptr<data_object> >& recvBuffer,
    // int                                               destProcessId);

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
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_INT, destProcessId);
    }
    int GatherV(const unsigned int* sendBuffer,
        unsigned int*               recvBuffer,
        int64_t                     sendLength,
        int64_t*                    recvLengths,
        int64_t*                    offsets,
        int                         destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_UNSIGNED_INT,
            destProcessId);
    }
    int GatherV(const short* sendBuffer,
        short*               recvBuffer,
        int64_t              sendLength,
        int64_t*             recvLengths,
        int64_t*             offsets,
        int                  destProcessId)
    {
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_SHORT, destProcessId);
    }
    int GatherV(const unsigned short* sendBuffer,
        unsigned short*               recvBuffer,
        int64_t                       sendLength,
        int64_t*                      recvLengths,
        int64_t*                      offsets,
        int                           destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_UNSIGNED_SHORT,
            destProcessId);
    }
    int GatherV(const long* sendBuffer,
        long*               recvBuffer,
        int64_t             sendLength,
        int64_t*            recvLengths,
        int64_t*            offsets,
        int                 destProcessId)
    {
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_LONG, destProcessId);
    }
    int GatherV(const unsigned long* sendBuffer,
        unsigned long*               recvBuffer,
        int64_t                      sendLength,
        int64_t*                     recvLengths,
        int64_t*                     offsets,
        int                          destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_UNSIGNED_LONG,
            destProcessId);
    }
    int GatherV(const unsigned char* sendBuffer,
        unsigned char*               recvBuffer,
        int64_t                      sendLength,
        int64_t*                     recvLengths,
        int64_t*                     offsets,
        int                          destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_UNSIGNED_CHAR,
            destProcessId);
    }
    int GatherV(const char* sendBuffer,
        char*               recvBuffer,
        int64_t             sendLength,
        int64_t*            recvLengths,
        int64_t*            offsets,
        int                 destProcessId)
    {
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_CHAR, destProcessId);
    }
    int GatherV(const signed char* sendBuffer,
        signed char*               recvBuffer,
        int64_t                    sendLength,
        int64_t*                   recvLengths,
        int64_t*                   offsets,
        int                        destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_SIGNED_CHAR,
            destProcessId);
    }
    int GatherV(const float* sendBuffer,
        float*               recvBuffer,
        int64_t              sendLength,
        int64_t*             recvLengths,
        int64_t*             offsets,
        int                  destProcessId)
    {
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_FLOAT, destProcessId);
    }
    int GatherV(const double* sendBuffer,
        double*               recvBuffer,
        int64_t               sendLength,
        int64_t*              recvLengths,
        int64_t*              offsets,
        int                   destProcessId)
    {
        return this->GatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_DOUBLE, destProcessId);
    }
    int GatherV(const long long* sendBuffer,
        long long*               recvBuffer,
        int64_t                  sendLength,
        int64_t*                 recvLengths,
        int64_t*                 offsets,
        int                      destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_LONG_LONG,
            destProcessId);
    }
    int GatherV(const unsigned long long* sendBuffer,
        unsigned long long*               recvBuffer,
        int64_t                           sendLength,
        int64_t*                          recvLengths,
        int64_t*                          offsets,
        int                               destProcessId)
    {
        return this->GatherVVoidArray(sendBuffer,
            recvBuffer,
            sendLength,
            recvLengths,
            offsets,
            SCALAR_UNSIGNED_LONG_LONG,
            destProcessId);
    }
    //@}
    //@{
    /**
     * For the first GatherV variant, \c recvLengths and \c offsets known on
     * \c destProcessId and are passed in as parameters
     * For the second GatherV variant, \c recvLengths and \c offsets are not known
     * on \c destProcessId.  The \c recvLengths is set using a gather operation
     * and \c offsets is computed from \c recvLengths. recvLengths has
     * \c number_of_processes_ elements and \offsets has number_of_processes_ + 1 elements.
     * The third variant is the same as the second variant but it does not expose
     * \c recvLength and \c offsets
     */

    /*int GatherV(
       data_array* sendBuffer,
       data_array* recvBuffer,
       int64_t*        recvLengths,
       int64_t*        offsets,
       int             destProcessId);
   int GatherV(
       data_array*   sendBuffer,
       data_array*   recvBuffer,
       id_typeArray* recvLengths,
       id_typeArray* offsets,
       int               destProcessId);
   int GatherV(data_array* sendBuffer, data_array* recvBuffer, int destProcessId);*/

    //@}
    /**
     * Collects data objects in the process with id \c
     * destProcessId.  Each process (including the destination) marshals
     * and then sends the data object to the destination process.  The
     * destination process unmarshals and then stores the data objects
     * in rank order. The \c recvData (on the destination process) must
     * be of length numProcesses.
     */
    // int GatherV(data_object* sendData, smart_ptr<data_object>* recvData, int
    // destProcessId);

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
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT, srcProcessId);
    }
    int Scatter(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, srcProcessId);
    }
    int Scatter(const short* sendBuffer, short* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_SHORT, srcProcessId);
    }
    int Scatter(const unsigned short* sendBuffer,
        unsigned short*               recvBuffer,
        int64_t                       length,
        int                           srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, srcProcessId);
    }
    int Scatter(const long* sendBuffer, long* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT, srcProcessId);
    }
    int Scatter(const unsigned long* sendBuffer,
        unsigned long*               recvBuffer,
        int64_t                      length,
        int                          srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, srcProcessId);
    }
    int Scatter(const unsigned char* sendBuffer,
        unsigned char*               recvBuffer,
        int64_t                      length,
        int                          srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, srcProcessId);
    }
    int Scatter(const char* sendBuffer, char* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_CHAR, srcProcessId);
    }
    int Scatter(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, srcProcessId);
    }
    int Scatter(const float* sendBuffer, float* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_FLOAT, srcProcessId);
    }
    int Scatter(const double* sendBuffer, double* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(sendBuffer, recvBuffer, length, SCALAR_DOUBLE, srcProcessId);
    }
    int Scatter(
        const long long* sendBuffer, long long* recvBuffer, int64_t length, int srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, srcProcessId);
    }
    int Scatter(const unsigned long long* sendBuffer,
        unsigned long long*               recvBuffer,
        int64_t                           length,
        int                               srcProcessId)
    {
        return this->ScatterVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, srcProcessId);
    }
    // int Scatter(data_array* sendBuffer, data_array* recvBuffer, int srcProcessId);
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
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_INT, srcProcessId);
    }
    int ScatterV(const unsigned int* sendBuffer,
        unsigned int*                recvBuffer,
        int64_t*                     sendLengths,
        int64_t*                     offsets,
        int64_t                      recvLength,
        int                          srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_UNSIGNED_INT,
            srcProcessId);
    }
    int ScatterV(const short* sendBuffer,
        short*                recvBuffer,
        int64_t*              sendLengths,
        int64_t*              offsets,
        int64_t               recvLength,
        int                   srcProcessId)
    {
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_SHORT, srcProcessId);
    }
    int ScatterV(const unsigned short* sendBuffer,
        unsigned short*                recvBuffer,
        int64_t*                       sendLengths,
        int64_t*                       offsets,
        int64_t                        recvLength,
        int                            srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_UNSIGNED_SHORT,
            srcProcessId);
    }
    int ScatterV(const long* sendBuffer,
        long*                recvBuffer,
        int64_t*             sendLengths,
        int64_t*             offsets,
        int64_t              recvLength,
        int                  srcProcessId)
    {
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_LONG, srcProcessId);
    }
    int ScatterV(const unsigned long* sendBuffer,
        unsigned long*                recvBuffer,
        int64_t*                      sendLengths,
        int64_t*                      offsets,
        int64_t                       recvLength,
        int                           srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_UNSIGNED_LONG,
            srcProcessId);
    }
    int ScatterV(const unsigned char* sendBuffer,
        unsigned char*                recvBuffer,
        int64_t*                      sendLengths,
        int64_t*                      offsets,
        int64_t                       recvLength,
        int                           srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_UNSIGNED_CHAR,
            srcProcessId);
    }
    int ScatterV(const char* sendBuffer,
        char*                recvBuffer,
        int64_t*             sendLengths,
        int64_t*             offsets,
        int64_t              recvLength,
        int                  srcProcessId)
    {
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_CHAR, srcProcessId);
    }
    int ScatterV(const signed char* sendBuffer,
        signed char*                recvBuffer,
        int64_t*                    sendLengths,
        int64_t*                    offsets,
        int64_t                     recvLength,
        int                         srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_SIGNED_CHAR,
            srcProcessId);
    }
    int ScatterV(const float* sendBuffer,
        float*                recvBuffer,
        int64_t*              sendLengths,
        int64_t*              offsets,
        int64_t               recvLength,
        int                   srcProcessId)
    {
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_FLOAT, srcProcessId);
    }
    int ScatterV(const double* sendBuffer,
        double*                recvBuffer,
        int64_t*               sendLengths,
        int64_t*               offsets,
        int64_t                recvLength,
        int                    srcProcessId)
    {
        return this->ScatterVVoidArray(
            sendBuffer, recvBuffer, sendLengths, offsets, recvLength, SCALAR_DOUBLE, srcProcessId);
    }
    int ScatterV(const long long* sendBuffer,
        long long*                recvBuffer,
        int64_t*                  sendLengths,
        int64_t*                  offsets,
        int64_t                   recvLength,
        int                       srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_LONG_LONG,
            srcProcessId);
    }
    int ScatterV(const unsigned long long* sendBuffer,
        unsigned long long*                recvBuffer,
        int64_t*                           sendLengths,
        int64_t*                           offsets,
        int64_t                            recvLength,
        int                                srcProcessId)
    {
        return this->ScatterVVoidArray(sendBuffer,
            recvBuffer,
            sendLengths,
            offsets,
            recvLength,
            SCALAR_UNSIGNED_LONG_LONG,
            srcProcessId);
    }
    //@}

    //@{
    /**
     * Same as gather except that the result ends up on all processes.
     */
    int AllGather(const int* sendBuffer, int* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT);
    }
    int AllGather(const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT);
    }
    int AllGather(const short* sendBuffer, short* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_SHORT);
    }
    int AllGather(const unsigned short* sendBuffer, unsigned short* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT);
    }
    int AllGather(const long* sendBuffer, long* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_LONG);
    }
    int AllGather(const unsigned long* sendBuffer, unsigned long* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG);
    }
    int AllGather(const unsigned char* sendBuffer, unsigned char* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR);
    }
    int AllGather(const char* sendBuffer, char* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_CHAR);
    }
    int AllGather(const signed char* sendBuffer, signed char* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR);
    }
    int AllGather(const float* sendBuffer, float* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_FLOAT);
    }
    int AllGather(const double* sendBuffer, double* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_DOUBLE);
    }
    int AllGather(const long long* sendBuffer, long long* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_LONG_LONG);
    }
    int AllGather(
        const unsigned long long* sendBuffer, unsigned long long* recvBuffer, int64_t length)
    {
        return this->AllGatherVoidArray(sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG);
    }
    // int AllGather(data_array* sendBuffer, data_array* recvBuffer);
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
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_INT);
    }
    int AllGatherV(const unsigned int* sendBuffer,
        unsigned int*                  recvBuffer,
        int64_t                        sendLength,
        int64_t*                       recvLengths,
        int64_t*                       offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_INT);
    }
    int AllGatherV(const short* sendBuffer,
        short*                  recvBuffer,
        int64_t                 sendLength,
        int64_t*                recvLengths,
        int64_t*                offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_SHORT);
    }
    int AllGatherV(const unsigned short* sendBuffer,
        unsigned short*                  recvBuffer,
        int64_t                          sendLength,
        int64_t*                         recvLengths,
        int64_t*                         offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_SHORT);
    }
    int AllGatherV(const long* sendBuffer,
        long*                  recvBuffer,
        int64_t                sendLength,
        int64_t*               recvLengths,
        int64_t*               offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_LONG);
    }
    int AllGatherV(const unsigned long* sendBuffer,
        unsigned long*                  recvBuffer,
        int64_t                         sendLength,
        int64_t*                        recvLengths,
        int64_t*                        offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_LONG);
    }
    int AllGatherV(const unsigned char* sendBuffer,
        unsigned char*                  recvBuffer,
        int64_t                         sendLength,
        int64_t*                        recvLengths,
        int64_t*                        offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_CHAR);
    }
    int AllGatherV(const char* sendBuffer,
        char*                  recvBuffer,
        int64_t                sendLength,
        int64_t*               recvLengths,
        int64_t*               offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_CHAR);
    }
    int AllGatherV(const signed char* sendBuffer,
        signed char*                  recvBuffer,
        int64_t                       sendLength,
        int64_t*                      recvLengths,
        int64_t*                      offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_CHAR);
    }
    int AllGatherV(const float* sendBuffer,
        float*                  recvBuffer,
        int64_t                 sendLength,
        int64_t*                recvLengths,
        int64_t*                offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_FLOAT);
    }
    int AllGatherV(const double* sendBuffer,
        double*                  recvBuffer,
        int64_t                  sendLength,
        int64_t*                 recvLengths,
        int64_t*                 offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_DOUBLE);
    }
    int AllGatherV(const long long* sendBuffer,
        long long*                  recvBuffer,
        int64_t                     sendLength,
        int64_t*                    recvLengths,
        int64_t*                    offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_LONG_LONG);
    }
    int AllGatherV(const unsigned long long* sendBuffer,
        unsigned long long*                  recvBuffer,
        int64_t                              sendLength,
        int64_t*                             recvLengths,
        int64_t*                             offsets)
    {
        return this->AllGatherVVoidArray(
            sendBuffer, recvBuffer, sendLength, recvLengths, offsets, SCALAR_UNSIGNED_LONG_LONG);
    }
    /*int AllGatherV(
        data_array* sendBuffer,
        data_array* recvBuffer,
        int64_t*        recvLengths,
        int64_t*        offsets);
    int AllGatherV(data_array* sendBuffer, data_array* recvBuffer);*/
    //@}

    //@{
    /**
     * Reduce an array to the given destination process.  This version of Reduce
     * takes an identifier defined in the
     * parallel_communicator::StandardOperations enum to define the operation.
     */
    int Reduce(
        const int* sendBuffer, int* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_INT, operation, destProcessId);
    }
    int Reduce(const unsigned int* sendBuffer,
        unsigned int*              recvBuffer,
        int64_t                    length,
        int                        operation,
        int                        destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, operation, destProcessId);
    }
    int Reduce(const short* sendBuffer,
        short*              recvBuffer,
        int64_t             length,
        int                 operation,
        int                 destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SHORT, operation, destProcessId);
    }
    int Reduce(const unsigned short* sendBuffer,
        unsigned short*              recvBuffer,
        int64_t                      length,
        int                          operation,
        int                          destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, operation, destProcessId);
    }
    int Reduce(
        const long* sendBuffer, long* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned long* sendBuffer,
        unsigned long*              recvBuffer,
        int64_t                     length,
        int                         operation,
        int                         destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned char* sendBuffer,
        unsigned char*              recvBuffer,
        int64_t                     length,
        int                         operation,
        int                         destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, operation, destProcessId);
    }
    int Reduce(
        const char* sendBuffer, char* recvBuffer, int64_t length, int operation, int destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_CHAR, operation, destProcessId);
    }
    int Reduce(const signed char* sendBuffer,
        signed char*              recvBuffer,
        int64_t                   length,
        int                       operation,
        int                       destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, operation, destProcessId);
    }
    int Reduce(const float* sendBuffer,
        float*              recvBuffer,
        int64_t             length,
        int                 operation,
        int                 destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_FLOAT, operation, destProcessId);
    }
    int Reduce(const double* sendBuffer,
        double*              recvBuffer,
        int64_t              length,
        int                  operation,
        int                  destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_DOUBLE, operation, destProcessId);
    }
    int Reduce(const long long* sendBuffer,
        long long*              recvBuffer,
        int64_t                 length,
        int                     operation,
        int                     destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned long long* sendBuffer,
        unsigned long long*              recvBuffer,
        int64_t                          length,
        int                              operation,
        int                              destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, operation, destProcessId);
    }
    // int Reduce(data_array* sendBuffer, data_array* recvBuffer, int operation, int
    // destProcessId);
    //@}

    //@{
    /**
     * Reduce an array to the given destination process.  This version of Reduce
     * takes a custom operation as a subclass of parallel_communicator::Operation.
     */
    int Reduce(const int* sendBuffer,
        int*              recvBuffer,
        int64_t           length,
        Operation*        operation,
        int               destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_INT, operation, destProcessId);
    }
    int Reduce(const unsigned int* sendBuffer,
        unsigned int*              recvBuffer,
        int64_t                    length,
        Operation*                 operation,
        int                        destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, operation, destProcessId);
    }
    int Reduce(const short* sendBuffer,
        short*              recvBuffer,
        int64_t             length,
        Operation*          operation,
        int                 destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SHORT, operation, destProcessId);
    }
    int Reduce(const unsigned short* sendBuffer,
        unsigned short*              recvBuffer,
        int64_t                      length,
        Operation*                   operation,
        int                          destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, operation, destProcessId);
    }
    int Reduce(const long* sendBuffer,
        long*              recvBuffer,
        int64_t            length,
        Operation*         operation,
        int                destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned long* sendBuffer,
        unsigned long*              recvBuffer,
        int64_t                     length,
        Operation*                  operation,
        int                         destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned char* sendBuffer,
        unsigned char*              recvBuffer,
        int64_t                     length,
        Operation*                  operation,
        int                         destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, operation, destProcessId);
    }
    int Reduce(const char* sendBuffer,
        char*              recvBuffer,
        int64_t            length,
        Operation*         operation,
        int                destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_CHAR, operation, destProcessId);
    }
    int Reduce(const signed char* sendBuffer,
        signed char*              recvBuffer,
        int64_t                   length,
        Operation*                operation,
        int                       destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, operation, destProcessId);
    }
    int Reduce(const float* sendBuffer,
        float*              recvBuffer,
        int64_t             length,
        Operation*          operation,
        int                 destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_FLOAT, operation, destProcessId);
    }
    int Reduce(const double* sendBuffer,
        double*              recvBuffer,
        int64_t              length,
        Operation*           operation,
        int                  destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_DOUBLE, operation, destProcessId);
    }
    int Reduce(const long long* sendBuffer,
        long long*              recvBuffer,
        int64_t                 length,
        Operation*              operation,
        int                     destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, operation, destProcessId);
    }
    int Reduce(const unsigned long long* sendBuffer,
        unsigned long long*              recvBuffer,
        int64_t                          length,
        Operation*                       operation,
        int                              destProcessId)
    {
        return this->ReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, operation, destProcessId);
    }
    /* int Reduce(
         data_array* sendBuffer,
         data_array* recvBuffer,
         Operation*      operation,
         int             destProcessId);*/
    //@}

    //@{
    /**
     * Same as Reduce except that the result is placed in all of the processes.
     */
    int AllReduce(const int* sendBuffer, int* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT, operation);
    }
    int AllReduce(
        const unsigned int* sendBuffer, unsigned int* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, operation);
    }
    int AllReduce(const short* sendBuffer, short* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_SHORT, operation);
    }
    int AllReduce(
        const unsigned short* sendBuffer, unsigned short* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, operation);
    }
    int AllReduce(const long* sendBuffer, long* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_LONG, operation);
    }
    int AllReduce(
        const unsigned long* sendBuffer, unsigned long* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, operation);
    }
    int AllReduce(
        const unsigned char* sendBuffer, unsigned char* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, operation);
    }
    int AllReduce(const char* sendBuffer, char* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_CHAR, operation);
    }
    int AllReduce(
        const signed char* sendBuffer, signed char* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, operation);
    }
    int AllReduce(const float* sendBuffer, float* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_FLOAT, operation);
    }
    int AllReduce(const double* sendBuffer, double* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_DOUBLE, operation);
    }
    int AllReduce(const long long* sendBuffer, long long* recvBuffer, int64_t length, int operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, operation);
    }
    int AllReduce(const unsigned long long* sendBuffer,
        unsigned long long*                 recvBuffer,
        int64_t                             length,
        int                                 operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, operation);
    }
    // int AllReduce(data_array* sendBuffer, data_array* recvBuffer, int operation);
    int AllReduce(const int* sendBuffer, int* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_INT, operation);
    }
    int AllReduce(const unsigned int* sendBuffer,
        unsigned int*                 recvBuffer,
        int64_t                       length,
        Operation*                    operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_INT, operation);
    }
    int AllReduce(const short* sendBuffer, short* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_SHORT, operation);
    }
    int AllReduce(const unsigned short* sendBuffer,
        unsigned short*                 recvBuffer,
        int64_t                         length,
        Operation*                      operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_SHORT, operation);
    }
    int AllReduce(const long* sendBuffer, long* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_LONG, operation);
    }
    int AllReduce(const unsigned long* sendBuffer,
        unsigned long*                 recvBuffer,
        int64_t                        length,
        Operation*                     operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG, operation);
    }
    int AllReduce(const unsigned char* sendBuffer,
        unsigned char*                 recvBuffer,
        int64_t                        length,
        Operation*                     operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_CHAR, operation);
    }
    int AllReduce(const char* sendBuffer, char* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_CHAR, operation);
    }
    int AllReduce(const signed char* sendBuffer,
        signed char*                 recvBuffer,
        int64_t                      length,
        Operation*                   operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_SIGNED_CHAR, operation);
    }
    int AllReduce(const float* sendBuffer, float* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_FLOAT, operation);
    }
    int AllReduce(
        const double* sendBuffer, double* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(sendBuffer, recvBuffer, length, SCALAR_DOUBLE, operation);
    }
    int AllReduce(
        const long long* sendBuffer, long long* recvBuffer, int64_t length, Operation* operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_LONG_LONG, operation);
    }
    int AllReduce(const unsigned long long* sendBuffer,
        unsigned long long*                 recvBuffer,
        int64_t                             length,
        Operation*                          operation)
    {
        return this->AllReduceVoidArray(
            sendBuffer, recvBuffer, length, SCALAR_UNSIGNED_LONG_LONG, operation);
    }
    // int AllReduce(data_array* sendBuffer, data_array* recvBuffer, Operation* operation);
    //@}

    //@{
    /**
     * Subclasses should reimplement these if they have a more efficient
     * implementation.
     */
    virtual int BroadcastVoidArray(void* data, int64_t length, int type, int srcProcessId);
    virtual int GatherVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, int destProcessId);
    virtual int GatherVVoidArray(const void* sendBuffer,
        void*                                recvBuffer,
        int64_t                              sendLength,
        int64_t*                             recvLengths,
        int64_t*                             offsets,
        int                                  type,
        int                                  destProcessId);
    virtual int ScatterVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, int srcProcessId);
    virtual int ScatterVVoidArray(const void* sendBuffer,
        void*                                 recvBuffer,
        int64_t*                              sendLengths,
        int64_t*                              offsets,
        int64_t                               recvLength,
        int                                   type,
        int                                   srcProcessId);
    virtual int AllGatherVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type);
    virtual int AllGatherVVoidArray(const void* sendBuffer,
        void*                                   recvBuffer,
        int64_t                                 sendLength,
        int64_t*                                recvLengths,
        int64_t*                                offsets,
        int                                     type);
    virtual int ReduceVoidArray(const void* sendBuffer,
        void*                               recvBuffer,
        int64_t                             length,
        int                                 type,
        int                                 operation,
        int                                 destProcessId);
    virtual int ReduceVoidArray(const void* sendBuffer,
        void*                               recvBuffer,
        int64_t                             length,
        int                                 type,
        Operation*                          operation,
        int                                 destProcessId);
    virtual int AllReduceVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation);
    virtual int AllReduceVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, Operation* operation);
    //@}

    static void SetUseCopy(int useCopy);

    //@{
    /**
     * Convert a data object into a string that can be transmitted and vice versa.
     * Returns 1 for success and 0 for failure.
     * WARNING: This will only work for types that have a data_writer class.
     */
    // static int MarshalDataObject(data_object* object, char_array* buffer);
    // static int UnMarshalDataObject(char_array* buffer, data_object* object);
    //@}

    /**
     * Same as UnMarshalDataObject(char_array*, data_object*) except that this
     * method doesn't need to know the type of the data object a priori. It can
     * deduce that from the contents of the \c buffer. May return nullptr data object
     * if \c buffer is nullptr or empty.
     */
    // static smart_ptr<data_object> UnMarshalDataObject(char_array* buffer);

protected:
    parallel_communicator();
    virtual ~parallel_communicator() = default;

    // int WriteDataArray(data_array* object);
    // int ReadDataArray(data_array* object);

    // Internal methods called by Send/Receive(data_object *... ) above.
    // int SendElementalDataObject(data_object* data, int remoteHandle, int tag);
    //@{
    /**
     * GatherV collects arrays in the process with id \c destProcessId.
     * Each process (including the destination) sends its sendArray to
     * the destination process.  The destination process receives the
     * arrays and stores them in rank order in recvArrays.  The \c recvArrays is an
     * array containing  \c number_of_processes_ elements. The \c recvArray allocates
     * and manages memory for \c recvArrays.
     */
    /*int GatherV(
        data_array*                    sendArray,
        data_array*                    recvArray,
        smart_ptr<data_array>* recvArrays,
        int                                destProcessId);

    int GatherVElementalDataObject(
        data_object*                    sendData,
        smart_ptr<data_object>* receiveData,
        int                                 destProcessId);*/
    //@}

    // int ReceiveDataObject(data_object* data, int remoteHandle, int tag, int type = -1);
    // int ReceiveElementalDataObject(data_object* data, int remoteHandle, int tag);
    // int ReceiveMultiBlockDataSet(multi_block_data_set* data, int remoteHandle, int tag);

    int        max_number_of_processes_;
    int        number_of_processes_;
    int        local_process_id_;
    static int use_copy_;
    int64_t    count_;

private:
    parallel_communicator(const parallel_communicator&) = delete;
    void operator=(const parallel_communicator&)        = delete;
};
}  // namespace parallel_communicator
#endif  // parallel_communicator_h
