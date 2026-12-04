

#include <mpi.h>

#include <iostream>

#include "Core/common/macros.h"
#include "parallel_process.h"
#include "xsigmaMPIController.h"

namespace xsigma
{
class MyProcess : public parallel_process
{
public:
    static MyProcess* New();
    MACRO_CORE_TYPE(MyProcess, parallel_process);

    virtual void Execute() override;

    void SetArgs(int anArgc, char* anArgv[]);

protected:
    MyProcess();

    int    Argc;
    char** Argv;
};

MACRO_CORE_STANDARD_NEW(MyProcess);

MyProcess::MyProcess()
{
    this->Argc = 0;
    this->Argv = nullptr;
}

void MyProcess::SetArgs(int anArgc, char* anArgv[])
{
    this->Argc = anArgc;
    this->Argv = anArgv;
}

void MyProcess::Execute()
{
    // multiprocess logic
    int numProcs = this->Controller->GetNumberOfProcesses();
    int me       = this->Controller->GetLocalProcessId();

    std::cout << "numProcs=" << numProcs << " me=" << me << std::endl;
    std::cout << "executable=" << this->Argv[0] << std::endl;
    std::cout << "argc=" << this->Argc << std::endl;

    const int MY_RETURN_VALUE_MESSAGE = 0x11;

    if (me == 0)
    {
        // root node
        this->ReturnValue = 0;
        int i             = 1;
        while (i < numProcs)
        {
            this->Controller->Send(&this->ReturnValue, 1, i, MY_RETURN_VALUE_MESSAGE);
            ++i;
        }
    }
    else
    {
        // satellites
        this->Controller->Receive(&this->ReturnValue, 1, 0, MY_RETURN_VALUE_MESSAGE);
    }
}

}  // namespace xsigma

int TestProcess(int argc, char* argv[])
{
    // This is here to avoid false leak messages from xsigmaDebugLeaks when
    // using mpich. It appears that the root process which spawns all the
    // main processes waits in MPI_Init() and calls exit() when
    // the others are done, causing apparent memory leaks for any objects
    // created before MPI_Init().
    MPI_Init(&argc, &argv);

    // Note that this will create a xsigmaMPIController if MPI
    // is configured, xsigmaThreadedController otherwise.
    xsigma::xsigmaMPIController* c = xsigma::xsigmaMPIController::New();
    c->Initialize(&argc, &argv, 1);

    int retVal = 1;

    xsigma::parallel_multi_process_controller::SetGlobalController(c);

    int numProcs = c->GetNumberOfProcesses();
    int me       = c->GetLocalProcessId();

    if (numProcs != 2)
    {
        if (me == 0)
        {
            std::cout << "DistributedData test requires 2 processes" << std::endl;
        }
        c->Delete();
        return retVal;
    }

    if (!c->IsA("xsigmaMPIController"))
    {
        if (me == 0)
        {
            std::cout << "TestProcess test requires MPI" << std::endl;
        }
        c->Delete();
        return retVal;
    }

    xsigma::MyProcess* p = xsigma::MyProcess::New();
    p->SetArgs(argc, argv);

    c->SetSingleProcessObject(p);
    c->SingleMethodExecute();

    retVal = p->GetReturnValue();

    p->Delete();
    c->Finalize();
    c->Delete();

    return retVal;
}
