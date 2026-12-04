
#include "parallel_process.h"

#include "parallel_multi_process_controller.h"

namespace xsigma
{
// ----------------------------------------------------------------------------
parallel_process::parallel_process()
{
    this->Controller  = nullptr;
    this->ReturnValue = 0;
}

// ----------------------------------------------------------------------------
parallel_multi_process_controller* parallel_process::GetController()
{
    return this->Controller;
}

// ----------------------------------------------------------------------------
void parallel_process::SetController(parallel_multi_process_controller* aController)
{
    this->Controller = aController;
}

// ----------------------------------------------------------------------------
int parallel_process::GetReturnValue()
{
    return this->ReturnValue;
}
}  // namespace xsigma