/*=========================================================================

  Program:   Visualization Toolkit
  Module:    xsigmaMPIEventLog.cxx

  Copyright (c) T. Bellaj
  All rights reserved.
  See Copyright.txt or http://www.kitware.com/Copyright.htm for details.

     This software is distributed WITHOUT ANY WARRANTY; without even
     the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
     PURPOSE.  See the above copyright notice for more information.

=========================================================================*/

#include "xsigmaMPIEventLog.h"

// clang-format off
#include "xsigma_mpi.h" // required before "mpe.h" to avoid "C vs C++" conflicts
#include "mpe.h"
// clang-format on

#include "xsigmaMPIController.h"
#include "xsigmaObjectFactory.h"

int xsigmaMPIEventLog::LastEventId = 0;

xsigmaStandardNewMacro(xsigmaMPIEventLog);

void xsigmaMPIEventLog::PrintSelf(ostream& os, xsigmaIndent indent)
{
    this->Superclass::PrintSelf(os, indent);
}

xsigmaMPIEventLog::xsigmaMPIEventLog()
{
    this->Active = 0;
}

void xsigmaMPIEventLog::InitializeLogging()
{
    MPE_Init_log();
}

void xsigmaMPIEventLog::FinalizeLogging(const char* fname)
{
    MPE_Finish_log(const_cast<char*>(fname));
}

int xsigmaMPIEventLog::SetDescription(const char* name, const char* desc)
{
    int err, processId;
    if ((err = MPI_Comm_rank(MPI_COMM_WORLD, &processId)) != MPI_SUCCESS)
    {
        char* msg = xsigmaMPIController::ErrorString(err);
        xsigmaErrorMacro("MPI error occurred: " << msg);
        delete[] msg;
        return 0;
    }

    this->Active = 1;
    if (processId == 0)
    {
        this->BeginId = MPE_Log_get_event_number();
        this->EndId   = MPE_Log_get_event_number();
        MPE_Describe_state(
            this->BeginId, this->EndId, const_cast<char*>(name), const_cast<char*>(desc));
    }
    MPI_Bcast(&this->BeginId, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&this->EndId, 1, MPI_INT, 0, MPI_COMM_WORLD);

    return 1;
}

void xsigmaMPIEventLog::StartLogging()
{
    if (!this->Active)
    {
        xsigmaWarningMacro("This xsigmaMPIEventLog has not been initialized. Can not log event.");
        return;
    }

    MPE_Log_event(this->BeginId, 0, "begin");
}

void xsigmaMPIEventLog::StopLogging()
{
    if (!this->Active)
    {
        xsigmaWarningMacro("This xsigmaMPIEventLog has not been initialized. Can not log event.");
        return;
    }
    MPE_Log_event(this->EndId, 0, "end");
}

xsigmaMPIEventLog::~xsigmaMPIEventLog() {}
