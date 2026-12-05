
#include "parallel_communicator.h"

#include "bounding_box.h"
#include "type_traits.h"
#include "parallel_multi_process_controller.h"
#include "parallel_multi_process_stream.h"

#include <algorithm>
#include <vector>

namespace parallel_communicator
{
//=============================================================================
// Functions and classes that perform the default reduction operations.
#define STANDARD_OPERATION_DEFINITION(name, op)                                        \
    template <class T>                                                                 \
    void parallel_communicator##name##Func(const T* A, T* B, int64_t length)           \
    {                                                                                  \
        for (int64_t i = 0; i < length; i++)                                           \
            B[i] = (op);                                                               \
    }                                                                                  \
    class parallel_communicator##name##Class : public parallel_communicator::Operation \
    {                                                                                  \
    public:                                                                            \
        void Function(const void* A, void* B, int64_t length, int datatype) override   \
        {                                                                              \
            switch (datatype)                                                          \
            {                                                                          \
                MACRO_PARALLEL_TEMPLATE(parallel_communicator##name##Func(             \
                    reinterpret_cast<const scalar_tag*>(A),                             \
                    reinterpret_cast<scalar_tag*>(B),                                   \
                    length));                                                          \
            }                                                                          \
        }                                                                              \
        int Commutative() override                                                     \
        {                                                                              \
            return 1;                                                                  \
        }                                                                              \
    };

#define STANDARD_OPERATION_FLOAT_OVERRIDE(name)                                    \
    static void parallel_communicator##name##Func(const double*, double*, int64_t) \
    {                                                                              \
        MACRO_LOG_WARNING(#name << " not supported for floating point numbers");  \
    }                                                                              \
    static void parallel_communicator##name##Func(const float*, float*, int64_t)   \
    {                                                                              \
        MACRO_LOG_WARNING(#name << " not supported for floating point numbers");  \
    }

STANDARD_OPERATION_DEFINITION(Max, (A[i] < B[i] ? B[i] : A[i]));
STANDARD_OPERATION_DEFINITION(Min, (A[i] < B[i] ? A[i] : B[i]));
STANDARD_OPERATION_DEFINITION(Sum, A[i] + B[i]);
STANDARD_OPERATION_DEFINITION(Product, A[i] * B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalAnd);
STANDARD_OPERATION_DEFINITION(LogicalAnd, A[i] && B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseAnd);
STANDARD_OPERATION_DEFINITION(BitwiseAnd, A[i] & B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalOr);
STANDARD_OPERATION_DEFINITION(LogicalOr, A[i] || B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseOr);
STANDARD_OPERATION_DEFINITION(BitwiseOr, A[i] | B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalXor);
STANDARD_OPERATION_DEFINITION(LogicalXor, (!A[i] && B[i]) || (A[i] && !B[i]));
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseXor);
STANDARD_OPERATION_DEFINITION(BitwiseXor, A[i] ^ B[i]);

//=============================================================================
parallel_communicator::parallel_communicator()
{
    local_process_id_        = 0;
    number_of_processes_     = 1;
    max_number_of_processes_ = std::numeric_limits<int>::max();
    count_                   = 0;
}

//----------------------------------------------------------------------------
int  parallel_communicator::use_copy_ = 0;
void parallel_communicator::SetUseCopy(int useCopy)
{
    parallel_communicator::use_copy_ = useCopy;
}

//----------------------------------------------------------------------------
void parallel_communicator::SetNumberOfProcesses(int num)
{
    if (num == this->number_of_processes_)
    {
        return;
    }

    if (num < 1 || num > this->max_number_of_processes_)
    {
        MACRO_THROW(
            num << " is an invalid number of processes try a number from 1 to "
                << this->number_of_processes_);
        return;
    }

    this->number_of_processes_ = num;
    this->Modified();
}

//----------------------------------------------------------------------------
// Need to add better error checking
// The processors are views as a heap tree. The root is the processor of
// id 0.
//-----------------------------------------------------------------------------
int parallel_communicator::GetParentProcessor(int proc)
{
    int result;
    if (proc % 2 == 1)
    {
        result = proc >> 1;  // /2
    }
    else
    {
        result = (proc - 1) >> 1;  // /2
    }
    return result;
}

int parallel_communicator::GetLeftChildProcessor(int proc)
{
    return (proc << 1) + 1;  // *2+1
}

int parallel_communicator::ComputeGlobalBounds(
    int           processNumber,
    int           numProcessors,
    bounding_box* bounds,
    int*          rhb,
    int*          lhb,
    int           hasBoundsTag,
    int           localBoundsTag,
    int           globalBoundsTag)
{
    int parent        = 0;
    int leftHasBounds = 0, rightHasBounds = 0;
    int left  = this->GetLeftChildProcessor(processNumber);
    int right = left + 1;
    if (processNumber > 0)  // not root (nothing to do if root)
    {
        parent = this->GetParentProcessor(processNumber);
    }

    double otherBounds[6];
    if (left < numProcessors)
    {
        this->Receive(&leftHasBounds, 1, left, hasBoundsTag);
        if (lhb)
        {
            *lhb = leftHasBounds;
        }

        if (leftHasBounds)
        {
            this->Receive(otherBounds, 6, left, localBoundsTag);
            bounds->AddBounds(otherBounds);
        }
    }
    if (right < numProcessors)
    {
        // Grab the bounds from right child
        this->Receive(&rightHasBounds, 1, right, hasBoundsTag);

        if (rhb)
        {
            *rhb = rightHasBounds;
        }

        if (rightHasBounds)
        {
            this->Receive(otherBounds, 6, right, localBoundsTag);
            bounds->AddBounds(otherBounds);
        }
    }

    // If there are bounds to send do so
    int    boundsHaveBeenSet = bounds->IsValid();
    double b[6];
    // Send local to parent, Receive global from the parent.
    if (processNumber > 0)  // not root (nothing to do if root)
    {
        this->Send(&boundsHaveBeenSet, 1, parent, hasBoundsTag);
        if (boundsHaveBeenSet)
        {
            // Copy the bounds to an array so we can send them

            bounds->GetBounds(b);
            this->Send(b, 6, parent, localBoundsTag);

            this->Receive(b, 6, parent, globalBoundsTag);
            bounds->AddBounds(b);
        }
    }

    if (!boundsHaveBeenSet)  // empty, no bounds, nothing to do
    {
        return 1;
    }

    // Send it to children.
    bounds->GetBounds(b);
    if (left < numProcessors)
    {
        if (leftHasBounds)
        {
            this->Send(b, 6, left, globalBoundsTag);
        }
        if (right < numProcessors)
        {
            if (rightHasBounds)
            {
                this->Send(b, 6, right, globalBoundsTag);
            }
        }
    }
    return 1;
}

//=============================================================================
// Collective operations.
//
// The implementations of these are very simple and probably inefficient.
// Most of the time we expect to be using an MPI controller, which has its
// own special implementations in the underlying API, so there is no good
// reason to work on creating a really good implementation here.

//-----------------------------------------------------------------------------
void parallel_communicator::Barrier()
{
    int junk = 0;
    if (this->local_process_id_ == 0)
    {
        for (int i = 1; i < this->number_of_processes_; i++)
        {
            this->Receive(&junk, 1, i, BARRIER_TAG);
        }
    }
    else
    {
        this->Send(&junk, 1, 0, BARRIER_TAG);
    }
    this->Broadcast(&junk, 1, 0);
}

//-----------------------------------------------------------------------------
int parallel_communicator::BroadcastVoidArray(
    void* data, int64_t length, int type, int srcProcessId)
{
    if (srcProcessId == this->local_process_id_)
    {
        int result = 1;
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (i != this->local_process_id_)
            {
                result &= this->SendVoidArray(data, length, type, i, BROADCAST_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(data, length, type, srcProcessId, BROADCAST_TAG);
    }
}
//-----------------------------------------------------------------------------
int parallel_communicator::GatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int destProcessId)
{
    if (this->local_process_id_ == destProcessId)
    {
        int   result   = 1;
        char* dest     = reinterpret_cast<char*>(recvBuffer);
        int   typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(scalar_tag));
        }
        // Copy local data first in case buffers are the same.
        memmove(dest + this->local_process_id_ * length * typeSize, sendBuffer, length * typeSize);
        // Receive everything else.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->ReceiveVoidArray(
                    dest + i * length * typeSize, length, type, i, GATHER_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->SendVoidArray(sendBuffer, length, type, destProcessId, GATHER_TAG);
    }
}


//-----------------------------------------------------------------------------
int parallel_communicator::GatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type,
    int         destProcessId)
{
    if (this->local_process_id_ == destProcessId)
    {
        int   result   = 1;
        char* dest     = reinterpret_cast<char*>(recvBuffer);
        int   typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(scalar_tag));
        }
        // Copy local data first in case buffers are the same.
        memmove(
            dest + offsets[this->local_process_id_] * typeSize, sendBuffer, sendLength * typeSize);
        // Receive everything else.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->ReceiveVoidArray(
                    dest + offsets[i] * typeSize, recvLengths[i], type, i, GATHERV_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->SendVoidArray(sendBuffer, sendLength, type, destProcessId, GATHERV_TAG);
    }
}
//-----------------------------------------------------------------------------
int parallel_communicator::ScatterVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int srcProcessId)
{
    if (this->local_process_id_ == srcProcessId)
    {
        int         result   = 1;
        const char* src      = reinterpret_cast<const char*>(sendBuffer);
        int         typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(scalar_tag));
        }
        // Send to everywhere.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ == i)
            {
                memmove(
                    recvBuffer,
                    src + this->local_process_id_ * length * typeSize,
                    length * typeSize);
            }
            else
            {
                result &=
                    this->SendVoidArray(src + i * length * typeSize, length, type, i, SCATTER_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(recvBuffer, length, type, srcProcessId, SCATTER_TAG);
    }
}

//-----------------------------------------------------------------------------
int parallel_communicator::ScatterVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t*    sendLengths,
    int64_t*    offsets,
    int64_t     recvLength,
    int         type,
    int         srcProcessId)
{
    if (this->local_process_id_ == srcProcessId)
    {
        int         result   = 1;
        const char* src      = reinterpret_cast<const char*>(sendBuffer);
        int         typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(scalar_tag));
        }
        // Send to everywhere except myself.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->SendVoidArray(
                    src + offsets[i] * typeSize, sendLengths[i], type, i, SCATTERV_TAG);
            }
        }
        // Send to myself last in case send and receive buffers are the same.
        memmove(
            recvBuffer, src + offsets[this->local_process_id_] * typeSize, recvLength * typeSize);
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(recvBuffer, recvLength, type, srcProcessId, SCATTERV_TAG);
    }
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type)
{
    int result = 1;
    result &= this->GatherVoidArray(sendBuffer, recvBuffer, length, type, 0);
    result &= this->BroadcastVoidArray(recvBuffer, length * this->number_of_processes_, type, 0);
    return result;
}
//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type)
{
    int result = 1;
    result &=
        this->GatherVVoidArray(sendBuffer, recvBuffer, sendLength, recvLengths, offsets, type, 0);
    // Find the maximum place in the array that contains data.
    int64_t maxIndex = 0;
    for (int i = 0; i < this->number_of_processes_; i++)
    {
        int64_t index = recvLengths[i] + offsets[i];
        maxIndex      = (maxIndex < index) ? index : maxIndex;
    }
    result &= this->BroadcastVoidArray(recvBuffer, maxIndex, type, 0);
    return result;
}

//-----------------------------------------------------------------------------
int parallel_communicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    int         operation,
    int         destProcessId)
{
#define OP_CASE(id, opclass)                                 \
    case id:                                                 \
        opClass = new parallel_communicator##opclass##Class; \
        break;

    parallel_communicator::Operation* opClass = nullptr;

    switch (operation)
    {
        OP_CASE(MAX_OP, Max);
        OP_CASE(MIN_OP, Min);
        OP_CASE(SUM_OP, Sum);
        OP_CASE(PRODUCT_OP, Product);
        OP_CASE(LOGICAL_AND_OP, LogicalAnd);
        OP_CASE(BITWISE_AND_OP, BitwiseAnd);
        OP_CASE(LOGICAL_OR_OP, LogicalOr);
        OP_CASE(BITWISE_OR_OP, BitwiseOr);
        OP_CASE(LOGICAL_XOR_OP, LogicalXor);
        OP_CASE(BITWISE_XOR_OP, BitwiseXor);
    default:
        // MACRO_LOG_WARNING( "Operation number " << operation << " not supported.");
        return 0;
    }

    int retVal =
        this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, opClass, destProcessId);
    delete opClass;

    return retVal;

#undef OP_CASE
}

//-----------------------------------------------------------------------------
int parallel_communicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    Operation*  operation,
    int         destProcessId)
{
    if (this->local_process_id_ < this->number_of_processes_ - 1)
    {
        this->ReceiveVoidArray(recvBuffer, length, type, this->local_process_id_ + 1, REDUCE_TAG);
        operation->Function(sendBuffer, recvBuffer, length, type);
        sendBuffer = recvBuffer;
    }

    if (this->local_process_id_ > 0)
    {
        this->SendVoidArray(sendBuffer, length, type, this->local_process_id_ - 1, REDUCE_TAG);
        if (this->local_process_id_ == destProcessId)
        {
            this->ReceiveVoidArray(recvBuffer, length, type, 0, REDUCE_TAG);
        }
    }
    else  // this->local_process_id_ == 0
    {
        if (destProcessId != 0)
        {
            this->SendVoidArray(sendBuffer, length, type, destProcessId, REDUCE_TAG);
        }
        else if (this->number_of_processes_ == 1)
        {
            // Special case: just one process.  Copy src to destination.
            switch (type)
            {
                MACRO_PARALLEL_TEMPLATE(std::copy(
                    reinterpret_cast<const scalar_tag*>(sendBuffer),
                    reinterpret_cast<const scalar_tag*>(sendBuffer) + length,
                    reinterpret_cast<scalar_tag*>(recvBuffer)));
            }
        }
    }
    return 1;
}


//-----------------------------------------------------------------------------
int parallel_communicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation)
{
    if (this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, operation, 0))
    {
        return this->BroadcastVoidArray(recvBuffer, length, type, 0);
    }
    return 0;
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, Operation* operation)
{
    if (this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, operation, 0))
    {
        return this->BroadcastVoidArray(recvBuffer, length, type, 0);
    }
    return 0;
}


//-----------------------------------------------------------------------------
int parallel_communicator::Broadcast(parallel_multi_process_stream& stream, int srcProcessId)
{
    if (GetLocalProcessId() == srcProcessId)
    {
        std::vector<unsigned char> data;
        stream.GetRawData(data);
        unsigned int length = static_cast<unsigned int>(data.size());
        if (!this->Broadcast(reinterpret_cast<int*>(&length), 1, srcProcessId))
        {
            return 0;
        }
        if (length > 0)
        {
            return this->Broadcast(&data[0], length, srcProcessId);
        }
        return 1;
    }
    else
    {
        stream.Reset();
        unsigned int length = 0;
        if (!this->Broadcast(reinterpret_cast<int*>(&length), 1, srcProcessId))
        {
            return 0;
        }
        if (length > 0)
        {
            std::vector<unsigned char> data;
            data.resize(length);
            if (!this->Broadcast(&data[0], length, srcProcessId))
            {
                return 0;
            }
            stream.SetRawData(data);
        }
        return 1;
    }
}

//----------------------------------------------------------------------------
int parallel_communicator::Send(const parallel_multi_process_stream& stream, int remoteId, int tag)
{
    std::vector<unsigned char> data;
    stream.GetRawData(data);
    unsigned int length = static_cast<unsigned int>(data.size());
    if (!this->Send(&length, 1, remoteId, tag))
    {
        return 0;
    }
    if (length > 0)
    {
        return this->Send(&data[0], length, remoteId, tag);
    }
    return 1;
}

//----------------------------------------------------------------------------
int parallel_communicator::Receive(parallel_multi_process_stream& stream, int remoteId, int tag)
{
    stream.Reset();

    unsigned int length;
    if (!this->Receive(&length, 1, remoteId, tag))
    {
        return 0;
    }

    if (length > 0)
    {
        std::vector<unsigned char> data;
        data.resize(length);
        if (!this->Receive(&data[0], length, remoteId, tag))
        {
            return 0;
        }
        stream.SetRawData(data);
    }
    return 1;
}
}  // namespace parallel_communicator