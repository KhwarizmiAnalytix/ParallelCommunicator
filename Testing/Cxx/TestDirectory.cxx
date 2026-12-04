#include "Core/util/exception.h"
#include "system_directory.h"

int TestDirectory(int, char*[])
{
    xsigma::logger::SetStderrVerbosity(xsigma::logger::VERBOSITY_TRACE);
    xsigmaLogScopeFunction(TRACE);

    xsigma::system_directory* myDir   = new xsigma::system_directory();
    xsigma::system_directory* testDir = new xsigma::system_directory();

    myDir->Open(".");
    char buf[1024];
    myDir->GetCurrentWorkingDirectory(buf, 1024);

    XSIGMA_LOG_INFO("Working Directory: " << buf << " ....");
    // Get each file name in the directory
    for (int i = 0; i < myDir->GetNumberOfFiles(); i++)
    {
        XSIGMA_LOG(
            INFO,
            << (testDir->Open(myDir->GetFile(i)) == 0 ? "file: " : "dir:  ") << myDir->GetFile(i)
            << ".");
    }

    delete myDir;
    delete testDir;

    return EXIT_SUCCESS;
}
