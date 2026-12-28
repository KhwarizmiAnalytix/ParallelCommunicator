// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Kitware, Inc.
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_sub_group
 * @brief   scalable collective communication for a
 *      subset of members of a parallel application
 *
 *
 *     This class provides scalable broadcast, reduce, etc. using
 *     only a parallel_multi_process_controller. It does not require MPI.
 *     Prefer the collectives on parallel_multi_process_controller.
 *     This class addresses a contiguous range of ranks.
 */

#ifndef parallel_sub_group_h
#define parallel_sub_group_h

#include <cstdint>

#include "parallel_macros.h"

namespace parallel_communicator
{
class parallel_multi_process_controller;
class parallel_communicator;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_sub_group
{
public:
    MACRO_OBJECT_LIFETIME(parallel_sub_group);
    static parallel_sub_group* New();

    // The wrapper gets confused here and falls down.
    enum : std::uint8_t
    {
        MINOP = 1,
        MAXOP = 2,
        SUMOP = 3
    };

    /**
     * Initialize a communication subgroup for the processes
     * with rank p0 through p1 of the given parallel_communicator.  (So
     * parallel_sub_group is limited to working with subgroups that
     * are identified by a contiguous set of rank IDs.)
     * The third argument is the callers rank, which must
     * in the range from p0 through p1.
     */

    int Initialize(int p0, int p1, int me, int tag, parallel_communicator* c);

    int Gather(int* data, int* to, int length, int root);
    int Gather(char* data, char* to, int length, int root);
    int Gather(float* data, float* to, int length, int root);
#ifdef USE_64BIT_IDS
    int Gather(int64_t* data, int64_t* to, int length, int root);
#endif
    int Broadcast(float* data, int length, int root);
    int Broadcast(double* data, int length, int root);
    int Broadcast(int* data, int length, int root);
    int Broadcast(char* data, int length, int root);
#ifdef USE_64BIT_IDS
    int Broadcast(int64_t* data, int length, int root);
#endif
    int ReduceSum(int* data, int* to, int length, int root);
    int ReduceMax(float* data, float* to, int length, int root);
    int ReduceMax(double* data, double* to, int length, int root);
    int ReduceMax(int* data, int* to, int length, int root);
    int ReduceMin(float* data, float* to, int length, int root);
    int ReduceMin(double* data, double* to, int length, int root);
    int ReduceMin(int* data, int* to, int length, int root);

    int AllReduceUniqueList(int* list, int len, int** newList);
    int MergeSortedUnique(int* list1, int len1, int* list2, int len2, int** newList);

    void setGatherPattern(int root, int length);
    int  getLocalRank(int processID);

    int Barrier();

    void PrintSubGroup() const;

    static int MakeSortedUnique(int* list, int len, int** newList);

    int tag;

protected:
    parallel_sub_group();
    virtual ~parallel_sub_group();

private:
    int  computeFanInTargets();
    void restoreRoot(int rootLoc);
    void moveRoot(int rootLoc);
    void setUpRoot(int root);

    int nFrom;
    int nTo;

    int sendId;  // gather
    int sendOffset;
    int sendLength;

    int recvId[20];
    int recvOffset[20];
    int recvLength[20];
    int fanInFrom[20];  // reduce, broadcast

    int fanInTo;
    int nSend;
    int nRecv;
    int gatherRoot;
    int gatherLength;

    int* members;
    int  nmembers;
    int  myLocalRank;

    parallel_communicator* comm;

    parallel_sub_group(const parallel_sub_group&) = delete;
    void operator=(const parallel_sub_group&)     = delete;
};
}  // namespace parallel_communicator
#endif
