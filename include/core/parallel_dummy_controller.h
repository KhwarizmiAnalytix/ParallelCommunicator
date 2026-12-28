// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_dummy_controller
 * @brief   Dummy controller for single process applications
 *
 * This is a dummy controller which can be used by applications which always
 * require a controller but are also compile on systems without threads
 * or mpi.
 * @sa
 * parallel_multi_process_controller
 */

#ifndef parallel_dummy_controller_h
#define parallel_dummy_controller_h

#include "parallel_macros.h"
#include "parallel_multi_process_controller.h"

namespace parallel_communicator
{

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_dummy_controller : public parallel_multi_process_controller
{
public:
    MACRO_CORE_TYPE(parallel_dummy_controller, parallel_multi_process_controller);
    static parallel_dummy_controller* New();
    /**
     * This method is for setting up the processes.
     */
    void Initialize(int*, char***, int) override {}
    void Initialize(int*, char***) override {}
    void Finalize() override {}
    void Finalize(int) override {}

    /**
     * Directly calls the single method.
     */
    void SingleMethodExecute() override;

    /**
     * Directly calls multiple method 0.
     */
    void MultipleMethodExecute() override;

    //@{
    /**
     * If you don't need any special functionality from the controller, you
     * can swap out the dummy parallel_communicator for another one.
     */
    MACRO_PARALLEL_GET_OBJECT(RMICommunicator, parallel_communicator);
    virtual void SetCommunicator(parallel_communicator*);
    virtual void SetRMICommunicator(parallel_communicator*);
    //@}

private:
    parallel_dummy_controller();
    ~parallel_dummy_controller() override;
    parallel_dummy_controller(const parallel_dummy_controller&) = delete;
    void operator=(const parallel_dummy_controller&)            = delete;
};
}  // namespace parallel_communicator
#endif
