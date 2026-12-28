// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "exception.h"
#include "system_directory.h"

int TestDirectory(int, char*[])
{
    parallel_communicator::system_directory* myDir = new parallel_communicator::system_directory();
    parallel_communicator::system_directory* testDir =
        new parallel_communicator::system_directory();

    myDir->Open(".");
    char buf[1024];
    myDir->GetCurrentWorkingDirectory(buf, 1024);

    MACRO_LOG_INFO("Working Directory: " << buf << " ....");
    // Get each file name in the directory
    for (int i = 0; i < myDir->GetNumberOfFiles(); i++)
    {
        MACRO_LOG(INFO,
            << (testDir->Open(myDir->GetFile(i)) == 0 ? "file: " : "dir:  ") << myDir->GetFile(i)
            << ".");
    }

    delete myDir;
    delete testDir;

    return EXIT_SUCCESS;
}
