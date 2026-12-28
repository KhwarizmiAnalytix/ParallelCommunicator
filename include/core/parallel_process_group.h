// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) Sandia Corporation
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_process_group
 * @brief   A subgroup of processes from a parallel_communicator.
 *
 *
 *
 * This class is used for creating groups of processes.  A parallel_process_group is
 * initialized by passing the controller or parallel_communicator on which the group is
 * based off of.  You can then use the group to subset and reorder the
 * processes.  Eventually, you can pass the group object to the
 * CreateSubController method of parallel_multi_process_controller to create a
 * controller for the defined group of processes.  You must use the same
 * controller (or attached parallel_communicator) from which this group was initialized
 * with.
 *
 * @sa
 * parallel_multi_process_controller, parallel_communicator
 */

#ifndef parallel_process_group_h
#define parallel_process_group_h

#include "parallel_macros.h"

namespace parallel_communicator
{
class parallel_multi_process_controller;
class parallel_communicator;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_process_group
{
public:
    MACRO_OBJECT_LIFETIME(parallel_process_group);
    static parallel_process_group* New();
    //@{
    /**
     * Initialize the group to the given controller or parallel_communicator.  The group
     * will be set to contain all of the processes in the controller/parallel_communicator
     * in the same order.
     */
    void Initialize(parallel_multi_process_controller* controller);
    void Initialize(parallel_communicator* parallel_communicator);
    //@}

    //@{
    /**
     * Get the parallel_communicator on which this group is based on.
     */
    MACRO_PARALLEL_GET_OBJECT(Communicator, parallel_communicator);
    //@}

    /**
     * Set the parallel_communicator.  This has the same effect as Initialize except that
     * the contents of the group will not be Modified (although they may be
     * truncated if the new parallel_communicator is smaller than the current group).
     * Note that this can lead to an invalid group if there are values in the
     * group that are not valid in the new parallel_communicator.
     */
    void SetCommunicator(parallel_communicator* parallel_communicator);

    //@{
    /**
     * Returns the size of this group (the number of processes defined in it).
     */
    MACRO_CORE_GET(NumberOfProcessIds, int);
    //@}

    /**
     * Given a position in the group, returns the id of the process in the
     * parallel_communicator this group is based on.  For example, if this group contains
     * {6, 2, 8, 1}, then GetProcessId(2) will return 8 and GetProcessId(3) will
     * return 1.
     */
    int GetProcessId(int pos) { return this->ProcessIds[pos]; }

    /**
     * Get the process id for the local process (as defined by the group's
     * parallel_communicator).  Returns -1 if the local process is not in the group.
     */
    int GetLocalProcessId();

    /**
     * Given a process id in the parallel_communicator, this method returns its location in
     * the group or -1 if it is not in the group.  For example, if this group
     * contains {6, 2, 8, 1}, then FindProcessId(2) will return 1 and
     * FindProcessId(3) will return -1.
     */
    int FindProcessId(int processId);

    /**
     * Add a process id to the end of the group (if it is not already in the
     * group).  Returns the location where the id was stored.
     */
    int AddProcessId(int processId);

    /**
     * Remove the given process id from the group (assuming it is in the group).
     * All ids to the "right" of the removed id are shifted over.  Returns 1
     * if the process id was removed, 0 if the process id was not in the group
     * in the first place.
     */
    int RemoveProcessId(int processId);

    /**
     * Removes all the processes ids from the group, leaving the group empty.
     */
    void RemoveAllProcessIds();

    /**
     * Copies the given group's parallel_communicator and process ids.
     */
    void Copy(parallel_process_group* group);

protected:
    parallel_process_group();
    virtual ~parallel_process_group();

    int*                   ProcessIds;
    int                    NumberOfProcessIds;
    parallel_communicator* Communicator;

private:
    parallel_process_group(const parallel_process_group&) = delete;
    void operator=(const parallel_process_group&)         = delete;
};
}  // namespace parallel_communicator
#endif  // parallel_process_group_h
