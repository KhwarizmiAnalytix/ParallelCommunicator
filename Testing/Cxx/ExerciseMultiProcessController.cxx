
#include "ExerciseMultiProcessController.h"

#include <string.h>
#include <time.h>

#include <iostream>
#include <vector>

#include "Core/memory/smart_ptr.h"
#include "common/xsigma_type_traits.h"
#include "parallel_multi_process_controller.h"
#include "parallel_process_group.h"

#define XSIGMA_CREATE(type, name) \
    xsigma::smart_ptr<xsigma::type> name = xsigma::smart_ptr<type>::New()

// Update progress only on root node.
#define COUT(msg)                             \
    if (controller->GetLocalProcessId() == 0) \
        std::cout << "" msg << std::endl;

#include <random>

double Random(double min, double max)
{
    std::mt19937                       rng(34265);
    std::uniform_int_distribution<int> gen(0, 10000);  // uniform, unbiased

    double w = gen(rng) / 10000.0;
    return min * (1 - w) + w * max;
}

namespace xsigma
{
//=============================================================================
// A simple structure for passing data in and out of the parallel function.
struct ExerciseMultiProcessControllerArgs
{
    int retval;
};

//-----------------------------------------------------------------------------
// A class to throw in the case of an error.
class ExerciseMultiProcessControllerError
{
};

//=============================================================================
// Establish a custom reduction operation that multiplies 2x2 matrices.
template <class T>
void MatrixMultArray(const T* A, T* B, int64_t length)
{
    for (int64_t i = 0; i < length / 4; i++)
    {
        T newVal[4];
        newVal[0] = A[0] * B[0] + A[1] * B[2];
        newVal[1] = A[0] * B[1] + A[1] * B[3];
        newVal[2] = A[2] * B[0] + A[3] * B[2];
        newVal[3] = A[2] * B[1] + A[3] * B[3];
        std::copy(newVal, newVal + 4, B);
        A += 4;
        B += 4;
    }
}

// Specialize for floats for greater precision.
template <>
void MatrixMultArray(const float* A, float* B, int64_t length)
{
    double* tmpA = new double[length];
    double* tmpB = new double[length];
    for (int64_t i = 0; i < length; i++)
    {
        tmpA[i] = static_cast<double>(A[i]);
        tmpB[i] = static_cast<double>(B[i]);
    }
    MatrixMultArray(tmpA, tmpB, length);
    for (int64_t i = 0; i < length; i++)
    {
        B[i] = static_cast<float>(tmpB[i]);
    }
    delete[] tmpA;
    delete[] tmpB;
}

class MatrixMultOperation : public parallel_communicator::Operation
{
public:
    void Function(const void* A, void* B, int64_t length, int type)
    {
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(MatrixMultArray((const XSIGMA_TT*)A, (XSIGMA_TT*)B, length));
        }
    }
    int Commutative() { return 0; }
};

//=============================================================================
// Compare if things are equal (or as close as we can expect).
template <class T>
inline int AreEqual(T a, T b)
{
    return a == b;
}

template <class T>
inline T myAbs(T x)
{
    return (x < 0) ? -x : x;
}

template <>
inline int AreEqual(float a, float b)
{
    float tolerance = myAbs(0.01f * a);
    return (myAbs(a - b) <= tolerance);
}

template <>
inline int AreEqual(double a, double b)
{
    double tolerance = myAbs(0.000001f * a);
    return (myAbs(a - b) <= tolerance);
}

//=============================================================================
// Check to see if any of the processes failed.
static void CheckSuccess(parallel_multi_process_controller* controller, int success)
{
    int allSuccess;
    controller->Reduce(&success, &allSuccess, 1, parallel_communicator::LOGICAL_AND_OP, 0);
    controller->Broadcast(&allSuccess, 1, 0);

    if (!allSuccess || !success)
    {
        COUT("**** Detected an ERROR ****");
        throw ExerciseMultiProcessControllerError();
    }
}

//-----------------------------------------------------------------------------
template <class T>
int CompareArrays(const T* A, const T* B, int64_t length)
{
    for (int64_t i = 0; i < length; i++)
    {
        if (A[i] != B[i])
        {
            XSIGMA_LOG_WARNING("Encountered mismatched arrays.");
            return 0;
        }
    }
    return 1;
}

//-----------------------------------------------------------------------------
template <class baseType>
void ExerciseType(parallel_multi_process_controller* controller)
{
    COUT("---- Exercising " << xsigma::type_traits<baseType>::sized_name());

    // typedef typename xsigma::type_traits<baseType>::print_type print_type;

    const int            rank    = controller->GetLocalProcessId();
    const int            numProc = controller->GetNumberOfProcesses();
    int                  i;
    int                  result;
    int                  srcProcessId;
    int                  destProcessId;
    int64_t              length;
    std::vector<int64_t> lengths;
    lengths.resize(numProc);
    std::vector<int64_t> offsets;
    offsets.resize(numProc);
    const int arraySize = (numProc < 8) ? 8 : numProc;

    // Fill up some random arrays.  Note that here and elsewhere we are careful to
    // have each process request the same random numbers.  The pseudorandomness
    // gives us the same values on all processes.
    std::vector<std::vector<baseType>> sourceArrays;
    sourceArrays.resize(numProc);
    for (i = 0; i < numProc; i++)
    {
        auto& tmp_array = sourceArrays[i];
        tmp_array.reserve(arraySize);

        for (int j = 0; j < arraySize; j++)
        {
            tmp_array.push_back(Random(-16., 16.));
        }
    }
    COUT("Source Arrays:");
    if (rank == 0)
    {
        for (i = 0; i < numProc; i++)
        {
            for (int j = 0; j < arraySize; j++)
            {
                std::cout << sourceArrays[i][j];
            }
            std::cout << std::endl;
        }
    }

    std::vector<baseType> buffer, tmpSource;
    COUT("Basic send and receive.");
    result = 1;
    buffer.resize(arraySize);
    for (i = 0; i < numProc; i++)
    {
        if (i < rank)
        {
            controller->Receive(&buffer[0], arraySize, i, 9876);
            result &= CompareArrays(&sourceArrays[i][0], &buffer[0], arraySize);
            controller->Send(&sourceArrays[rank][0], arraySize, i, 5432);
        }
        else if (i > rank)
        {
            controller->Send(&sourceArrays[rank][0], arraySize, i, 9876);
            controller->Receive(&buffer[0], arraySize, i, 5432);
            result &= CompareArrays(&sourceArrays[i][0], &buffer[0], arraySize);
        }
    }
    CheckSuccess(controller, result);

    COUT("Broadcast");
    srcProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    if (rank == srcProcessId)
    {
        buffer = sourceArrays[srcProcessId];
    }
    controller->Broadcast(&buffer[0], arraySize, srcProcessId);
    result = CompareArrays(&sourceArrays[srcProcessId][0], &buffer[0], arraySize);
    CheckSuccess(controller, result);

    COUT("Gather");
    destProcessId = static_cast<int>(Random(0.0, numProc - 0.99));
    buffer.resize(numProc * arraySize);
    result = 1;
    if (rank == destProcessId)
    {
        controller->Gather(&sourceArrays[rank][0], &buffer[0], arraySize, destProcessId);
        for (i = 0; i < numProc; i++)
        {
            for (int j = 0; j < arraySize; j++)
            {
                if (sourceArrays[i][j] != buffer[i * arraySize + j])
                {
                    XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
                    result = 0;
                    break;
                }
            }
        }
    }
    else
    {
        controller->Gather(&sourceArrays[rank][0], nullptr, arraySize, destProcessId);
    }
    CheckSuccess(controller, result);

    COUT("All Gather");
    result = 1;
    controller->AllGather(&sourceArrays[rank][0], &buffer[0], arraySize);
    for (i = 0; i < numProc; i++)
    {
        for (int j = 0; j < arraySize; j++)
        {
            if (sourceArrays[i][j] != buffer[i * arraySize + j])
            {
                XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
                result = 0;
                break;
            }
        }
    }
    CheckSuccess(controller, result);

    COUT("Vector Gather");
    offsets[0] = static_cast<int64_t>(Random(0.0, 2.99));
    lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    for (i = 1; i < numProc; i++)
    {
        offsets[i] = (offsets[i - 1] + lengths[i - 1] + static_cast<int64_t>(Random(0.0, 2.99)));
        lengths[i] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    }
    destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    buffer.resize(offsets[numProc - 1] + lengths[numProc - 1]);
    result = 1;
    if (rank == destProcessId)
    {
        controller->GatherV(
            &sourceArrays[rank][0],
            &buffer[0],
            lengths[rank],
            &lengths[0],
            &offsets[0],
            destProcessId);
        for (i = 0; i < numProc; i++)
        {
            for (int j = 0; j < lengths[i]; j++)
            {
                if (sourceArrays[i][j] != buffer[offsets[i] + j])
                {
                    XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
                    result = 0;
                    break;
                }
            }
        }
    }
    else
    {
        controller->GatherV(
            &sourceArrays[rank][0], nullptr, lengths[rank], nullptr, nullptr, destProcessId);
    }
    CheckSuccess(controller, result);

    COUT("Vector All Gather");
    offsets[0] = static_cast<int64_t>(Random(0.0, 2.99));
    lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    for (i = 1; i < numProc; i++)
    {
        offsets[i] = (offsets[i - 1] + lengths[i - 1] + static_cast<int64_t>(Random(0.0, 2.99)));
        lengths[i] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    }
    buffer.resize(offsets[numProc - 1] + lengths[numProc - 1]);
    result = 1;
    controller->AllGatherV(
        &sourceArrays[rank][0], &buffer[0], lengths[rank], &lengths[0], &offsets[0]);
    for (i = 0; i < numProc; i++)
    {
        for (int j = 0; j < lengths[i]; j++)
        {
            if (sourceArrays[i][j] != buffer[offsets[i] + j])
            {
                XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
                result = 0;
                break;
            }
        }
    }
    CheckSuccess(controller, result);

    COUT("Scatter");
    srcProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    length       = arraySize / numProc;
    buffer.resize(length);
    if (rank == srcProcessId)
    {
        controller->Scatter(&sourceArrays[rank][0], &buffer[0], length, srcProcessId);
    }
    else
    {
        controller->Scatter(nullptr, &buffer[0], length, srcProcessId);
    }
    result = 1;
    for (i = 0; i < length; i++)
    {
        if (sourceArrays[srcProcessId][rank * length + i] != buffer[i])
        {
            XSIGMA_LOG_WARNING("Scattered array from " << srcProcessId << " incorrect.");
            result = 0;
            break;
        }
    }
    CheckSuccess(controller, result);

    COUT("Vector Scatter");
    srcProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    for (i = 0; i < numProc; i++)
    {
        offsets[i] = static_cast<int64_t>(Random(0.0, arraySize - 0.01));
        lengths[i] = static_cast<int64_t>(Random(0.0, arraySize - offsets[i] + 0.99));
    }
    buffer.resize(lengths[rank]);
    if (rank == srcProcessId)
    {
        controller->ScatterV(
            &sourceArrays[rank][0],
            &buffer[0],
            &lengths[0],
            &offsets[0],
            lengths[rank],
            srcProcessId);
    }
    else
    {
        controller->ScatterV(
            nullptr, &buffer[0], &lengths[0], &offsets[0], lengths[rank], srcProcessId);
    }
    result = 1;
    for (i = 0; i < lengths[rank]; i++)
    {
        if (sourceArrays[srcProcessId][offsets[rank] + i] != buffer[i])
        {
            XSIGMA_LOG_WARNING("Scattered array from " << srcProcessId << " incorrect.");
            result = 0;
            break;
        }
    }
    CheckSuccess(controller, result);

    if (sizeof(baseType) > 1)
    {
        // Sum operation not defined for char/byte in some MPI implementations.
        COUT("Reduce");
        destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
        buffer.resize(arraySize);
        result = 1;
        controller->Reduce(
            &sourceArrays[rank][0],
            &buffer[0],
            arraySize,
            parallel_communicator::SUM_OP,
            destProcessId);
        if (rank == destProcessId)
        {
            for (i = 0; i < arraySize; i++)
            {
                baseType total = static_cast<baseType>(0);
                for (int j = 0; j < numProc; j++)
                    total += sourceArrays[j][i];
                if (!AreEqual(total, buffer[i]))
                {
                    XSIGMA_LOG_WARNING(
                        "Unequal computation in reduce: " << total << " vs. " << buffer[i]);
                    result = 0;
                    break;
                }
            }
        }
        CheckSuccess(controller, result);
    }

    COUT("Custom Reduce");
    MatrixMultOperation operation;
    destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    buffer.resize(arraySize);
    result = 1;
    controller->Reduce(&sourceArrays[rank][0], &buffer[0], arraySize, &operation, destProcessId);
    std::vector<baseType> totalArray;
    totalArray = sourceArrays[numProc - 1];
    for (i = numProc - 2; i >= 0; i--)
    {
        MatrixMultArray(&sourceArrays[i][0], &totalArray[0], arraySize);
    }
    if (rank == destProcessId)
    {
        for (i = 0; i < arraySize; i++)
        {
            if (!AreEqual(totalArray[i], buffer[i]))
            {
                XSIGMA_LOG_WARNING(
                    "Unequal computation in reduce: " << totalArray[i] << " vs. " << buffer[i]);
                result = 0;
                break;
            }
        }
    }
    CheckSuccess(controller, result);

    if (sizeof(baseType) > 1)
    {
        // Sum operation not defined for char/byte in some MPI implementations.
        COUT("All Reduce");
        buffer.resize(arraySize);
        result = 1;
        controller->AllReduce(
            &sourceArrays[rank][0], &buffer[0], arraySize, parallel_communicator::SUM_OP);
        for (i = 0; i < arraySize; i++)
        {
            baseType total = static_cast<baseType>(0);
            for (int j = 0; j < numProc; j++)
                total += sourceArrays[j][i];
            if (!AreEqual(total, buffer[i]))
            {
                XSIGMA_LOG_WARNING(
                    "Unequal computation in reduce: " << total << " vs. " << buffer[i]);
                result = 0;
                break;
            }
        }
        CheckSuccess(controller, result);
    }

    COUT("Custom All Reduce");
    buffer.resize(arraySize);
    result = 1;
    controller->AllReduce(&sourceArrays[rank][0], &buffer[0], arraySize, &operation);
    for (i = 0; i < arraySize; i++)
    {
        if (!AreEqual(totalArray[i], buffer[i]))
        {
            XSIGMA_LOG_WARNING(
                "Unequal computation in reduce: " << totalArray[i] << " vs. " << buffer[i]);
            result = 0;
            break;
        }
    }
    CheckSuccess(controller, result);

    ////------------------------------------------------------------------
    //// Repeat all the tests, but this time passing the xsigmaDataArray directly.
    // COUT("Basic send and receive with xsigmaDataArray.");
    // result = 1;
    // buffer->Initialize();
    // for (i = 0; i < numProc; i++)
    //{
    //    if (i < rank)
    //    {
    //        controller->Receive(&buffer, i, 9876);
    //        result &= CompareDataArrays(&sourceArrays[i], &buffer);
    //        controller->Send(sourceArrays[rank], i, 5432);
    //    }
    //    else if (i > rank)
    //    {
    //        controller->Send(sourceArrays[rank], i, 9876);
    //        controller->Receive(buffer, i, 5432);
    //        result &= CompareDataArrays(sourceArrays[i], buffer);
    //    }
    //}
    // CheckSuccess(controller, result);

    // COUT("Send and receive xsigmaDataArray with ANY_SOURCE as source.");
    // if (rank == 0)
    //{
    //    for (i = 1; i < numProc; i++)
    //    {
    //        buffer->Initialize();
    //        controller->Receive(buffer, parallel_multi_process_controller::ANY_SOURCE, 7127);
    //        result &= CompareDataArrays(sourceArrays[0], buffer);
    //    }
    //}
    // else
    //{
    //    controller->Send(sourceArrays[0], 0, 7127);
    //}
    // CheckSuccess(controller, result);

    // COUT("Broadcast with xsigmaDataArray");
    // buffer->Initialize();
    // srcProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    // if (rank == srcProcessId)
    //{
    //    buffer->DeepCopy(sourceArrays[srcProcessId]);
    //    buffer->SetName(sourceArrays[srcProcessId]->GetName());
    //}
    // controller->Broadcast(buffer, srcProcessId);
    // result = CompareDataArrays(sourceArrays[srcProcessId], buffer);
    // CheckSuccess(controller, result);

    // COUT("Gather with xsigmaDataArray");
    // destProcessId = static_cast<int>(Random(0.0, numProc - 0.99));
    // buffer->Initialize();
    // result = 1;
    // if (rank == destProcessId)
    //{
    //    controller->Gather(sourceArrays[rank], buffer, destProcessId);
    //    for (i = 0; i < numProc; i++)
    //    {
    //        for (int j = 0; j < arraySize; j++)
    //        {
    //            if (sourceArrays[i][j) != buffer[i * arraySize + j))
    //            {
    //                    XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                    result = 0;
    //                    break;
    //            }
    //        }
    //    }
    //}
    // else
    //{
    //    controller->Gather(sourceArrays[rank], nullptr, destProcessId);
    //}
    // CheckSuccess(controller, result);

    // COUT("Vector Gather with xsigmaDataArray");
    // offsets[0] = static_cast<int64_t>(Random(0.0, 2.99));
    // lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    // for (i = 1; i < numProc; i++)
    //{
    //    offsets[i] = (offsets[i - 1] + lengths[i - 1] +
    //    static_cast<int64_t>(Random(0.0, 2.99))); lengths[i] =
    //    static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    //}
    // destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    // tmpSource->DeepCopy(sourceArrays[rank]);
    // tmpSource.resize(lengths[rank]);
    // buffer.resize(offsets[numProc - 1] + lengths[numProc - 1]);
    // result = 1;
    // controller->GatherV(tmpSource, buffer, &lengths[0], &offsets[0], destProcessId);
    // if (rank == destProcessId)
    //{
    //    for (i = 0; i < numProc; i++)
    //    {
    //        for (int j = 0; j < lengths[i]; j++)
    //        {
    //            if (sourceArrays[i][j) != buffer[offsets[i] + j))
    //            {
    //                    XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                    result = 0;
    //                    break;
    //            }
    //        }
    //    }
    //}
    // CheckSuccess(controller, result);

    // COUT("Vector Gather with xsigmaDataArray (automatic receive sizes)");
    // lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    // for (i = 1; i < numProc; i++)
    //{
    //    lengths[i] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    //}
    // destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    // tmpSource->DeepCopy(sourceArrays[rank]);
    // tmpSource.resize(lengths[rank]);
    // buffer->Initialize();
    // result = 1;
    // if (rank == destProcessId)
    //{
    //    controller->GatherV(tmpSource, buffer, destProcessId);
    //    int k = 0;
    //    for (i = 0; i < numProc; i++)
    //    {
    //        for (int j = 0; j < lengths[i]; j++)
    //        {
    //            if (sourceArrays[i][j) != buffer[k++))
    //            {
    //                    XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                    result = 0;
    //                    break;
    //            }
    //        }
    //    }
    //}
    // else
    //{
    //    controller->GatherV(tmpSource, nullptr, destProcessId);
    //}
    // CheckSuccess(controller, result);

    // COUT("All Gather with xsigmaDataArray");
    // buffer->Initialize();
    // result = 1;
    // controller->AllGather(sourceArrays[rank], buffer);
    // for (i = 0; i < numProc; i++)
    //{
    //    for (int j = 0; j < arraySize; j++)
    //    {
    //        if (sourceArrays[i][j) != buffer[i * arraySize + j))
    //        {
    //                XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                result = 0;
    //                break;
    //        }
    //    }
    //}
    // CheckSuccess(controller, result);

    // COUT("Vector All Gather with xsigmaDataArray");
    // offsets[0] = static_cast<int64_t>(Random(0.0, 2.99));
    // lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    // for (i = 1; i < numProc; i++)
    //{
    //    offsets[i] = (offsets[i - 1] + lengths[i - 1] +
    //    static_cast<int64_t>(Random(0.0, 2.99))); lengths[i] =
    //    static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    //}
    // tmpSource->DeepCopy(sourceArrays[rank]);
    // tmpSource.resize(lengths[rank]);
    // buffer.resize(offsets[numProc - 1] + lengths[numProc - 1]);
    // result = 1;
    // controller->AllGatherV(tmpSource, buffer, &lengths[0], &offsets[0]);
    // for (i = 0; i < numProc; i++)
    //{
    //    for (int j = 0; j < lengths[i]; j++)
    //    {
    //        if (sourceArrays[i][j) != buffer[offsets[i] + j))
    //        {
    //                XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                result = 0;
    //                break;
    //        }
    //    }
    //}
    // CheckSuccess(controller, result);

    // COUT("Vector All Gather with xsigmaDataArray (automatic receive sizes)");
    // lengths[0] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    // for (i = 1; i < numProc; i++)
    //{
    //    lengths[i] = static_cast<int64_t>(Random(0.0, arraySize + 0.99));
    //}
    // tmpSource->DeepCopy(sourceArrays[rank]);
    // tmpSource.resize(lengths[rank]);
    // buffer->Initialize();
    // result = 1;
    // controller->AllGatherV(tmpSource, buffer);
    // int k = 0;
    // for (i = 0; i < numProc; i++)
    //{
    //    for (int j = 0; j < lengths[i]; j++)
    //    {
    //        if (sourceArrays[i][j) != buffer[k++))
    //        {
    //                XSIGMA_LOG_WARNING("Gathered array from " << i << " incorrect.");
    //                result = 0;
    //                break;
    //        }
    //    }
    //}
    // CheckSuccess(controller, result);

    // COUT("Scatter with xsigmaDataArray");
    // srcProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    // length       = arraySize / numProc;
    // buffer.resize(length);
    // if (rank == srcProcessId)
    //{
    //    controller->Scatter(sourceArrays[rank], buffer, srcProcessId);
    //}
    // else
    //{
    //    controller->Scatter(nullptr, buffer, srcProcessId);
    //}
    // result = 1;
    // for (i = 0; i < length; i++)
    //{
    //    if (sourceArrays[srcProcessId][rank * length + i) != buffer[i])
    //    {
    //            XSIGMA_LOG_WARNING(
    //                << "Scattered array from " << srcProcessId << " incorrect.");
    //            result = 0;
    //            break;
    //    }
    //}
    // CheckSuccess(controller, result);

    // if (sizeof(baseType) > 1)
    //{
    //    // Sum operation not defined for char/byte in some MPI implementations.
    //    COUT("Reduce with xsigmaDataArray");
    //    destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    //    buffer->Initialize();
    //    result = 1;
    //    controller->Reduce(
    //        sourceArrays[rank], buffer, parallel_communicator::SUM_OP, destProcessId);
    //    if (rank == destProcessId)
    //    {
    //        for (i = 0; i < arraySize; i++)
    //        {
    //            baseType total = static_cast<baseType>(0);
    //            for (int j = 0; j < numProc; j++)
    //                total += sourceArrays[j][i];
    //            if (!AreEqual(total, buffer[i]))
    //            {
    //                XSIGMA_LOG_WARNING(
    //                    << "Unequal computation in reduce: " << total << " vs. "
    //                    << buffer[i]);
    //                result = 0;
    //                break;
    //            }
    //        }
    //    }
    //    CheckSuccess(controller, result);
    //}

    // COUT("Custom Reduce with xsigmaDataArray");
    // destProcessId = static_cast<int>(Random(0.0, numProc - 0.01));
    // buffer->Initialize();
    // result = 1;
    // controller->Reduce(sourceArrays[rank], buffer, &operation, destProcessId);
    // if (rank == destProcessId)
    //{
    //    for (i = 0; i < arraySize; i++)
    //    {
    //        if (!AreEqual(totalArray[i], buffer[i]))
    //            {
    //            XSIGMA_LOG_WARNING(
    //                << "Unequal computation in reduce: " << totalArray[i] << " vs. "
    //                << buffer[i]);
    //            result = 0;
    //            break;
    //            }
    //    }
    //}
    // CheckSuccess(controller, result);

    // if (sizeof(baseType) > 1)
    //{
    //    // Sum operation not defined for char/byte in some MPI implementations.
    //    COUT("All Reduce with xsigmaDataArray");
    //    buffer->Initialize();
    //    result = 1;
    //    controller->AllReduce(sourceArrays[rank], buffer, parallel_communicator::SUM_OP);
    //    for (i = 0; i < arraySize; i++)
    //    {
    //        baseType total = static_cast<baseType>(0);
    //        for (int j = 0; j < numProc; j++)
    //            total += sourceArrays[j][i];
    //        if (!AreEqual(total, buffer[i]))
    //        {
    //            XSIGMA_LOG_WARNING(
    //                << "Unequal computation in reduce: " << total << " vs. "
    //                << buffer[i]);
    //            result = 0;
    //            break;
    //        }
    //    }
    //    CheckSuccess(controller, result);
    //}

    // COUT("Custom All Reduce with xsigmaDataArray");
    // buffer->Initialize();
    // result = 1;
    // controller->AllReduce(sourceArrays[rank], buffer, &operation);
    // for (i = 0; i < arraySize; i++)
    //{
    //    if (!AreEqual(totalArray[i], buffer[i]))
    //        {
    //        XSIGMA_LOG_WARNING(
    //            << "Unequal computation in reduce: " << totalArray[i] << " vs. "
    //            << buffer[i]);
    //        result = 0;
    //        break;
    //        }
    //}
    CheckSuccess(controller, result);
}

//-----------------------------------------------------------------------------
static void Run(parallel_multi_process_controller* controller, void* _args)
{
    ExerciseMultiProcessControllerArgs* args =
        reinterpret_cast<ExerciseMultiProcessControllerArgs*>(_args);
    args->retval = 0;

    COUT(
        << std::endl
        << "Exercising "
        << ", " << controller->GetNumberOfProcesses() << " processes");

    try
    {
        ExerciseType<int>(controller);
        ExerciseType<unsigned long>(controller);
        ExerciseType<char>(controller);
        ExerciseType<unsigned char>(controller);
        ExerciseType<float>(controller);
        ExerciseType<double>(controller);
        ExerciseType<int64_t>(controller);
    }
    catch (ExerciseMultiProcessControllerError)
    {
        args->retval = 1;
    }
}

//-----------------------------------------------------------------------------
int ExerciseMultiProcessController(parallel_multi_process_controller* controller)
{
    // First, let us create a random seed that everyone will have.
    int seed;
    seed = time(nullptr);
    controller->Broadcast(&seed, 1, 0);
    COUT("**** Random Seed = " << seed << " ****");
    seed = rand();

    ExerciseMultiProcessControllerArgs args;

    controller->SetSingleMethod(Run, &args);
    controller->SingleMethodExecute();

    if (args.retval)
        return args.retval;

    // Run the same tests, except this time on a subgroup of processes.
    // We make sure that each subgroup has at least one process in it.
    XSIGMA_CREATE(parallel_process_group, group1);
    XSIGMA_CREATE(parallel_process_group, group2);
    group1->Initialize(controller);
    group1->RemoveProcessId(controller->GetNumberOfProcesses() - 1);
    group2->Initialize(controller);
    group2->RemoveAllProcessIds();
    group2->AddProcessId(controller->GetNumberOfProcesses() - 1);
    for (int i = controller->GetNumberOfProcesses() - 2; i >= 1; i--)
    {
        if (Random(0., 1.) < 0.5)
        {
            group1->RemoveProcessId(i);
            group2->AddProcessId(i);
        }
    }
    parallel_multi_process_controller *subcontroller1, *subcontroller2;
    subcontroller1 = controller->CreateSubController(group1);
    subcontroller2 = controller->CreateSubController(group2);
    if (subcontroller1 && subcontroller2)
    {
        std::cout << "**** ERROR: Process " << controller->GetLocalProcessId()
                  << " belongs to both subgroups! ****" << std::endl;
        subcontroller1->Delete();
        subcontroller2->Delete();
        return 1;
    }
    else if (subcontroller1)
    {
        subcontroller1->SetSingleMethod(Run, &args);
        subcontroller1->SingleMethodExecute();
        subcontroller1->Delete();
    }
    else if (subcontroller2)
    {
        subcontroller2->SetSingleMethod(Run, &args);
        subcontroller2->SingleMethodExecute();
        subcontroller2->Delete();
    }
    else
    {
        std::cout << "**** Error: Process " << controller->GetLocalProcessId()
                  << " does not belong to either subgroup! ****" << std::endl;
    }
    try
    {
        CheckSuccess(controller, !args.retval);
    }
    catch (ExerciseMultiProcessControllerError)
    {
        args.retval = 1;
    }

    int                                color         = (group1->GetLocalProcessId() >= 0) ? 1 : 2;
    parallel_multi_process_controller* subcontroller = controller->PartitionController(color, 0);
    subcontroller->SetSingleMethod(Run, &args);
    subcontroller->SingleMethodExecute();
    subcontroller->Delete();

    try
    {
        CheckSuccess(controller, !args.retval);
    }
    catch (ExerciseMultiProcessControllerError)
    {
        args.retval = 1;
    }

    return args.retval;
}
}  // namespace xsigma
