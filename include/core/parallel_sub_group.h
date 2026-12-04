

/**
 * @class   parallel_sub_group
 * @brief   scalable collective communication for a
 *      subset of members of a parallel XSIGMA application
 *
 *
 *     This class provides scalable broadcast, reduce, etc. using
 *     only a parallel_multi_process_controller. It does not require MPI.
 *     Users are xsigmaPKdTree and xsigmaDistributedDataFilter.
 *
 * @attention
 * This class will be deprecated soon.  Instead of using this class, use the
 * collective and subgrouping operations now built into
 * parallel_multi_process_controller.  The only reason this class is not deprecated
 * already is because xsigmaPKdTree relies heavily on this class in ways that are
 * not easy to work around.  Since xsigmaPKdTree is due for a major overhaul
 * anyway, we are leaving things the way they are for now.
 *
 * @sa
 *      xsigmaPKdTree xsigmaDistributedDataFilter
 */

#ifndef parallel_sub_group_h
#define parallel_sub_group_h

#include "Core/memory/base_object.h"
#include "parallel_macros.h"

namespace xsigma
{
class parallel_multi_process_controller;
class parallel_communicator;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_sub_group : public base_object
{
public:
    MACRO_CORE_TYPE_BASE(parallel_sub_group, base_object);
    static parallel_sub_group* New();

    // The wrapper gets confused here and falls down.
    enum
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
#ifdef __XSIGMA_USE_64BIT_IDS__
    int Gather(int64_t* data, int64_t* to, int length, int root);
#endif
    int Broadcast(float* data, int length, int root);
    int Broadcast(double* data, int length, int root);
    int Broadcast(int* data, int length, int root);
    int Broadcast(char* data, int length, int root);
#ifdef __XSIGMA_USE_64BIT_IDS__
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
    ~parallel_sub_group();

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
}  // namespace xsigma
#endif
