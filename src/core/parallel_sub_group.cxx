// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Kitware, Inc.
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_sub_group.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <iostream>

#include "parallel_multi_process_controller.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_sub_group);

parallel_sub_group::parallel_sub_group()
{
    this->members = nullptr;
    this->comm    = nullptr;

    this->nmembers    = 0;
    this->myLocalRank = -1;
    this->tag         = 0;
    this->nFrom = this->nTo = this->fanInTo = 0;
    this->nRecv = this->nSend = 0;
    this->gatherRoot = this->gatherLength = -1;
}

int parallel_sub_group::Initialize(
    int p0 = 0, int p1 = 0, int me = 0, int itag = 0, parallel_communicator* c = nullptr)
{
    int i, ii;
    this->nmembers = p1 - p0 + 1;
    this->tag      = itag;
    this->comm     = c;

    delete[] this->members;

    this->members = new int[this->nmembers];

    this->myLocalRank = -1;

    for (i = p0, ii = 0; i <= p1; i++)
    {
        if (i == me)
        {
            this->myLocalRank = ii;
        }
        this->members[ii++] = i;
    }

    if (this->myLocalRank == -1)
    {
        delete[] this->members;
        this->members = nullptr;
        return 1;
    }

    this->gatherRoot = this->gatherLength = -1;

    this->computeFanInTargets();

    return 0;
}

int parallel_sub_group::computeFanInTargets()
{
    int i;
    this->nTo   = 0;
    this->nFrom = 0;

    for (i = 1; i < this->nmembers; i *= 2)
    {
        int other = static_cast<int>(
            static_cast<unsigned int>(this->myLocalRank) ^ static_cast<unsigned int>(i));

        if (other >= this->nmembers)
        {
            continue;
        }

        if (this->myLocalRank > other)
        {
            this->fanInTo = other;

            this->nTo++; /* one at most */

            break;
        }
        else
        {
            this->fanInFrom[this->nFrom] = other;
            this->nFrom++;
        }
    }
    return 0;
}
void parallel_sub_group::moveRoot(int root)
{
    int tmproot         = this->members[root];
    this->members[root] = this->members[0];
    this->members[0]    = tmproot;
}
void parallel_sub_group::restoreRoot(int root)
{
    if (root == 0)
    {
        return;
    }

    this->moveRoot(root);

    if (this->myLocalRank == root)
    {
        this->myLocalRank = 0;
        this->computeFanInTargets();
    }
    else if (this->myLocalRank == 0)
    {
        this->myLocalRank = root;
        this->computeFanInTargets();
    }
}
void parallel_sub_group::setUpRoot(int root)
{
    if (root == 0)
    {
        return;
    }

    this->moveRoot(root);

    if (this->myLocalRank == root)
    {
        this->myLocalRank = 0;
        this->computeFanInTargets();
    }
    else if (this->myLocalRank == 0)
    {
        this->myLocalRank = root;
        this->computeFanInTargets();
    }
}

parallel_sub_group::~parallel_sub_group()
{
    delete[] this->members;
    this->members = nullptr;
}
void parallel_sub_group::setGatherPattern(int root, int length)
{
    int i;

    if ((root == this->gatherRoot) && (length == this->gatherLength))
    {
        return;
    }

    this->gatherRoot   = root;
    this->gatherLength = length;

    // ceiling(log2(this->nmembers))
    int const clogn =
        (this->nmembers <= 1)
            ? 0
            : static_cast<int>(std::bit_width(static_cast<unsigned int>(this->nmembers - 1)));

    int left  = 0;
    int right = this->nmembers - 1;
    int iroot = root;

    this->nSend = 0;
    this->nRecv = 0;

    for (i = 0; i < clogn; i++)
    {
        int src, offset, len;

        int mid = (left + right) / 2;

        if (iroot <= mid)
        {
            src = (iroot == left ? mid + 1 : right);
        }
        else
        {
            src = (iroot == right ? mid : left);
        }
        if (src <= mid)
        { /* left ... mid */
            offset = left * length;
            len    = (mid - left + 1) * length;
        }
        else
        { /* mid+1 ... right */
            offset = (mid + 1) * length;
            len    = (right - mid) * length;
        }
        if (this->myLocalRank == iroot)
        {
            this->recvId[this->nRecv]     = this->members[src];
            this->recvOffset[this->nRecv] = offset;
            this->recvLength[this->nRecv] = len;

            this->nRecv++;
        }
        else if (this->myLocalRank == src)
        {
            this->sendId     = this->members[iroot];
            this->sendOffset = offset;
            this->sendLength = len;

            this->nSend++;
        }
        if (this->myLocalRank <= mid)
        {
            if (iroot > mid)
            {
                iroot = src;
            }
            right = mid;
        }
        else
        {
            if (iroot <= mid)
            {
                iroot = src;
            }
            left = mid + 1;
        }
        if (left == right)
        {
            break;
        }
    }
}

int parallel_sub_group::getLocalRank(int processId)
{
    int localRank = processId - this->members[0];

    if ((localRank < 0) || (localRank >= this->nmembers))
    {
        return -1;
    }
    return localRank;
}
#define MINOP                                                                                      \
    if (tempbuf[p] < buf[p])                                                                       \
    {                                                                                              \
        buf[p] = tempbuf[p];                                                                       \
    }
#define MAXOP                                                                                      \
    if (tempbuf[p] > buf[p])                                                                       \
    {                                                                                              \
        buf[p] = tempbuf[p];                                                                       \
    }
#define SUMOP buf[p] += tempbuf[p];

// Type is a type parameter. (Type)* and new (Type)[n] are ill-formed.
// NOLINTBEGIN(bugprone-macro-parentheses)
#define REDUCE(Type, name, op)                                                                     \
    int parallel_sub_group::Reduce##name(Type* data, Type* to, int size, int root)                 \
    {                                                                                              \
        int i, p;                                                                                  \
        if (this->nmembers == 1)                                                                   \
        {                                                                                          \
            for (i = 0; i < size; i++)                                                             \
            {                                                                                      \
                to[i] = data[i];                                                                   \
            }                                                                                      \
            return 0;                                                                              \
        }                                                                                          \
        if ((root < 0) || (root >= this->nmembers))                                                \
        {                                                                                          \
            return 1;                                                                              \
        }                                                                                          \
        if (root != 0)                                                                             \
        {                                                                                          \
            this->setUpRoot(root);                                                                 \
        }                                                                                          \
        Type *buf, *tempbuf;                                                                       \
        tempbuf = new Type[size];                                                                  \
        if (this->nTo > 0)                                                                         \
        {                                                                                          \
            buf = new Type[size];                                                                  \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            buf = to;                                                                              \
        }                                                                                          \
        if (buf != data)                                                                           \
        {                                                                                          \
            memcpy(buf, data, size * sizeof(Type));                                                \
        }                                                                                          \
        for (i = 0; i < this->nFrom; i++)                                                          \
        {                                                                                          \
            this->comm->Receive(tempbuf, size, this->members[this->fanInFrom[i]], this->tag);      \
            for (p = 0; p < size; p++)                                                             \
            {                                                                                      \
                op                                                                                 \
            }                                                                                      \
        }                                                                                          \
        delete[] tempbuf;                                                                          \
        if (this->nTo > 0)                                                                         \
        {                                                                                          \
            this->comm->Send(buf, size, this->members[this->fanInTo], this->tag);                  \
            delete[] buf;                                                                          \
        }                                                                                          \
        if (root != 0)                                                                             \
        {                                                                                          \
            this->restoreRoot(root);                                                               \
        }                                                                                          \
        return 0;                                                                                  \
    }

REDUCE(int, Min, MINOP)
REDUCE(float, Min, MINOP)
REDUCE(double, Min, MINOP)
REDUCE(int, Max, MAXOP)
REDUCE(float, Max, MAXOP)
REDUCE(double, Max, MAXOP)
REDUCE(int, Sum, SUMOP)

#define BROADCAST(Type)                                                                            \
    int parallel_sub_group::Broadcast(Type* data, int length, int root)                            \
    {                                                                                              \
        int i;                                                                                     \
        if (this->nmembers == 1)                                                                   \
        {                                                                                          \
            return 0;                                                                              \
        }                                                                                          \
        if ((root < 0) || (root >= this->nmembers))                                                \
        {                                                                                          \
            return 1;                                                                              \
        }                                                                                          \
        if (root != 0)                                                                             \
        {                                                                                          \
            this->setUpRoot(root);                                                                 \
        }                                                                                          \
        if (this->nTo > 0)                                                                         \
        {                                                                                          \
            this->comm->Receive(data, length, this->members[this->fanInTo], this->tag);            \
        }                                                                                          \
        for (i = this->nFrom - 1; i >= 0; i--)                                                     \
        {                                                                                          \
            this->comm->Send(data, length, this->members[this->fanInFrom[i]], this->tag);          \
        }                                                                                          \
        if (root != 0)                                                                             \
        {                                                                                          \
            this->restoreRoot(root);                                                               \
        }                                                                                          \
        return 0;                                                                                  \
    }

BROADCAST(char)
BROADCAST(int)
BROADCAST(float)
BROADCAST(double)
#ifdef USE_64BIT_IDS
BROADCAST(int64_t)
#endif

#define GATHER(Type)                                                                               \
    int parallel_sub_group::Gather(Type* data, Type* to, int length, int root)                     \
    {                                                                                              \
        int   i;                                                                                   \
        Type* recvBuf;                                                                             \
        if (this->nmembers == 1)                                                                   \
        {                                                                                          \
            for (i = 0; i < length; i++)                                                           \
            {                                                                                      \
                to[i] = data[i];                                                                   \
            }                                                                                      \
            return 0;                                                                              \
        }                                                                                          \
        if ((root < 0) || (root >= this->nmembers))                                                \
        {                                                                                          \
            return 1;                                                                              \
        }                                                                                          \
        this->setGatherPattern(root, length);                                                      \
        if (this->nSend > 0)                                                                       \
        {                                                                                          \
            recvBuf = new Type[static_cast<std::size_t>(length) *                                  \
                               static_cast<std::size_t>(this->nmembers)];                          \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            recvBuf = to;                                                                          \
        }                                                                                          \
        for (i = 0; i < this->nRecv; i++)                                                          \
        {                                                                                          \
            this->comm->Receive(                                                                   \
                recvBuf + this->recvOffset[i], this->recvLength[i], this->recvId[i], this->tag);   \
        }                                                                                          \
        memcpy(recvBuf + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(length) *            \
                                                     static_cast<std::size_t>(this->myLocalRank)), \
            data,                                                                                  \
            static_cast<std::size_t>(length) * sizeof(Type));                                      \
        if (this->nSend > 0)                                                                       \
        {                                                                                          \
            this->comm->Send(                                                                      \
                recvBuf + this->sendOffset, this->sendLength, this->sendId, this->tag);            \
            delete[] recvBuf;                                                                      \
        }                                                                                          \
        return 0;                                                                                  \
    }
// NOLINTEND(bugprone-macro-parentheses)

GATHER(int)
GATHER(char)
GATHER(float)
#ifdef USE_64BIT_IDS
GATHER(int64_t)
#endif

int parallel_sub_group::AllReduceUniqueList(int* list, int len, int** newList)
{
    int transferLen, myListLen, lastListLen;

    int* myList = nullptr;
    myListLen   = parallel_sub_group::MakeSortedUnique(list, len, &myList);

    if (this->nmembers == 1)
    {
        *newList = myList;
        return myListLen;
    }

    int* lastList = myList;
    lastListLen   = myListLen;

    for (int i = 0; i < this->nFrom; i++)
    {
        this->comm->Receive(&transferLen, 1, this->members[this->fanInFrom[i]], this->tag);

        int* buf = new int[transferLen];

        this->comm->Receive(buf, transferLen, this->members[this->fanInFrom[i]], this->tag + 1);

        int* nextList    = nullptr;
        int  nextListLen = parallel_sub_group::MergeSortedUnique(
            lastList, lastListLen, buf, transferLen, &nextList);

        delete[] buf;
        delete[] lastList;

        lastList    = nextList;
        lastListLen = nextListLen;
    }

    if (this->nTo > 0)
    {
        this->comm->Send(&lastListLen, 1, this->members[this->fanInTo], this->tag);

        this->comm->Send(lastList, lastListLen, this->members[this->fanInTo], this->tag + 1);
    }

    this->Broadcast(&lastListLen, 1, 0);

    if (this->myLocalRank > 0)
    {
        delete[] lastList;
        lastList = new int[lastListLen];
    }

    this->Broadcast(lastList, lastListLen, 0);

    *newList = lastList;

    return lastListLen;
}
int parallel_sub_group::MergeSortedUnique(int* list1, int len1, int* list2, int len2, int** newList)
{
    int newLen = 0;
    int i1     = 0;
    int i2     = 0;

    int* newl = new int[len1 + len2];

    if (newl == nullptr)
    {
        return 0;
    }

    while ((i1 < len1) || (i2 < len2))
    {
        const bool take_left  = i2 == len2 || (i1 < len1 && list1[i1] < list2[i2]);
        const bool take_right = i1 == len1 || (i2 < len2 && i1 < len1 && list1[i1] > list2[i2]);
        if (take_left)
        {
            newl[newLen++] = list1[i1++];
        }
        else if (take_right)
        {
            newl[newLen++] = list2[i2++];
        }
        else
        {
            newl[newLen++] = list1[i1++];
            i2++;
        }
    }

    *newList = newl;

    return newLen;
}
int parallel_sub_group::MakeSortedUnique(int* list, int len, int** newList)
{
    int  i, newlen;
    int* newl;

    newl = new int[len];
    if (newl == nullptr)
    {
        return 0;
    }

    memcpy(newl, list, len * sizeof(int));
    std::sort(newl, newl + len);

    for (i = 1, newlen = 1; i < len; i++)
    {
        if (newl[i] == newl[newlen - 1])
        {
            continue;
        }

        newl[newlen++] = newl[i];
    }

    *newList = newl;

    return newlen;
}

int parallel_sub_group::Barrier()
{
    float token = 0;
    float result;

    this->ReduceMin(&token, &result, 1, 0);
    this->Broadcast(&token, 1, 0);
    return 0;
}

void parallel_sub_group::PrintSubGroup() const
{
    int i;
    std::cout << "(Fan In setup ) nFrom: " << this->nFrom << ", nTo: " << this->nTo << '\n';
    if (this->nFrom > 0)
    {
        for (i = 0; i < nFrom; i++)
        {
            std::cout << "fanInFrom[" << i << "] = " << this->fanInFrom[i] << '\n';
        }
    }
    if (this->nTo > 0)
    {
        std::cout << "fanInTo = " << this->fanInTo << '\n';
    }

    std::cout << "(Gather setup ) nRecv: " << this->nRecv << ", nSend: " << this->nSend << '\n';
    if (this->nRecv > 0)
    {
        for (i = 0; i < nRecv; i++)
        {
            std::cout << "recvId[" << i << "] = " << this->recvId[i];
            std::cout << ", recvOffset[" << i << "] = " << this->recvOffset[i];
            std::cout << ", recvLength[" << i << "] = " << this->recvLength[i] << '\n';
        }
    }
    if (nSend > 0)
    {
        std::cout << "sendId = " << this->sendId;
        std::cout << ", sendOffset = " << this->sendOffset;
        std::cout << ", sendLength = " << this->sendLength << '\n';
    }
    std::cout << "gatherRoot " << this->gatherRoot;
    std::cout << ", gatherLength " << this->gatherLength << '\n';

    std::cout << "nmembers: " << this->nmembers << '\n';
    std::cout << "myLocalRank: " << this->myLocalRank << '\n';
    for (i = 0; i < this->nmembers; i++)
    {
        std::cout << "  " << this->members[i];
        if (i && (i % 20 == 0))
        {
            std::cout << '\n';
        }
    }
    std::cout << '\n';
    std::cout << "comm: " << this->comm;
    std::cout << '\n';
}
}  // namespace parallel_communicator