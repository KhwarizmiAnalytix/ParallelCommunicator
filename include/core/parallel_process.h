
/**
 * @class   parallel_process
 * @brief   a process that can be launched by a parallel_multi_process_controller
 *
 * parallel_process is an abstract class representing a process that can be launched
 * by a parallel_multi_process_controller. Concrete classes just have to implement
 * Execute() method and make sure it set the proper value in ReturnValue.
 *
 * @par Example:
 *  class MyProcess: public parallel_process
 *  ...
 *  parallel_multi_process_controller *c;
 *  MyProcess *p=new MyProcess::New();
 *  p->SetArgs(argc,argv); // some parameters specific to the process
 *  p->SetX(10.0); // ...
 *  c->SetSingleProcess(p);
 *  c->SingleMethodExecute();
 *  int returnValue=p->GetReturnValue();
 *
 * @sa
 * parallel_multi_process_controller
 */

#ifndef parallel_process_h
#define parallel_process_h

#include "base_object.h"
#include "time_stamp.h"
#include "parallel_macros.h"

namespace parallel_communicator
{
class parallel_multi_process_controller;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_process : public base_object
{
public:
    MACRO_CORE_TYPE_BASE(parallel_process, base_object);
    void Modified() override { time_.Modified(); }
    /**
     * Entry point of the process.
     * This method is expected to update ReturnValue.
     */
    virtual void Execute() = 0;

    /**
     * Give access to the controller that launched the process.
     * Initial value is nullptr.
     */
    parallel_multi_process_controller* GetController();

    /**
     * This method should not be called directly but set by the controller
     * itself.
     */
    void SetController(parallel_multi_process_controller* aController);

    /**
     * Value set at the end of a call to Execute.
     */
    int GetReturnValue();

protected:
    parallel_process();
    parallel_multi_process_controller* Controller;
    int                                ReturnValue;
    time_stamp                         time_;

private:
    parallel_process(const parallel_process&) = delete;
    void operator=(const parallel_process&)   = delete;
};
}  // namespace parallel_communicator

#endif
