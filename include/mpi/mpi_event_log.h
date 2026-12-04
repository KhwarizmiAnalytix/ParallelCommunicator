/*=========================================================================

  Program:   Visualization Toolkit
  Module:    mpi_event_log.h

  Copyright (c) T. Bellaj
  All rights reserved.
  See Copyright.txt or http://www.kitware.com/Copyright.htm for details.

     This software is distributed WITHOUT ANY WARRANTY; without even
     the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
     PURPOSE.  See the above copyright notice for more information.

=========================================================================*/
/**
 * @class   mpi_event_log
 * @brief   Class for logging and timing.
 *
 *
 * This class is wrapper around MPE event logging functions
 * (available from Argonne National Lab/Missippi State
 * University). It allows users to create events with names
 * and log them. Different log file formats can be generated
 * by changing MPE's configuration. Some of these formats are
 * binary (for examples SLOG and CLOG) and can be analyzed with
 * viewers from ANL. ALOG is particularly useful since it is
 * text based and can be processed with simple scripts.
 *
 * @sa
 * mpi_controller mpi_communicator
 */

#ifndef mpi_event_log_h
#define mpi_event_log_h

#include "base_object.h"

#define PARALLEL_COMMUNICATOR_LIBRARY_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_MPI

namespace parallel_communicator
{

class PARALLEL_COMMUNICATOR_API mpi_event_log : public base_object
{
public:
    MACRO_CORE_TYPE(mpi_event_log, base_object);

    /**
     * Construct a mpi_event_log with the following initial state:
     * Processes = 0, MaximumNumberOfProcesses = 0.
     */
    static mpi_event_log* New();

    /**
     * Used to initialize the underlying mpe event.
     * HAS TO BE CALLED BY ALL PROCESSES before any event
     * logging is done.
     * It takes a name and a description for the graphical
     * representation, for example, "red:vlines3". See
     * mpe documentation for details.
     * Returns 0 on MPI failure (or aborts depending on
     * MPI error handlers)
     */
    int SetDescription(const char* name, const char* desc);

    //@{
    /**
     * These methods have to be called once on all processors
     * before and after invoking any logging events.
     * The name of the logfile is given by fileName.
     * See mpe documentation for file formats.
     */
    static void InitializeLogging();
    static void FinalizeLogging(const char* fileName);
    //@}

    //@{
    /**
     * Issue start and stop events for this log entry.
     */
    void StartLogging();
    void StopLogging();
    //@}

    void PrintSelf(std::ostream& os, int indent) const override;

protected:
    mpi_event_log();
    ~mpi_event_log();

    static int LastEventId;
    int        Active;
    int        BeginId;
    int        EndId;

private:
    mpi_event_log(const mpi_event_log&) = delete;
    void operator=(const mpi_event_log&)    = delete;
};

}  // namespace parallel_communicator

#endif
