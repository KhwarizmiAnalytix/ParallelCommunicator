/*=========================================================================

  Program:   Visualization Toolkit
  Module:    mpi_event_log.cxx

  Copyright (c) T. Bellaj
  All rights reserved.
  See Copyright.txt or http://www.kitware.com/Copyright.htm for details.

     This software is distributed WITHOUT ANY WARRANTY; without even
     the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
     PURPOSE.  See the above copyright notice for more information.

=========================================================================*/

#include "mpi_event_log.h"

// clang-format off
#include <mpi.h>  // required before "mpe.h" to avoid "C vs C++" conflicts
#include "mpe.h"
// clang-format on

#include "mpi_controller.h"

namespace parallel_communicator
{

int mpi_event_log::LastEventId = 0;

MACRO_CORE_STANDARD_NEW(mpi_event_log);

void mpi_event_log::PrintSelf(std::ostream& os, int indent) const
{
    this->Superclass::PrintSelf(os, indent);
}

mpi_event_log::mpi_event_log()
{
    this->Active = 0;
}

void mpi_event_log::InitializeLogging()
{
    MPE_Init_log();
}

void mpi_event_log::FinalizeLogging(const char* fname)
{
    MPE_Finish_log(const_cast<char*>(fname));
}

int mpi_event_log::SetDescription(const char* name, const char* desc)
{
    int err, processId;
    if ((err = MPI_Comm_rank(MPI_COMM_WORLD, &processId)) != MPI_SUCCESS)
    {
        char* msg = mpi_controller::ErrorString(err);
        MACRO_LOG_WARNING("MPI error occurred: " << msg);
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

void mpi_event_log::StartLogging()
{
    if (!this->Active)
    {
        MACRO_LOG_WARNING("This mpi_event_log has not been initialized. Can not log event.");
        return;
    }

    MPE_Log_event(this->BeginId, 0, "begin");
}

void mpi_event_log::StopLogging()
{
    if (!this->Active)
    {
        MACRO_LOG_WARNING("This mpi_event_log has not been initialized. Can not log event.");
        return;
    }
    MPE_Log_event(this->EndId, 0, "end");
}

mpi_event_log::~mpi_event_log() {}

}  // namespace parallel_communicator
